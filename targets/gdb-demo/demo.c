#include "emu/machine.h"
#include "emu/cpu.h"
#include "emu/memory.h"
#include "emu/gdb_server.h"
#include "devices/uart.h"
#include "devices/timer.h"
#include "cpu/riscv.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>

/* Memory map */
#define RAM_BASE    0x80000000
#define RAM_SIZE    (64 * 1024)
#define UART_BASE   0x10000000
#define TIMER_BASE  0x10001000

/* GDB server port */
#define GDB_PORT    1234

static volatile int should_exit = 0;

static void signal_handler(int sig) {
    (void)sig;
    should_exit = 1;
}

/* Simple test program */
static const uint32_t test_program[] = {
    /* Entry point at 0x80000000 */
    /* Initialize stack pointer */
    0x80010137,  /* lui x2, 0x80010 */
    0x00010113,  /* addi x2, x2, 0 */

    /* Set loop counter: li a0, 10 */
    0x00A00513,  /* addi a0, x0, 10 */

    /* loop: */
    /* Decrement counter: addi a0, a0, -1 */
    0xFFF50513,  /* addi a0, a0, -1 */

    /* Branch if not zero: bne a0, x0, loop */
    0xFE051EE3,  /* bne a0, x0, -4 */

    /* Infinite loop at end */
    0x0000006F,  /* jal x0, 0 */
};

static void uart_output(void *ctx, uint8_t data) {
    (void)ctx;
    putchar(data);
    fflush(stdout);
}

int main(void) {
    printf("=== RISC-V Emulator with GDB Debug Support ===\n");
    printf("Simple countdown program with GDB stub\n\n");

    /* Set up signal handler */
    signal(SIGINT, signal_handler);

    /* Register RISC-V CPU */
    extern void riscv_register(void);
    riscv_register();

    /* Create CPU */
    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    if (!cpu) {
        fprintf(stderr, "Failed to create CPU\n");
        return 1;
    }

    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    /* Create memory */
    uint8_t *ram = malloc(RAM_SIZE);
    if (!ram) {
        fprintf(stderr, "Failed to allocate RAM\n");
        emu_cpu_destroy(cpu);
        return 1;
    }
    memset(ram, 0, RAM_SIZE);

    /* Load test program */
    memcpy(ram, test_program, sizeof(test_program));

    /* Create memory bus */
    emu_memory_bus_t *bus = emu_memory_bus_create();
    if (!bus) {
        fprintf(stderr, "Failed to create memory bus\n");
        free(ram);
        emu_cpu_destroy(cpu);
        return 1;
    }

    /* Map RAM */
    emu_memory_bus_add_region(bus, RAM_BASE, RAM_SIZE, ram, true, NULL);

    /* Create UART */
    emu_device_t *uart = uart_create();
    if (!uart) {
        fprintf(stderr, "Failed to create UART\n");
        emu_memory_bus_destroy(bus);
        free(ram);
        emu_cpu_destroy(cpu);
        return 1;
    }
    uart_set_output_callback(uart, uart_output, NULL);
    emu_memory_bus_add_region(bus, UART_BASE, 0x1000, NULL, true, uart);

    /* Create timer */
    emu_device_t *timer = timer_create();
    if (!timer) {
        fprintf(stderr, "Failed to create timer\n");
        emu_device_destroy(uart);
        emu_memory_bus_destroy(bus);
        free(ram);
        emu_cpu_destroy(cpu);
        return 1;
    }
    emu_memory_bus_add_region(bus, TIMER_BASE, 0x1000, NULL, true, timer);

    /* Connect bus to CPU */
    cpu->bus = bus;

    /* Reset CPU */
    ops->reset(cpu);
    ops->set_pc(cpu, RAM_BASE);

    /* Create GDB server */
    gdb_server_t *gdb = gdb_server_create(cpu, GDB_PORT);
    if (!gdb) {
        fprintf(stderr, "Failed to create GDB server\n");
        emu_device_destroy(timer);
        emu_device_destroy(uart);
        emu_memory_bus_destroy(bus);
        free(ram);
        emu_cpu_destroy(cpu);
        return 1;
    }

    /* Start GDB server */
    if (gdb_server_start(gdb) < 0) {
        fprintf(stderr, "Failed to start GDB server\n");
        gdb_server_destroy(gdb);
        emu_device_destroy(timer);
        emu_device_destroy(uart);
        emu_memory_bus_destroy(bus);
        free(ram);
        emu_cpu_destroy(cpu);
        return 1;
    }

    printf("GDB server started on port %d\n", GDB_PORT);
    printf("Connect with: gdb -ex 'target remote localhost:%d'\n\n", GDB_PORT);
    printf("Program loaded at 0x%08X\n", RAM_BASE);
    printf("Waiting for GDB connection (Ctrl+C to exit)...\n\n");

    /* Main execution loop */
    int instruction_count = 0;
    while (!should_exit) {
        /* Process GDB commands */
        int gdb_result = gdb_server_process(gdb);

        if (gdb_result < 0) {
            /* Error */
            break;
        } else if (gdb_result == 0) {
            /* Stop execution - wait for debugger */
            usleep(10000);  /* 10ms */
            continue;
        }

        /* Execute one instruction */
        ops->step(cpu);
        instruction_count++;

        /* Tick devices */
        timer->tick(timer, 1);

        /* Stop after 1000 instructions if no debugger */
        if (!gdb_server_is_connected(gdb) && instruction_count >= 1000) {
            break;
        }

        /* Small delay to make execution observable */
        if (gdb_server_is_connected(gdb)) {
            usleep(1000);  /* 1ms between instructions when debugging */
        }
    }

    printf("\nExecution stopped after %d instructions\n", instruction_count);
    printf("Final PC: 0x%08lX\n", (unsigned long)ops->get_pc(cpu));
    printf("Register a0: %ld\n", (long)ops->get_reg(cpu, 10));

    /* Cleanup */
    gdb_server_stop(gdb);
    gdb_server_destroy(gdb);
    emu_device_destroy(timer);
    emu_device_destroy(uart);
    emu_memory_bus_destroy(bus);
    free(ram);
    emu_cpu_destroy(cpu);

    return 0;
}
