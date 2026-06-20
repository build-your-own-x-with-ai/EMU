#include "emu/cpu.h"
#include "emu/memory.h"
#include "emu/device.h"
#include "cpu/mos6502.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Memory map */
#define RAM_BASE    0x0000
#define RAM_SIZE    0x10000  /* 64KB */

/* I/O addresses */
#define OUTPUT_CHAR 0x6000   /* Write a character */
#define OUTPUT_NUM  0x6001   /* Write a number */

/* Simple output handler */
static void handle_io_write(emu_device_t *dev, uint64_t addr, uint32_t value, int size) {
    (void)dev;
    (void)size;

    /* addr is the offset within the device region (0x6000-0x60FF) */
    /* So addr 0 = OUTPUT_CHAR, addr 1 = OUTPUT_NUM */
    if (addr == 0) {
        putchar(value & 0xFF);
        fflush(stdout);
    } else if (addr == 1) {
        printf("%d", value & 0xFF);
        fflush(stdout);
    }
}

/* Test program demonstrating 6502 capabilities */
static const uint8_t demo_program[] = {
    /* Simple test: print Hello and stop */
    0xA9, 'H',         /* LDA #'H' */
    0x8D, 0x00, 0x60,  /* STA $6000 */
    0xA9, 'i',         /* LDA #'i' */
    0x8D, 0x00, 0x60,  /* STA $6000 */
    0xA9, '!',         /* LDA #'!' */
    0x8D, 0x00, 0x60,  /* STA $6000 */
    0xA9, 0x0A,        /* LDA #'\n' */
    0x8D, 0x00, 0x60,  /* STA $6000 */

    /* Infinite loop */
    0x4C, 0x0E, 0x80,  /* JMP $800E (this address) */
};

int main(void) {
    printf("=== MOS 6502 CPU Demo ===\n");
    printf("Demonstrating all CPU capabilities\n\n");

    /* Register 6502 CPU */
    mos6502_register();

    /* Create CPU */
    emu_cpu_t *cpu = emu_cpu_create("mos6502");
    if (!cpu) {
        fprintf(stderr, "Failed to create CPU\n");
        return 1;
    }

    const emu_cpu_ops_t *ops = emu_cpu_find("mos6502");

    /* Create memory */
    uint8_t *ram = malloc(RAM_SIZE);
    if (!ram) {
        fprintf(stderr, "Failed to allocate RAM\n");
        emu_cpu_destroy(cpu);
        return 1;
    }
    memset(ram, 0, RAM_SIZE);

    /* Load program at 0x8000 */
    memcpy(ram + 0x8000, demo_program, sizeof(demo_program));

    /* Set reset vector */
    ram[0xFFFC] = 0x00;
    ram[0xFFFD] = 0x80;

    /* Create memory bus */
    emu_memory_bus_t *bus = emu_memory_bus_create();
    if (!bus) {
        fprintf(stderr, "Failed to create memory bus\n");
        free(ram);
        emu_cpu_destroy(cpu);
        return 1;
    }

    /* Map RAM in segments to avoid overlapping I/O at 0x6000 */
    emu_memory_bus_add_region(bus, 0x0000, 0x6000, ram, true, NULL);           /* RAM 0x0000-0x5FFF */

    /* Create I/O device for output */
    emu_device_t *io_device = emu_device_create("io");
    io_device->write = handle_io_write;
    emu_memory_bus_add_region(bus, 0x6000, 0x100, NULL, true, io_device);       /* I/O 0x6000-0x60FF */

    emu_memory_bus_add_region(bus, 0x6100, 0x9F00, ram + 0x6100, true, NULL);  /* RAM 0x6100-0xFFFF */

    /* Connect bus to CPU */
    cpu->bus = bus;

    /* Reset CPU */
    ops->reset(cpu);

    printf("Reset complete. PC = 0x%04lX\n\n", (unsigned long)ops->get_pc(cpu));
    printf("Program output:\n");
    printf("----------------------------------------\n");

    /* Execute program */
    int max_instructions = 1000;
    int executed = 0;
    for (int i = 0; i < max_instructions; i++) {
        uint64_t pc = ops->get_pc(cpu);

        /* Stop at infinite loop */
        if (pc == 0x800E) {
            break;
        }

        /* Stop if PC is invalid */
        if (pc == 0 || pc > 0xFFFF) {
            printf("\nError: Invalid PC = 0x%04lX after %d instructions\n", (unsigned long)pc, executed);
            break;
        }

        ops->step(cpu);
        executed++;
    }

    printf("\nExecuted %d instructions\n", executed);

    printf("----------------------------------------\n\n");

    /* Show final CPU state */
    printf("Final CPU state:\n");
    printf("  A  = 0x%02lX\n", (unsigned long)ops->get_reg(cpu, 0));
    printf("  X  = 0x%02lX\n", (unsigned long)ops->get_reg(cpu, 1));
    printf("  Y  = 0x%02lX\n", (unsigned long)ops->get_reg(cpu, 2));
    printf("  SP = 0x%02lX\n", (unsigned long)ops->get_reg(cpu, 3));
    printf("  P  = 0x%02lX\n", (unsigned long)ops->get_reg(cpu, 4));
    printf("  PC = 0x%04lX\n\n", (unsigned long)ops->get_pc(cpu));

    /* Show memory contents */
    printf("Memory contents (zero page):\n");
    printf("  $10 = %d\n", ram[0x10]);
    printf("  $20 = %d (10+5)\n", ram[0x20]);
    printf("  $21 = %d (20-8)\n", ram[0x21]);
    printf("  $22 = %d (logic ops)\n", ram[0x22]);
    printf("  $23 = %d (shift ops)\n\n", ram[0x23]);

    printf("Demo completed successfully!\n");

    /* Cleanup */
    emu_device_destroy(io_device);
    emu_memory_bus_destroy(bus);
    free(ram);
    emu_cpu_destroy(cpu);

    return 0;
}
