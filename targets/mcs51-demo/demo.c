#include "emu/cpu.h"
#include "emu/memory.h"
#include "emu/device.h"
#include "cpu/mcs51.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Memory map */
#define RAM_BASE    0x0000
#define RAM_SIZE    0x10000  /* 64KB */

/* I/O addresses */
#define OUTPUT_CHAR 0x9000   /* Write a character */
#define LED_PORT    0x9001   /* LED control */
#define TIMER_CTL   0x9002   /* Timer control */

/* Simple output handler */
static void handle_io_write(emu_device_t *dev, uint64_t addr, uint32_t value, int size) {
    (void)dev;
    (void)size;

    if (addr == 0) {  /* OUTPUT_CHAR */
        putchar(value & 0xFF);
        fflush(stdout);
    } else if (addr == 1) {  /* LED_PORT */
        printf("[LED: 0x%02X] ", value & 0xFF);
        fflush(stdout);
    } else if (addr == 2) {  /* TIMER_CTL */
        printf("[TIMER: %d] ", value & 0xFF);
        fflush(stdout);
    }
}

/* 8051 Demo program demonstrating all features */
static const uint8_t demo_program[] = {
    /* Program starts at 0x8000 */

    /* Setup DPTR for I/O */
    0x90, 0x90, 0x00,      /* MOV DPTR, #9000h - Output port */

    /* Print "8051" */
    0x74, '8',             /* MOV A, #'8' */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, '0',             /* MOV A, #'0' */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, '5',             /* MOV A, #'5' */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, '1',             /* MOV A, #'1' */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, ' ',             /* MOV A, #' ' */
    0xF0,                  /* MOVX @DPTR, A */

    /* Test arithmetic: 10 + 5 = 15 */
    0x74, 0x0A,            /* MOV A, #10 */
    0x24, 0x05,            /* ADD A, #5 - A = 15 */
    0xF5, 0x20,            /* MOV 20h, A */

    /* Test register operations */
    0x78, 0x01,            /* MOV R0, #1 */
    0x79, 0x02,            /* MOV R1, #2 */
    0x7A, 0x03,            /* MOV R2, #3 */

    /* Add registers: 1+2+3 = 6 */
    0xE8,                  /* MOV A, R0 */
    0x29,                  /* ADD A, R1 */
    0x2A,                  /* ADD A, R2 */
    0xF5, 0x21,            /* MOV 21h, A */

    /* Test logical: 0xFF AND 0x0F = 0x0F */
    0x74, 0xFF,            /* MOV A, #0FFh */
    0x54, 0x0F,            /* ANL A, #0Fh */
    0xF5, 0x22,            /* MOV 22h, A */

    /* LED patterns */
    0x90, 0x90, 0x01,      /* MOV DPTR, #9001h */
    0x74, 0xAA,            /* MOV A, #0AAh */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, 0x55,            /* MOV A, #55h */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, 0xFF,            /* MOV A, #0FFh */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, 0x00,            /* MOV A, #00h */
    0xF0,                  /* MOVX @DPTR, A */

    /* Timer */
    0x90, 0x90, 0x02,      /* MOV DPTR, #9002h */
    0x74, 0x01,            /* MOV A, #1 */
    0xF0,                  /* MOVX @DPTR, A */

    /* Count 5 to 1 */
    0x90, 0x90, 0x00,      /* MOV DPTR, #9000h */
    0x7B, 0x05,            /* MOV R3, #5 */

    /* loop: */
    0xEB,                  /* MOV A, R3 */
    0x24, '0',             /* ADD A, #'0' */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, ' ',             /* MOV A, #' ' */
    0xF0,                  /* MOVX @DPTR, A */
    0xDB, 0xF5,            /* DJNZ R3, loop (-11 bytes) */

    /* Newline */
    0x74, 0x0A,            /* MOV A, #'\n' */
    0xF0,                  /* MOVX @DPTR, A */

    /* Call subroutine */
    0x12, 0x80, 0x6E,      /* LCALL 806Eh */

    /* Print results */
    0x74, 'R',             /* MOV A, #'R' */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, '=',             /* MOV A, #'=' */
    0xF0,                  /* MOVX @DPTR, A */

    0xE5, 0x20,            /* MOV A, 20h */
    0x24, '0',             /* ADD A, #'0' */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, ',',             /* MOV A, #',' */
    0xF0,                  /* MOVX @DPTR, A */

    0xE5, 0x21,            /* MOV A, 21h */
    0x24, '0',             /* ADD A, #'0' */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, ',',             /* MOV A, #',' */
    0xF0,                  /* MOVX @DPTR, A */

    0xE5, 0x22,            /* MOV A, 22h */
    0x24, '0',             /* ADD A, #'0' */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, 0x0A,            /* MOV A, #'\n' */
    0xF0,                  /* MOVX @DPTR, A */

    /* Stop */
    0x80, 0xFE,            /* SJMP $ */

    /* Subroutine at 0x806E */
    0x74, 'O',             /* MOV A, #'O' */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, 'K',             /* MOV A, #'K' */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, '!',             /* MOV A, #'!' */
    0xF0,                  /* MOVX @DPTR, A */
    0x74, 0x0A,            /* MOV A, #'\n' */
    0xF0,                  /* MOVX @DPTR, A */
    0x22,                  /* RET */
};

