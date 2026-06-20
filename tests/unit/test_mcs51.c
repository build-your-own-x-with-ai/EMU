#include "cpu/mcs51.h"
#include "emu/cpu.h"
#include "emu/memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>

static void test_mcs51_create(void) {
    printf("Test: Create and destroy MCS-51 CPU\n");

    mcs51_register();

    emu_cpu_t *cpu = emu_cpu_create("mcs51");
    assert(cpu != NULL);
    assert(cpu->arch_data != NULL);

    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_mcs51_reset(void) {
    printf("Test: MCS-51 CPU reset\n");

    mcs51_register();

    emu_cpu_t *cpu = emu_cpu_create("mcs51");
    const emu_cpu_ops_t *ops = emu_cpu_find("mcs51");

    ops->reset(cpu);

    /* PC should be 0 */
    assert(ops->get_pc(cpu) == 0x0000);

    /* SP should be 0x07 */
    assert(ops->get_reg(cpu, 3) == 0x07);

    /* ACC should be 0 */
    assert(ops->get_reg(cpu, 0) == 0x00);

    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_mcs51_mov_immediate(void) {
    printf("Test: MCS-51 MOV A, #data\n");

    mcs51_register();

    emu_cpu_t *cpu = emu_cpu_create("mcs51");
    const emu_cpu_ops_t *ops = emu_cpu_find("mcs51");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t rom[256];
    memset(rom, 0, sizeof(rom));

    /* MOV A, #0x42 */
    rom[0] = 0x74;
    rom[1] = 0x42;

    emu_memory_bus_add_region(bus, 0x0000, 256, rom, false, NULL);
    cpu->bus = bus;

    ops->reset(cpu);
    ops->step(cpu);

    /* ACC should be 0x42 */
    assert(ops->get_reg(cpu, 0) == 0x42);

    /* PC should be 2 */
    assert(ops->get_pc(cpu) == 0x0002);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_mcs51_add(void) {
    printf("Test: MCS-51 ADD instruction\n");

    mcs51_register();

    emu_cpu_t *cpu = emu_cpu_create("mcs51");
    const emu_cpu_ops_t *ops = emu_cpu_find("mcs51");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t rom[256];
    memset(rom, 0, sizeof(rom));

    /* MOV A, #0x10 */
    rom[0] = 0x74;
    rom[1] = 0x10;

    /* ADD A, #0x20 */
    rom[2] = 0x24;
    rom[3] = 0x20;

    emu_memory_bus_add_region(bus, 0x0000, 256, rom, false, NULL);
    cpu->bus = bus;

    ops->reset(cpu);
    ops->step(cpu);  /* MOV A, #0x10 */
    ops->step(cpu);  /* ADD A, #0x20 */

    /* ACC should be 0x30 */
    assert(ops->get_reg(cpu, 0) == 0x30);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_mcs51_inc_dec(void) {
    printf("Test: MCS-51 INC/DEC instructions\n");

    mcs51_register();

    emu_cpu_t *cpu = emu_cpu_create("mcs51");
    const emu_cpu_ops_t *ops = emu_cpu_find("mcs51");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t rom[256];
    memset(rom, 0, sizeof(rom));

    /* MOV A, #0x10 */
    rom[0] = 0x74;
    rom[1] = 0x10;

    /* INC A */
    rom[2] = 0x04;

    /* DEC A */
    rom[3] = 0x14;

    emu_memory_bus_add_region(bus, 0x0000, 256, rom, false, NULL);
    cpu->bus = bus;

    ops->reset(cpu);
    ops->step(cpu);  /* MOV A, #0x10 */
    assert(ops->get_reg(cpu, 0) == 0x10);

    ops->step(cpu);  /* INC A */
    assert(ops->get_reg(cpu, 0) == 0x11);

    ops->step(cpu);  /* DEC A */
    assert(ops->get_reg(cpu, 0) == 0x10);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_mcs51_sjmp(void) {
    printf("Test: MCS-51 SJMP (short jump)\n");

    mcs51_register();

    emu_cpu_t *cpu = emu_cpu_create("mcs51");
    const emu_cpu_ops_t *ops = emu_cpu_find("mcs51");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t rom[256];
    memset(rom, 0, sizeof(rom));

    /* SJMP +5 (skip 5 bytes forward) */
    rom[0] = 0x80;
    rom[1] = 0x05;

    emu_memory_bus_add_region(bus, 0x0000, 256, rom, false, NULL);
    cpu->bus = bus;

    ops->reset(cpu);
    ops->step(cpu);

    /* PC should be at 0x02 + 0x05 = 0x07 */
    assert(ops->get_pc(cpu) == 0x0007);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_mcs51_ljmp(void) {
    printf("Test: MCS-51 LJMP (long jump)\n");

    mcs51_register();

    emu_cpu_t *cpu = emu_cpu_create("mcs51");
    const emu_cpu_ops_t *ops = emu_cpu_find("mcs51");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t rom[256];
    memset(rom, 0, sizeof(rom));

    /* LJMP 0x1234 */
    rom[0] = 0x02;
    rom[1] = 0x12;
    rom[2] = 0x34;

    emu_memory_bus_add_region(bus, 0x0000, 256, rom, false, NULL);
    cpu->bus = bus;

    ops->reset(cpu);
    ops->step(cpu);

    /* PC should be 0x1234 */
    assert(ops->get_pc(cpu) == 0x1234);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_mcs51_mov_dptr(void) {
    printf("Test: MCS-51 MOV DPTR, #data16\n");

    mcs51_register();

    emu_cpu_t *cpu = emu_cpu_create("mcs51");
    const emu_cpu_ops_t *ops = emu_cpu_find("mcs51");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t rom[256];
    memset(rom, 0, sizeof(rom));

    /* MOV DPTR, #0x1234 */
    rom[0] = 0x90;
    rom[1] = 0x12;
    rom[2] = 0x34;

    emu_memory_bus_add_region(bus, 0x0000, 256, rom, false, NULL);
    cpu->bus = bus;

    ops->reset(cpu);
    ops->step(cpu);

    /* DPTR should be 0x1234 */
    assert(ops->get_reg(cpu, 4) == 0x1234);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_mcs51_registers(void) {
    printf("Test: MCS-51 register bank access\n");

    mcs51_register();

    emu_cpu_t *cpu = emu_cpu_create("mcs51");
    const emu_cpu_ops_t *ops = emu_cpu_find("mcs51");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t rom[256];
    memset(rom, 0, sizeof(rom));

    /* MOV R0, #0x55 */
    rom[0] = 0x78;
    rom[1] = 0x55;

    /* MOV R7, #0xAA */
    rom[2] = 0x7F;
    rom[3] = 0xAA;

    emu_memory_bus_add_region(bus, 0x0000, 256, rom, false, NULL);
    cpu->bus = bus;

    ops->reset(cpu);
    ops->step(cpu);

    /* R0 should be 0x55 */
    assert(ops->get_reg(cpu, 8) == 0x55);

    ops->step(cpu);

    /* R7 should be 0xAA */
    assert(ops->get_reg(cpu, 15) == 0xAA);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

int main(void) {
    printf("Running MCS-51 CPU tests\n\n");

    test_mcs51_create();
    test_mcs51_reset();
    test_mcs51_mov_immediate();
    test_mcs51_add();
    test_mcs51_inc_dec();
    test_mcs51_sjmp();
    test_mcs51_ljmp();
    test_mcs51_mov_dptr();
    test_mcs51_registers();

    printf("\nAll tests passed!\n");
    return 0;
}
