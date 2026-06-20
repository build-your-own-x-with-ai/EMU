#include "emu/cpu.h"
#include "emu/memory.h"
#include "emu/device.h"
#include "cpu/mcs51.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* Load Intel HEX file */
static int load_hex_file(const char *filename, uint8_t *memory, size_t mem_size) {
    FILE *f = fopen(filename, "r");
    if (!f) {
        fprintf(stderr, "Failed to open %s\n", filename);
        return -1;
    }

    char line[256];
    int line_num = 0;
    int total_bytes = 0;

    while (fgets(line, sizeof(line), f)) {
        line_num++;

        /* Skip empty lines */
        if (line[0] != ':') continue;

        /* Parse Intel HEX line */
        unsigned int byte_count, address, record_type;
        if (sscanf(line + 1, "%2x%4x%2x", &byte_count, &address, &record_type) != 3) {
            fprintf(stderr, "Invalid HEX format at line %d\n", line_num);
            fclose(f);
            return -1;
        }

        /* Record type 0 = data, 1 = end of file */
        if (record_type == 1) break;
        if (record_type != 0) continue;

        /* Read data bytes */
        for (unsigned int i = 0; i < byte_count; i++) {
            unsigned int byte_val;
            if (sscanf(line + 9 + (i * 2), "%2x", &byte_val) != 1) {
                fprintf(stderr, "Failed to parse data byte at line %d\n", line_num);
                fclose(f);
                return -1;
            }

            if (address + i < mem_size) {
                memory[address + i] = (uint8_t)byte_val;
                total_bytes++;
            }
        }
    }

    fclose(f);
    printf("Loaded %d bytes from %s\n", total_bytes, filename);
    return total_bytes;
}

/* Load binary file */
static int load_bin_file(const char *filename, uint8_t *memory, size_t mem_size, uint32_t load_addr) {
    FILE *f = fopen(filename, "rb");
    if (!f) {
        fprintf(stderr, "Failed to open %s\n", filename);
        return -1;
    }

    fseek(f, 0, SEEK_END);
    long file_size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (file_size < 0 || (size_t)(load_addr + file_size) > mem_size) {
        fprintf(stderr, "File too large: %ld bytes at 0x%04X exceeds memory size\n", file_size, load_addr);
        fclose(f);
        return -1;
    }

    size_t bytes_read = fread(memory + load_addr, 1, file_size, f);
    fclose(f);

    printf("Loaded %zu bytes from %s at address 0x%04X\n", bytes_read, filename, load_addr);
    return (int)bytes_read;
}

