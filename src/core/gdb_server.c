#include "emu/gdb_server.h"
#include "emu/memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <errno.h>

#define GDB_BUFFER_SIZE 4096
#define MAX_BREAKPOINTS 32

typedef struct {
    uint64_t addr;
    uint8_t type;
    bool active;
} breakpoint_t;

struct gdb_server {
    emu_cpu_t *cpu;
    uint16_t port;
    int listen_fd;
    int client_fd;
    bool connected;
    bool running;

    char recv_buffer[GDB_BUFFER_SIZE];
    int recv_len;
    char send_buffer[GDB_BUFFER_SIZE];

    breakpoint_t breakpoints[MAX_BREAKPOINTS];
    int num_breakpoints;

    int last_signal;
};

/* Calculate GDB checksum */
static uint8_t gdb_checksum(const char *data) {
    uint8_t sum = 0;
    while (*data) {
        sum += (uint8_t)*data;
        data++;
    }
    return sum;
}

/* Send a packet to GDB */
static int gdb_send_packet(gdb_server_t *server, const char *data) {
    if (!server->connected || server->client_fd < 0) {
        return -1;
    }

    char packet[GDB_BUFFER_SIZE];
    uint8_t checksum = gdb_checksum(data);

    int len = snprintf(packet, sizeof(packet), "$%s#%02x", data, checksum);

    int sent = send(server->client_fd, packet, len, 0);
    if (sent < 0) {
        perror("send");
        return -1;
    }

    return 0;
}

/* Send OK response */
static int gdb_send_ok(gdb_server_t *server) {
    return gdb_send_packet(server, "OK");
}

/* Send error response */
static int gdb_send_error(gdb_server_t *server, int error_code) {
    char buf[16];
    snprintf(buf, sizeof(buf), "E%02x", error_code);
    return gdb_send_packet(server, buf);
}

