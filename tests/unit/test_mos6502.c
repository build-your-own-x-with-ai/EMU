#include "cpu/mos6502.h"
#include "emu/cpu.h"
#include "emu/memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>

static void test_6502_create(void) {
    printf("Test: Create and destroy 6502 CPU\n");

    mos6502_register();

    emu_cpu_t *cpu = emu_cpu_create("mos6502");
    assert(cpu != NULL);
    assert(cpu->arch_data != NULL);

    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_6502_reset(void) {
    printf("Test: 6502 CPU reset\n");

    mos6502_register();

    emu_cpu_t *cpu = emu_cpu_create("mos6502");
    const emu_cpu_ops_t *ops = emu_cpu_find("mos6502");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t rom[0x10000];
    memset(rom, 0, sizeof(rom));

    /* Set reset vector to 0x8000 */
    rom[0xFFFC] = 0x00;
    rom[0xFFFD] = 0x80;

    emu_memory_bus_add_region(bus, 0x0000, 0x10000, rom, false, NULL);
    cpu->bus = bus;

    ops->reset(cpu);

    /* PC should be 0x8000 */
    assert(ops->get_pc(cpu) == 0x8000);

    /* SP should be 0xFD */
    assert(ops->get_reg(cpu, 3) == 0xFD);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_6502_lda_immediate(void) {
    printf("Test: 6502 LDA immediate\n");

    mos6502_register();

    emu_cpu_t *cpu = emu_cpu_create("mos6502");
    const emu_cpu_ops_t *ops = emu_cpu_find("mos6502");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t rom[0x10000];
    memset(rom, 0, sizeof(rom));

    /* LDA #$42 */
    rom[0x8000] = 0xA9;
    rom[0x8001] = 0x42;

    /* Reset vector */
    rom[0xFFFC] = 0x00;
    rom[0xFFFD] = 0x80;

    emu_memory_bus_add_region(bus, 0x0000, 0x10000, rom, false, NULL);
    cpu->bus = bus;

    ops->reset(cpu);
    ops->step(cpu);

    /* A should be 0x42 */
    assert(ops->get_reg(cpu, 0) == 0x42);

    /* PC should be 0x8002 */
    assert(ops->get_pc(cpu) == 0x8002);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_6502_transfers(void) {
    printf("Test: 6502 register transfers\n");

    mos6502_register();

    emu_cpu_t *cpu = emu_cpu_create("mos6502");
    const emu_cpu_ops_t *ops = emu_cpu_find("mos6502");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t rom[0x10000];
    memset(rom, 0, sizeof(rom));

    /* LDA #$55 */
    rom[0x8000] = 0xA9;
    rom[0x8001] = 0x55;

    /* TAX */
    rom[0x8002] = 0xAA;

    /* TAY */
    rom[0x8003] = 0xA8;

    /* Reset vector */
    rom[0xFFFC] = 0x00;
    rom[0xFFFD] = 0x80;

    emu_memory_bus_add_region(bus, 0x0000, 0x10000, rom, false, NULL);
    cpu->bus = bus;

    ops->reset(cpu);
    ops->step(cpu);  /* LDA #$55 */
    assert(ops->get_reg(cpu, 0) == 0x55);

    ops->step(cpu);  /* TAX */
    assert(ops->get_reg(cpu, 1) == 0x55);

    ops->step(cpu);  /* TAY */
    assert(ops->get_reg(cpu, 2) == 0x55);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_6502_stack(void) {
    printf("Test: 6502 stack operations\n");

    mos6502_register();

    emu_cpu_t *cpu = emu_cpu_create("mos6502");
    const emu_cpu_ops_t *ops = emu_cpu_find("mos6502");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t rom[0x10000];
    memset(rom, 0, sizeof(rom));

    /* LDA #$42 */
    rom[0x8000] = 0xA9;
    rom[0x8001] = 0x42;

    /* PHA */
    rom[0x8002] = 0x48;

    /* LDA #$00 */
    rom[0x8003] = 0xA9;
    rom[0x8004] = 0x00;

    /* PLA */
    rom[0x8005] = 0x68;

    /* Reset vector */
    rom[0xFFFC] = 0x00;
    rom[0xFFFD] = 0x80;

    emu_memory_bus_add_region(bus, 0x0000, 0x10000, rom, true, NULL);
    cpu->bus = bus;

    ops->reset(cpu);

    uint8_t sp_before = ops->get_reg(cpu, 3);

    ops->step(cpu);  /* LDA #$42 */
    ops->step(cpu);  /* PHA */

    /* SP should have decreased */
    assert(ops->get_reg(cpu, 3) == sp_before - 1);

    ops->step(cpu);  /* LDA #$00 */
    assert(ops->get_reg(cpu, 0) == 0x00);

    ops->step(cpu);  /* PLA */

    /* A should be 0x42 again */
    assert(ops->get_reg(cpu, 0) == 0x42);

    /* SP should be back */
    assert(ops->get_reg(cpu, 3) == sp_before);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

int main(void) {
    printf("Running MOS 6502 CPU tests\n\n");

    test_6502_create();
    test_6502_reset();
    test_6502_lda_immediate();
    test_6502_transfers();
    test_6502_stack();

    printf("\nAll tests passed!\n");
    return 0;
}