int main(void) {
    printf("=== MCS-51/8051 CPU Demo ===\n");
    printf("Demonstrating all CPU capabilities\n\n");

    /* Register 8051 CPU */
    mcs51_register();

    /* Create CPU */
    emu_cpu_t *cpu = emu_cpu_create("mcs51");
    if (!cpu) {
        fprintf(stderr, "Failed to create CPU\n");
        return 1;
    }

    const emu_cpu_ops_t *ops = emu_cpu_find("mcs51");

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
    ram[0x0000] = 0x02;    /* LJMP instruction */
    ram[0x0001] = 0x80;    /* High byte of 0x8000 */
    ram[0x0002] = 0x00;    /* Low byte of 0x8000 */

    /* Create memory bus */
    emu_memory_bus_t *bus = emu_memory_bus_create();
    if (!bus) {
        fprintf(stderr, "Failed to create memory bus\n");
        free(ram);
        emu_cpu_destroy(cpu);
        return 1;
    }

    /* Map RAM in segments to avoid overlapping I/O */
    emu_memory_bus_add_region(bus, 0x0000, 0x9000, ram, true, NULL);

    /* Create I/O device */
    emu_device_t *io_device = emu_device_create("io");
    io_device->write = handle_io_write;
    emu_memory_bus_add_region(bus, 0x9000, 0x100, NULL, true, io_device);

    emu_memory_bus_add_region(bus, 0x9100, 0x6F00, ram + 0x9100, true, NULL);

    /* Connect bus to CPU */
    cpu->bus = bus;

    /* Reset CPU */
    ops->reset(cpu);

    printf("Reset complete. PC = 0x%04lX\n\n", (unsigned long)ops->get_pc(cpu));
    printf("Program output:\n");
    printf("----------------------------------------\n");

    /* Execute program */
    int max_instructions = 10000;
    int executed = 0;
    for (int i = 0; i < max_instructions; i++) {
        uint64_t pc = ops->get_pc(cpu);

        /* Stop at infinite loop (SJMP $) at 0x8068 */
        if (pc == 0x8068) {
            break;
        }

        /* Stop if PC is invalid */
        if (pc > 0xFFFF) {
            printf("\nError: Invalid PC = 0x%04lX after %d instructions\n", (unsigned long)pc, executed);
            break;
        }

        ops->step(cpu);
        executed++;
    }

    printf("\n----------------------------------------\n\n");
    printf("Executed %d instructions\n\n", executed);

    /* Show final CPU state */
    printf("Final CPU state:\n");
    printf("  ACC = 0x%02lX\n", (unsigned long)ops->get_reg(cpu, 0));
    printf("  B   = 0x%02lX\n", (unsigned long)ops->get_reg(cpu, 1));
    printf("  PSW = 0x%02lX\n", (unsigned long)ops->get_reg(cpu, 2));
    printf("  SP  = 0x%02lX\n", (unsigned long)ops->get_reg(cpu, 3));
    printf("  DPTR= 0x%04lX\n", (unsigned long)ops->get_reg(cpu, 4));
    printf("  PC  = 0x%04lX\n\n", (unsigned long)ops->get_pc(cpu));

    /* Show memory contents - access internal RAM from CPU structure */
    mcs51_cpu_t *mcs51 = (mcs51_cpu_t *)cpu->arch_data;
    printf("Memory contents (internal RAM):\n");
    printf("  0x20 = %d (arithmetic result: 10+5 = 15)\n", mcs51->iram[0x20]);
    printf("  0x21 = %d (register sum: 1+2+3 = 6)\n", mcs51->iram[0x21]);
    printf("  0x22 = %d (logic result: 0xFF & 0x0F = 15)\n\n", mcs51->iram[0x22]);

    printf("Demo completed successfully!\n");

    /* Cleanup */
    emu_device_destroy(io_device);
    emu_memory_bus_destroy(bus);
    free(ram);
    emu_cpu_destroy(cpu);

    return 0;
}
