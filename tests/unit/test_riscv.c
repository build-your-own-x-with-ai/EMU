#include "emu/cpu.h"
#include "emu/memory.h"
#include "cpu/riscv.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

extern void riscv_register(void);

static void test_create_destroy(void) {
    printf("Test: Create and destroy RISC-V CPU\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    assert(cpu != NULL);
    assert(cpu->arch_data != NULL);

    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_x0_hardwired_zero(void) {
    printf("Test: x0 is hardwired to zero\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    assert(cpu != NULL);

    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");
    assert(ops != NULL);

    /* x0 should read as zero */
    uint64_t val = ops->get_reg(cpu, 0);
    assert(val == 0);

    /* Try to write to x0 - should be ignored */
    ops->set_reg(cpu, 0, 0x12345678);
    val = ops->get_reg(cpu, 0);
    assert(val == 0);

    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_register_access(void) {
    printf("Test: Register read/write\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    assert(cpu != NULL);

    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");
    assert(ops != NULL);

    /* Test x1 */
    ops->set_reg(cpu, 1, 0xDEADBEEF);
    uint64_t val1 = ops->get_reg(cpu, 1);
    assert(val1 == 0xDEADBEEF);

    /* Test x31 */
    ops->set_reg(cpu, 31, 0x12345678);
    uint64_t val31 = ops->get_reg(cpu, 31);
    assert(val31 == 0x12345678);

    /* x0 should still be zero */
    uint64_t val0 = ops->get_reg(cpu, 0);
    assert(val0 == 0);

    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_pc_access(void) {
    printf("Test: PC read/write\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    assert(cpu != NULL);

    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");
    assert(ops != NULL);

    /* Initial PC should be 0 */
    uint64_t pc = ops->get_pc(cpu);
    assert(pc == 0);

    /* Set PC */
    ops->set_pc(cpu, 0x1000);
    pc = ops->get_pc(cpu);
    assert(pc == 0x1000);

    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_reset(void) {
    printf("Test: CPU reset\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    assert(cpu != NULL);

    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");
    assert(ops != NULL);

    /* Set some state */
    ops->set_reg(cpu, 5, 0xAAAAAAAA);
    ops->set_pc(cpu, 0x2000);

    /* Reset */
    ops->reset(cpu);

    /* Check state is cleared */
    uint64_t val = ops->get_reg(cpu, 5);
    assert(val == 0);

    uint64_t pc = ops->get_pc(cpu);
    assert(pc == 0);

    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_all_registers(void) {
    printf("Test: All 32 registers\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    assert(cpu != NULL);

    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");
    assert(ops != NULL);

    /* Write unique value to each register */
    for (int i = 0; i < 32; i++) {
        ops->set_reg(cpu, i, 0x1000 + i);
    }

    /* Verify each register (except x0) */
    for (int i = 0; i < 32; i++) {
        uint64_t expected = (i == 0) ? 0 : (0x1000 + i);
        uint64_t actual = ops->get_reg(cpu, i);
        assert(actual == expected);
    }

    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_instruction_fetch(void) {
    printf("Test: Instruction fetch from memory\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    assert(cpu != NULL);

    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");
    assert(ops != NULL);

    /* Create memory bus and add RAM */
    emu_memory_bus_t *bus = emu_memory_bus_create();
    assert(bus != NULL);

    uint8_t ram[1024];
    /* Place a simple instruction at address 0 */
    ram[0] = 0x13;  /* ADDI x1, x0, 1 (little-endian) */
    ram[1] = 0x00;
    ram[2] = 0x10;
    ram[3] = 0x00;

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* Set PC to 0 */
    ops->set_pc(cpu, 0);
    assert(ops->get_pc(cpu) == 0);

    /* Step CPU - should fetch instruction and increment PC */
    uint32_t cycles = ops->step(cpu);
    assert(cycles == 1);

    /* PC should have advanced by 4 */
    uint64_t pc = ops->get_pc(cpu);
    assert(pc == 4);

    /* Step again - PC should advance again */
    ops->step(cpu);
    pc = ops->get_pc(cpu);
    assert(pc == 8);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_fetch_from_different_pc(void) {
    printf("Test: Fetch from non-zero PC\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    assert(cpu != NULL);

    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");
    assert(ops != NULL);

    /* Create memory bus */
    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));  /* Fill with NOP-like instruction */

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* Start at PC = 0x100 */
    ops->set_pc(cpu, 0x100);

    ops->step(cpu);
    uint64_t pc = ops->get_pc(cpu);
    assert(pc == 0x104);

    ops->step(cpu);
    pc = ops->get_pc(cpu);
    assert(pc == 0x108);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

int main(void) {
    printf("Running RISC-V CPU structure tests\n\n");

    test_create_destroy();
    test_x0_hardwired_zero();
    test_register_access();
    test_pc_access();
    test_reset();
    test_all_registers();
    test_instruction_fetch();
    test_fetch_from_different_pc();

    printf("\nAll tests passed!\n");
    return 0;
}