/* Simple I/O handler */
static void handle_io_write(emu_device_t *dev, uint64_t addr, uint32_t value, int size) {
    (void)dev;
    (void)size;

    if (addr == 0) {  /* UART output */
        putchar(value & 0xFF);
        fflush(stdout);
    }
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: %s <file.hex|file.bin> [load_address]\n", argv[0]);
        printf("  file.hex - Intel HEX format\n");
        printf("  file.bin - Raw binary (default load at 0x8000)\n");
        printf("  load_address - Optional load address for .bin files (hex)\n");
        return 1;
    }

    const char *filename = argv[1];
    uint32_t load_addr = 0x8000;  /* Default for 8051 */

    /* Parse load address if provided */
    if (argc > 2) {
        sscanf(argv[2], "%x", &load_addr);
    }

    /* Determine file type */
    const char *ext = strrchr(filename, '.');
    int is_hex = (ext && (strcmp(ext, ".hex") == 0 || strcmp(ext, ".HEX") == 0));

    printf("=== MCS-51/8051 Program Loader ===\n");
    printf("File: %s\n", filename);
    printf("Format: %s\n\n", is_hex ? "Intel HEX" : "Binary");

    /* Register CPU */
    mcs51_register();

    /* Create CPU */
    emu_cpu_t *cpu = emu_cpu_create("mcs51");
    if (!cpu) {
        fprintf(stderr, "Failed to create CPU\n");
        return 1;
    }

    const emu_cpu_ops_t *ops = emu_cpu_find("mcs51");

    /* Allocate memory */
    uint8_t *ram = calloc(0x10000, 1);
    if (!ram) {
        fprintf(stderr, "Failed to allocate memory\n");
        emu_cpu_destroy(cpu);
        return 1;
    }

    /* Load program */
    int bytes_loaded;
    if (is_hex) {
        bytes_loaded = load_hex_file(filename, ram, 0x10000);
    } else {
        bytes_loaded = load_bin_file(filename, ram, 0x10000, load_addr);
    }

    if (bytes_loaded < 0) {
        free(ram);
        emu_cpu_destroy(cpu);
        return 1;
    }

    /* Set reset vector if not already set */
    if (ram[0x0000] == 0 && ram[0x0001] == 0 && ram[0x0002] == 0) {
        printf("Setting reset vector to 0x%04X\n", load_addr);
        ram[0x0000] = 0x02;  /* LJMP */
        ram[0x0001] = (load_addr >> 8) & 0xFF;
        ram[0x0002] = load_addr & 0xFF;
    }

    /* Create memory bus */
    emu_memory_bus_t *bus = emu_memory_bus_create();
    if (!bus) {
        fprintf(stderr, "Failed to create memory bus\n");
        free(ram);
        emu_cpu_destroy(cpu);
        return 1;
    }

    /* Map memory with I/O window */
    emu_memory_bus_add_region(bus, 0x0000, 0x9000, ram, true, NULL);

    emu_device_t *io_device = emu_device_create("io");
    io_device->write = handle_io_write;
    emu_memory_bus_add_region(bus, 0x9000, 0x100, NULL, true, io_device);

    emu_memory_bus_add_region(bus, 0x9100, 0x6F00, ram + 0x9100, true, NULL);

    cpu->bus = bus;

    /* Reset CPU */
    ops->reset(cpu);

    printf("\n=== Execution Start ===\n");
    printf("PC = 0x%04lX\n\n", (unsigned long)ops->get_pc(cpu));

    /* Execute */
    int max_instructions = 100000;
    int executed = 0;

    for (int i = 0; i < max_instructions; i++) {
        uint64_t pc = ops->get_pc(cpu);

        /* Stop on infinite loop */
        if (i > 0 && pc == ops->get_pc(cpu)) {
            uint8_t opcode = ram[pc];
            if (opcode == 0x80 || opcode == 0xFE) {  /* SJMP $ or similar */
                printf("\nHit infinite loop at 0x%04lX\n", (unsigned long)pc);
                break;
            }
        }

        /* Stop if PC out of bounds */
        if (pc > 0xFFFF) {
            printf("\nInvalid PC: 0x%04lX\n", (unsigned long)pc);
            break;
        }

        ops->step(cpu);
        executed++;
    }

    printf("\n=== Execution Complete ===\n");
    printf("Executed %d instructions\n\n", executed);

    /* Show final state */
    printf("Final CPU state:\n");
    printf("  ACC  = 0x%02lX\n", (unsigned long)ops->get_reg(cpu, 0));
    printf("  B    = 0x%02lX\n", (unsigned long)ops->get_reg(cpu, 1));
    printf("  PSW  = 0x%02lX\n", (unsigned long)ops->get_reg(cpu, 2));
    printf("  SP   = 0x%02lX\n", (unsigned long)ops->get_reg(cpu, 3));
    printf("  DPTR = 0x%04lX\n", (unsigned long)ops->get_reg(cpu, 4));
    printf("  PC   = 0x%04lX\n", (unsigned long)ops->get_pc(cpu));

    /* Cleanup */
    emu_device_destroy(io_device);
    emu_memory_bus_destroy(bus);
    free(ram);
    emu_cpu_destroy(cpu);

    return 0;
}