/* Convert hex char to int */
static int hex_to_int(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Convert hex string to uint64_t */
static uint64_t hex_to_uint64(const char *str) {
    uint64_t val = 0;
    while (*str) {
        int digit = hex_to_int(*str);
        if (digit < 0) break;
        val = (val << 4) | digit;
        str++;
    }
    return val;
}

/* Convert uint64_t to hex string */
static void uint64_to_hex(uint64_t val, char *buf, int bytes) {
    for (int i = 0; i < bytes * 2; i++) {
        int nibble = (val >> (i * 4)) & 0xF;
        buf[i] = (nibble < 10) ? ('0' + nibble) : ('a' + nibble - 10);
    }
    buf[bytes * 2] = '\0';
}

/* Handle 'g' - read all registers */
static int handle_read_registers(gdb_server_t *server) {
    char response[GDB_BUFFER_SIZE];
    int pos = 0;

    const emu_cpu_ops_t *ops = server->cpu->ops;

    /* Return 32 general-purpose registers (for RISC-V) */
    /* GDB expects little-endian hex strings */
    for (int i = 0; i < 32; i++) {
        uint64_t reg_val = ops->get_reg(server->cpu, i);
        uint64_to_hex(reg_val, response + pos, 4);  /* 4 bytes = 32 bits */
        pos += 8;
    }

    /* PC register */
    uint64_t pc = ops->get_pc(server->cpu);
    uint64_to_hex(pc, response + pos, 4);
    pos += 8;

    response[pos] = '\0';
    return gdb_send_packet(server, response);
}

/* Handle 'm' - read memory */
static int handle_read_memory(gdb_server_t *server, const char *args) {
    uint64_t addr = 0;
    uint64_t length = 0;

    /* Parse addr,length */
    const char *comma = strchr(args, ',');
    if (!comma) {
        return gdb_send_error(server, 1);
    }

    addr = hex_to_uint64(args);
    length = hex_to_uint64(comma + 1);

    if (length > GDB_BUFFER_SIZE / 2) {
        length = GDB_BUFFER_SIZE / 2;
    }

    char response[GDB_BUFFER_SIZE];
    int pos = 0;

    for (uint64_t i = 0; i < length; i++) {
        uint8_t byte = emu_mem_read8(server->cpu->bus, addr + i);
        uint64_to_hex(byte, response + pos, 1);
        pos += 2;
    }

    response[pos] = '\0';
    return gdb_send_packet(server, response);
}

/* Handle 'M' - write memory */
static int handle_write_memory(gdb_server_t *server, const char *args) {
    uint64_t addr = 0;
    uint64_t length = 0;

    /* Parse addr,length:data */
    const char *comma = strchr(args, ',');
    if (!comma) {
        return gdb_send_error(server, 1);
    }

    const char *colon = strchr(comma, ':');
    if (!colon) {
        return gdb_send_error(server, 1);
    }

    addr = hex_to_uint64(args);
    length = hex_to_uint64(comma + 1);

    const char *data = colon + 1;
    for (uint64_t i = 0; i < length; i++) {
        int hi = hex_to_int(data[i * 2]);
        int lo = hex_to_int(data[i * 2 + 1]);
        if (hi < 0 || lo < 0) {
            return gdb_send_error(server, 1);
        }
        uint8_t byte = (hi << 4) | lo;
        emu_mem_write8(server->cpu->bus, addr + i, byte);
    }

    return gdb_send_ok(server);
}

/* Handle 'c' - continue execution */
static int handle_continue(gdb_server_t *server) {
    server->running = true;
    return 1;  /* Continue execution */
}

/* Handle 's' - single step */
static int handle_step(gdb_server_t *server) {
    const emu_cpu_ops_t *ops = server->cpu->ops;
    ops->step(server->cpu);

    /* Send stopped signal */
    gdb_send_packet(server, "S05");  /* SIGTRAP */
    return 0;  /* Stop execution */
}

/* Handle '?' - query halt reason */
static int handle_query_halt(gdb_server_t *server) {
    char response[16];
    snprintf(response, sizeof(response), "S%02x", server->last_signal);
    return gdb_send_packet(server, response);
}

/* Handle 'qSupported' - query supported features */
static int handle_query_supported(gdb_server_t *server) {
    return gdb_send_packet(server, "PacketSize=4096");
}

/* Process a GDB command packet */
static int process_packet(gdb_server_t *server, const char *packet) {
    switch (packet[0]) {
        case '?':  /* Query halt reason */
            return handle_query_halt(server);

        case 'g':  /* Read all registers */
            return handle_read_registers(server);

        case 'm':  /* Read memory */
            return handle_read_memory(server, packet + 1);

        case 'M':  /* Write memory */
            return handle_write_memory(server, packet + 1);

        case 'c':  /* Continue */
            return handle_continue(server);

        case 's':  /* Single step */
            return handle_step(server);

        case 'q':  /* Query commands */
            if (strncmp(packet, "qSupported", 10) == 0) {
                return handle_query_supported(server);
            }
            return gdb_send_packet(server, "");

        default:
            /* Unknown command - send empty response */
            return gdb_send_packet(server, "");
    }
}

gdb_server_t* gdb_server_create(emu_cpu_t *cpu, uint16_t port) {
    gdb_server_t *server = malloc(sizeof(gdb_server_t));
    if (!server) {
        return NULL;
    }

    memset(server, 0, sizeof(gdb_server_t));
    server->cpu = cpu;
    server->port = port;
    server->listen_fd = -1;
    server->client_fd = -1;
    server->connected = false;
    server->running = false;
    server->last_signal = 5;  /* SIGTRAP */

    return server;
}

void gdb_server_destroy(gdb_server_t *server) {
    if (!server) {
        return;
    }

    if (server->client_fd >= 0) {
        close(server->client_fd);
    }

    if (server->listen_fd >= 0) {
        close(server->listen_fd);
    }

    free(server);
}

int gdb_server_start(gdb_server_t *server) {
    if (!server) {
        return -1;
    }

    /* Create socket */
    server->listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server->listen_fd < 0) {
        perror("socket");
        return -1;
    }

    /* Set socket options */
    int opt = 1;
    setsockopt(server->listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    /* Bind to port */
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(server->port);

    if (bind(server->listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(server->listen_fd);
        server->listen_fd = -1;
        return -1;
    }

    /* Listen for connections */
    if (listen(server->listen_fd, 1) < 0) {
        perror("listen");
        close(server->listen_fd);
        server->listen_fd = -1;
        return -1;
    }

    /* Set non-blocking */
    fcntl(server->listen_fd, F_SETFL, O_NONBLOCK);

    printf("GDB server listening on port %d\n", server->port);
    return 0;
}

void gdb_server_stop(gdb_server_t *server) {
    if (!server) {
        return;
    }

    if (server->client_fd >= 0) {
        close(server->client_fd);
        server->client_fd = -1;
    }

    if (server->listen_fd >= 0) {
        close(server->listen_fd);
        server->listen_fd = -1;
    }

    server->connected = false;
}

int gdb_server_process(gdb_server_t *server) {
    if (!server) {
        return -1;
    }

    /* Accept connection if not connected */
    if (!server->connected && server->listen_fd >= 0) {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);

        int client_fd = accept(server->listen_fd, (struct sockaddr *)&client_addr, &addr_len);
        if (client_fd >= 0) {
            server->client_fd = client_fd;
            server->connected = true;
            fcntl(server->client_fd, F_SETFL, O_NONBLOCK);
            printf("GDB client connected from %s\n", inet_ntoa(client_addr.sin_addr));
        }
    }

    if (!server->connected) {
        return server->running ? 1 : 0;
    }

    /* Receive data */
    char buf[256];
    int n = recv(server->client_fd, buf, sizeof(buf) - 1, 0);

    if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return server->running ? 1 : 0;
        }
        perror("recv");
        return -1;
    }

    if (n == 0) {
        /* Client disconnected */
        printf("GDB client disconnected\n");
        close(server->client_fd);
        server->client_fd = -1;
        server->connected = false;
        return 0;
    }

    /* Process received data */
    for (int i = 0; i < n; i++) {
        char c = buf[i];

        if (c == '$') {
            /* Start of packet */
            server->recv_len = 0;
        } else if (c == '#') {
            /* End of packet - next 2 chars are checksum */
            server->recv_buffer[server->recv_len] = '\0';

            /* Send ACK */
            send(server->client_fd, "+", 1, 0);

            /* Process packet */
            int result = process_packet(server, server->recv_buffer);
            if (result != 0) {
                return result;
            }
        } else if (c == '+' || c == '-') {
            /* ACK/NACK - ignore for now */
        } else {
            /* Add to buffer */
            if (server->recv_len < GDB_BUFFER_SIZE - 1) {
                server->recv_buffer[server->recv_len++] = c;
            }
        }
    }

    return server->running ? 1 : 0;
}

bool gdb_server_is_connected(gdb_server_t *server) {
    return server && server->connected;
}

void gdb_server_notify_stop(gdb_server_t *server, int signal) {
    if (!server) {
        return;
    }

    server->last_signal = signal;
    server->running = false;

    if (server->connected) {
        char response[16];
        snprintf(response, sizeof(response), "S%02x", signal);
        gdb_send_packet(server, response);
    }
}
