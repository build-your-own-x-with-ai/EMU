#include "emu/machine.h"
#include "emu/cpu.h"
#include "emu/memory.h"
#include "devices/uart.h"
#include "devices/timer.h"
#include "cpu/riscv.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Memory map for the demo system */
#define RAM_BASE    0x80000000
#define RAM_SIZE    (64 * 1024)  /* 64KB */
#define UART_BASE   0x10000000
#define TIMER_BASE  0x10001000

/* Simple RISC-V program: blink LED using timer and UART output */
static const uint32_t demo_program[] = {
    /* Entry point at 0x80000000 */
    /* Initialize stack pointer: li sp, 0x80010000 */
    0x80010137,  /* lui x2, 0x80010 */
    0x00010113,  /* addi x2, x2, 0 */

    /* Initialize UART: enable TX */
    /* li t0, 0x10000000 (UART base) */
    0x100002B7,  /* lui x5, 0x10000 */
    0x00028293,  /* addi x5, x5, 0 */

    /* li t1, 0x01 (TX enable) */
    0x00100313,  /* addi x6, x0, 1 */

    /* sw t1, 8(t0) (write to UART control) */
    0x0062A423,  /* sw x6, 8(x5) */

    /* Print "Hello" character by character */
    /* li t1, 'H' */
    0x04800313,  /* addi x6, x0, 72 */
    0x0062A023,  /* sw x6, 0(x5) */

    /* li t1, 'i' */
    0x06900313,  /* addi x6, x0, 105 */
    0x0062A023,  /* sw x6, 0(x5) */

    /* li t1, '\n' */
    0x00A00313,  /* addi x6, x0, 10 */
    0x0062A023,  /* sw x6, 0(x5) */

    /* Infinite loop */
    0x0000006F,  /* jal x0, 0 (loop forever) */
};

static void uart_output(void *ctx, uint8_t data) {
    (void)ctx;
    putchar(data);
    fflush(stdout);
}

int main(void) {
    printf("=== RISC-V Emulator Demo ===\n");
    printf("Simple program: Print 'Hi' via UART\n\n");

    /* Register RISC-V CPU */
    extern void riscv_register(void);
    riscv_register();

    /* Create machine */
    emu_machine_t *machine = emu_machine_create("riscv32");
    if (!machine) {
        fprintf(stderr, "Failed to create machine\n");
        return 1;
    }

    /* Create CPU */
    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    if (!cpu) {
        fprintf(stderr, "Failed to create CPU\n");
        emu_machine_destroy(machine);
        return 1;
    }

    /* Create memory */
    uint8_t *ram = malloc(RAM_SIZE);
    if (!ram) {
        fprintf(stderr, "Failed to allocate RAM\n");
        emu_cpu_destroy(cpu);
        emu_machine_destroy(machine);
        return 1;
    }
    memset(ram, 0, RAM_SIZE);

    /* Load demo program into RAM */
    memcpy(ram, demo_program, sizeof(demo_program));

    /* Create memory bus */
    emu_memory_bus_t *bus = emu_memory_bus_create();
    if (!bus) {
        fprintf(stderr, "Failed to create memory bus\n");
        free(ram);
        emu_cpu_destroy(cpu);
        emu_machine_destroy(machine);
        return 1;
    }

    /* Map RAM */
    emu_memory_bus_add_region(bus, RAM_BASE, RAM_SIZE, ram, true, NULL);

    /* Create and map UART */
    emu_device_t *uart = uart_create();
    if (!uart) {
        fprintf(stderr, "Failed to create UART\n");
        emu_memory_bus_destroy(bus);
        free(ram);
        emu_cpu_destroy(cpu);
        emu_machine_destroy(machine);
        return 1;
    }

    uart_set_output_callback(uart, uart_output, NULL);
    emu_memory_bus_add_region(bus, UART_BASE, 0x1000, NULL, true, uart);

    /* Create and map timer */
    emu_device_t *timer = timer_create();
    if (!timer) {
        fprintf(stderr, "Failed to create timer\n");
        emu_device_destroy(uart);
        emu_memory_bus_destroy(bus);
        free(ram);
        emu_cpu_destroy(cpu);
        emu_machine_destroy(machine);
        return 1;
    }

    emu_memory_bus_add_region(bus, TIMER_BASE, 0x1000, NULL, true, timer);

    /* Connect bus to CPU */
    cpu->bus = bus;

    /* Set PC to entry point */
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");
    ops->set_pc(cpu, RAM_BASE);

    printf("Starting execution at 0x%08X\n", RAM_BASE);
    printf("Output from UART:\n");
    printf("----------------------------------------\n");

    /* Run for a limited number of cycles */
    for (int i = 0; i < 100; i++) {
        ops->step(cpu);

        /* Tick devices */
        timer->tick(timer, 1);
    }

    printf("\n----------------------------------------\n");
    printf("Execution completed\n");

    /* Cleanup */
    emu_device_destroy(timer);
    emu_device_destroy(uart);
    emu_memory_bus_destroy(bus);
    free(ram);
    emu_cpu_destroy(cpu);
    emu_machine_destroy(machine);

    return 0;
}
