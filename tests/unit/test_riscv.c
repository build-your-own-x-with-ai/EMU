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

static void test_decode_r_type(void) {
    printf("Test: Decode R-type instruction (ADD)\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    assert(cpu != NULL);

    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");
    assert(ops != NULL);

    /* Create memory bus */
    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];

    /* ADD x3, x1, x2 = 0x002081B3
     * opcode=0x33 (OP), rd=3, funct3=0, rs1=1, rs2=2, funct7=0 */
    uint32_t inst = 0x002081B3;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    ops->set_pc(cpu, 0);

    /* Decoder should parse this without crashing */
    uint32_t cycles = ops->step(cpu);
    assert(cycles == 1);
    assert(ops->get_pc(cpu) == 4);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_decode_fields(void) {
    printf("Test: Instruction field extraction\n");

    /* Test with ADD x5, x10, x15
     * Format: funct7[31:25] rs2[24:20] rs1[19:15] funct3[14:12] rd[11:7] opcode[6:0]
     * funct7=0x00, rs2=15, rs1=10, funct3=0, rd=5, opcode=0x33
     * Binary: 0000000 01111 01010 000 00101 0110011
     * Hex: 0x00F502B3 */
    uint32_t inst = 0x00F502B3;

    assert(get_opcode(inst) == 0x33);
    assert(get_rd(inst) == 5);
    assert(get_funct3(inst) == 0);
    assert(get_rs1(inst) == 10);
    assert(get_rs2(inst) == 15);
    assert(get_funct7(inst) == 0);

    /* Test with SUB x7, x8, x9
     * funct7=0x20, rs2=9, rs1=8, funct3=0, rd=7, opcode=0x33
     * Binary: 0100000 01001 01000 000 00111 0110011
     * Hex: 0x409403B3 */
    inst = 0x409403B3;

    assert(get_opcode(inst) == 0x33);
    assert(get_rd(inst) == 7);
    assert(get_funct3(inst) == 0);
    assert(get_rs1(inst) == 8);
    assert(get_rs2(inst) == 9);
    assert(get_funct7(inst) == 0x20);

    printf("  PASS\n");
}

static void test_alu_add(void) {
    printf("Test: R-type ADD instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];

    /* ADD x3, x1, x2: result = x1 + x2 */
    uint32_t inst = 0x002081B3;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 1, 5);
    ops->set_reg(cpu, 2, 3);

    ops->step(cpu);

    assert(ops->get_reg(cpu, 3) == 8);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_alu_sub(void) {
    printf("Test: R-type SUB instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];

    /* SUB x3, x1, x2: result = x1 - x2 */
    uint32_t inst = 0x402081B3;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 1, 10);
    ops->set_reg(cpu, 2, 3);

    ops->step(cpu);

    assert(ops->get_reg(cpu, 3) == 7);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_alu_logical(void) {
    printf("Test: R-type XOR, OR, AND instructions\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    ops->set_reg(cpu, 1, 0xF0F0F0F0);
    ops->set_reg(cpu, 2, 0x0F0F0F0F);

    /* XOR x3, x1, x2: 0xFFFFFFFF */
    uint32_t inst_xor = 0x0020C1B3;
    ram[0] = inst_xor & 0xFF;
    ram[1] = (inst_xor >> 8) & 0xFF;
    ram[2] = (inst_xor >> 16) & 0xFF;
    ram[3] = (inst_xor >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);
    assert(ops->get_reg(cpu, 3) == 0xFFFFFFFF);

    /* OR x4, x1, x2: 0xFFFFFFFF */
    uint32_t inst_or = 0x0020E233;
    ram[4] = inst_or & 0xFF;
    ram[5] = (inst_or >> 8) & 0xFF;
    ram[6] = (inst_or >> 16) & 0xFF;
    ram[7] = (inst_or >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 4) == 0xFFFFFFFF);

    /* AND x5, x1, x2: 0x00000000 */
    uint32_t inst_and = 0x0020F2B3;
    ram[8] = inst_and & 0xFF;
    ram[9] = (inst_and >> 8) & 0xFF;
    ram[10] = (inst_and >> 16) & 0xFF;
    ram[11] = (inst_and >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 5) == 0x00000000);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_alu_shifts(void) {
    printf("Test: R-type SLL, SRL, SRA instructions\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    ops->set_reg(cpu, 1, 0x00000008);
    ops->set_reg(cpu, 2, 2);

    /* SLL x3, x1, x2: 0x00000008 << 2 = 0x00000020 */
    uint32_t inst_sll = 0x002091B3;
    ram[0] = inst_sll & 0xFF;
    ram[1] = (inst_sll >> 8) & 0xFF;
    ram[2] = (inst_sll >> 16) & 0xFF;
    ram[3] = (inst_sll >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);
    assert(ops->get_reg(cpu, 3) == 0x00000020);

    /* SRL x4, x1, x2: 0x00000008 >> 2 = 0x00000002 */
    ops->set_reg(cpu, 1, 0x00000008);
    uint32_t inst_srl = 0x0020D233;
    ram[4] = inst_srl & 0xFF;
    ram[5] = (inst_srl >> 8) & 0xFF;
    ram[6] = (inst_srl >> 16) & 0xFF;
    ram[7] = (inst_srl >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 4) == 0x00000002);

    /* SRA x5, x1, x2: arithmetic shift (sign extend) */
    ops->set_reg(cpu, 1, 0x80000000);  /* Negative number */
    uint32_t inst_sra = 0x4020D2B3;
    ram[8] = inst_sra & 0xFF;
    ram[9] = (inst_sra >> 8) & 0xFF;
    ram[10] = (inst_sra >> 16) & 0xFF;
    ram[11] = (inst_sra >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 5) == 0xE0000000);  /* Sign extended */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_alu_comparison(void) {
    printf("Test: R-type SLT, SLTU instructions\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* SLT x3, x1, x2: signed comparison */
    ops->set_reg(cpu, 1, (uint32_t)-5);  /* -5 as signed */
    ops->set_reg(cpu, 2, 3);

    uint32_t inst_slt = 0x0020A1B3;
    ram[0] = inst_slt & 0xFF;
    ram[1] = (inst_slt >> 8) & 0xFF;
    ram[2] = (inst_slt >> 16) & 0xFF;
    ram[3] = (inst_slt >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);
    assert(ops->get_reg(cpu, 3) == 1);  /* -5 < 3 (signed) */

    /* SLTU x4, x1, x2: unsigned comparison */
    ops->set_reg(cpu, 1, (uint32_t)-5);  /* Large unsigned value */
    ops->set_reg(cpu, 2, 3);

    uint32_t inst_sltu = 0x0020B233;
    ram[4] = inst_sltu & 0xFF;
    ram[5] = (inst_sltu >> 8) & 0xFF;
    ram[6] = (inst_sltu >> 16) & 0xFF;
    ram[7] = (inst_sltu >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 4) == 0);  /* 0xFFFFFFFB > 3 (unsigned) */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_decode_i_type(void) {
    printf("Test: Decode I-type instruction (ADDI)\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];

    /* ADDI x1, x0, 42
     * Format: imm[31:20] rs1[19:15] funct3[14:12] rd[11:7] opcode[6:0]
     * imm=42, rs1=0, funct3=0, rd=1, opcode=0x13 */
    uint32_t imm = 42;
    uint32_t inst = (imm << 20) | (0 << 15) | (0 << 12) | (1 << 7) | 0x13;

    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    ops->set_pc(cpu, 0);

    /* Decoder should parse this without crashing */
    uint32_t cycles = ops->step(cpu);
    assert(cycles == 1);
    assert(ops->get_pc(cpu) == 4);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_decode_i_immediate(void) {
    printf("Test: I-type immediate extraction\n");

    /* Positive immediate: ADDI x1, x0, 42 */
    uint32_t inst = 0x02A00093;
    int32_t imm = get_imm_i(inst);
    assert(imm == 42);

    /* Negative immediate: ADDI x1, x0, -1 */
    inst = 0xFFF00093;
    imm = get_imm_i(inst);
    assert(imm == -1);

    /* Max positive: 2047 */
    inst = 0x7FF00093;
    imm = get_imm_i(inst);
    assert(imm == 2047);

    /* Max negative: -2048 */
    inst = 0x80000093;
    imm = get_imm_i(inst);
    assert(imm == -2048);

    printf("  PASS\n");
}

static void test_alu_addi(void) {
    printf("Test: I-type ADDI instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];

    /* ADDI x1, x0, 42 */
    uint32_t inst = 0x02A00093;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    assert(ops->get_reg(cpu, 1) == 42);

    /* ADDI x2, x1, -10 (test negative immediate) */
    uint32_t inst2 = 0xFF608113;
    ram[4] = inst2 & 0xFF;
    ram[5] = (inst2 >> 8) & 0xFF;
    ram[6] = (inst2 >> 16) & 0xFF;
    ram[7] = (inst2 >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 2) == 32);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_alu_i_logical(void) {
    printf("Test: I-type XORI, ORI, ANDI instructions\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    ops->set_reg(cpu, 1, 0xF0F0F0F0);

    /* XORI x2, x1, 0xFF: flip lower 8 bits */
    uint32_t inst_xori = 0x0FF0C113;
    ram[0] = inst_xori & 0xFF;
    ram[1] = (inst_xori >> 8) & 0xFF;
    ram[2] = (inst_xori >> 16) & 0xFF;
    ram[3] = (inst_xori >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);
    assert(ops->get_reg(cpu, 2) == 0xF0F0F00F);

    /* ORI x3, x1, 0x0F */
    uint32_t inst_ori = 0x00F0E193;
    ram[4] = inst_ori & 0xFF;
    ram[5] = (inst_ori >> 8) & 0xFF;
    ram[6] = (inst_ori >> 16) & 0xFF;
    ram[7] = (inst_ori >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 3) == 0xF0F0F0FF);

    /* ANDI x4, x1, 0x0FF */
    uint32_t inst_andi = 0x0FF0F213;
    ram[8] = inst_andi & 0xFF;
    ram[9] = (inst_andi >> 8) & 0xFF;
    ram[10] = (inst_andi >> 16) & 0xFF;
    ram[11] = (inst_andi >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 4) == 0x000000F0);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_alu_i_shifts(void) {
    printf("Test: I-type SLLI, SRLI, SRAI instructions\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    ops->set_reg(cpu, 1, 0x00000008);

    /* SLLI x2, x1, 2: 0x00000008 << 2 = 0x00000020 */
    uint32_t inst_slli = 0x00209113;
    ram[0] = inst_slli & 0xFF;
    ram[1] = (inst_slli >> 8) & 0xFF;
    ram[2] = (inst_slli >> 16) & 0xFF;
    ram[3] = (inst_slli >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);
    assert(ops->get_reg(cpu, 2) == 0x00000020);

    /* SRLI x3, x1, 2: 0x00000008 >> 2 = 0x00000002 */
    uint32_t inst_srli = 0x0020D193;
    ram[4] = inst_srli & 0xFF;
    ram[5] = (inst_srli >> 8) & 0xFF;
    ram[6] = (inst_srli >> 16) & 0xFF;
    ram[7] = (inst_srli >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 3) == 0x00000002);

    /* SRAI x4, x1, 2: arithmetic shift with negative number */
    ops->set_reg(cpu, 1, 0x80000000);
    uint32_t inst_srai = 0x4020D213;
    ram[8] = inst_srai & 0xFF;
    ram[9] = (inst_srai >> 8) & 0xFF;
    ram[10] = (inst_srai >> 16) & 0xFF;
    ram[11] = (inst_srai >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 4) == 0xE0000000);  /* Sign extended */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_alu_i_comparison(void) {
    printf("Test: I-type SLTI, SLTIU instructions\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* SLTI x2, x1, 10: signed comparison */
    ops->set_reg(cpu, 1, 5);
    uint32_t inst_slti = 0x00A0A113;
    ram[0] = inst_slti & 0xFF;
    ram[1] = (inst_slti >> 8) & 0xFF;
    ram[2] = (inst_slti >> 16) & 0xFF;
    ram[3] = (inst_slti >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);
    assert(ops->get_reg(cpu, 2) == 1);  /* 5 < 10 */

    /* SLTIU x3, x1, 10: unsigned comparison */
    ops->set_reg(cpu, 1, 15);
    uint32_t inst_sltiu = 0x00A0B193;
    ram[4] = inst_sltiu & 0xFF;
    ram[5] = (inst_sltiu >> 8) & 0xFF;
    ram[6] = (inst_sltiu >> 16) & 0xFF;
    ram[7] = (inst_sltiu >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 3) == 0);  /* 15 >= 10 */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_load_word(void) {
    printf("Test: LW (load word) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0, sizeof(ram));

    /* Place test data at address 0x100 */
    ram[0x100] = 0xEF;
    ram[0x101] = 0xBE;
    ram[0x102] = 0xAD;
    ram[0x103] = 0xDE;

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* LW x1, 0x100(x0): load from address 0x100 */
    uint32_t inst = 0x10002083;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    assert(ops->get_reg(cpu, 1) == 0xDEADBEEF);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_load_byte(void) {
    printf("Test: LB (load byte signed) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0, sizeof(ram));

    /* Test positive byte */
    ram[0x100] = 0x42;
    /* Test negative byte */
    ram[0x101] = 0xFF;

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* LB x1, 0x100(x0): load positive byte */
    uint32_t inst = 0x10000083;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);
    assert(ops->get_reg(cpu, 1) == 0x42);

    /* LB x2, 0x101(x0): load negative byte (sign-extended) */
    uint32_t inst2 = 0x10100103;
    ram[4] = inst2 & 0xFF;
    ram[5] = (inst2 >> 8) & 0xFF;
    ram[6] = (inst2 >> 16) & 0xFF;
    ram[7] = (inst2 >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 2) == 0xFFFFFFFF);  /* Sign-extended */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_load_byte_unsigned(void) {
    printf("Test: LBU (load byte unsigned) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0, sizeof(ram));

    ram[0x100] = 0xFF;

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* LBU x1, 0x100(x0): load unsigned byte (zero-extended) */
    uint32_t inst = 0x10004083;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);
    assert(ops->get_reg(cpu, 1) == 0x000000FF);  /* Zero-extended */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_load_halfword(void) {
    printf("Test: LH, LHU (load halfword) instructions\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0, sizeof(ram));

    /* Place negative halfword */
    ram[0x100] = 0xFF;
    ram[0x101] = 0xFF;

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* LH x1, 0x100(x0): signed halfword */
    uint32_t inst = 0x10001083;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);
    assert(ops->get_reg(cpu, 1) == 0xFFFFFFFF);  /* Sign-extended */

    /* LHU x2, 0x100(x0): unsigned halfword */
    uint32_t inst2 = 0x10005103;
    ram[4] = inst2 & 0xFF;
    ram[5] = (inst2 >> 8) & 0xFF;
    ram[6] = (inst2 >> 16) & 0xFF;
    ram[7] = (inst2 >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 2) == 0x0000FFFF);  /* Zero-extended */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_load_with_offset(void) {
    printf("Test: Load with base+offset addressing\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0, sizeof(ram));

    ram[0x150] = 0x42;

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* Set base register */
    ops->set_reg(cpu, 2, 0x100);

    /* LW x1, 0x50(x2): load from base + offset */
    uint32_t inst = 0x05012083;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    assert(ops->get_reg(cpu, 1) == 0x42);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_store_word(void) {
    printf("Test: SW (store word) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* SW x1, 0x100(x0): store to address 0x100 */
    ops->set_reg(cpu, 1, 0xDEADBEEF);

    uint32_t inst = 0x10102023;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    assert(ram[0x100] == 0xEF);
    assert(ram[0x101] == 0xBE);
    assert(ram[0x102] == 0xAD);
    assert(ram[0x103] == 0xDE);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_store_byte(void) {
    printf("Test: SB (store byte) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* SB x1, 0x100(x0): store byte */
    ops->set_reg(cpu, 1, 0xDEADBEEF);

    uint32_t inst = 0x10100023;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    assert(ram[0x100] == 0xEF);  /* Only lower byte */
    assert(ram[0x101] == 0x00);  /* Rest untouched */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_store_halfword(void) {
    printf("Test: SH (store halfword) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* SH x1, 0x100(x0): store halfword */
    ops->set_reg(cpu, 1, 0xDEADBEEF);

    uint32_t inst = 0x10101023;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    assert(ram[0x100] == 0xEF);  /* Lower halfword */
    assert(ram[0x101] == 0xBE);
    assert(ram[0x102] == 0x00);  /* Rest untouched */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_store_with_offset(void) {
    printf("Test: Store with base+offset addressing\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* Set base register and value */
    ops->set_reg(cpu, 2, 0x100);
    ops->set_reg(cpu, 3, 0x42);

    /* SW x3, 0x50(x2): store to base + offset */
    uint32_t inst = 0x04312823;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    assert(ram[0x150] == 0x42);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_load_store_roundtrip(void) {
    printf("Test: Load/store roundtrip\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* Store a value */
    ops->set_reg(cpu, 1, 0x12345678);

    /* SW x1, 0x200(x0) */
    uint32_t inst_sw = 0x20102023;
    ram[0] = inst_sw & 0xFF;
    ram[1] = (inst_sw >> 8) & 0xFF;
    ram[2] = (inst_sw >> 16) & 0xFF;
    ram[3] = (inst_sw >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    /* Load it back */
    /* LW x2, 0x200(x0) */
    uint32_t inst_lw = 0x20002103;
    ram[4] = inst_lw & 0xFF;
    ram[5] = (inst_lw >> 8) & 0xFF;
    ram[6] = (inst_lw >> 16) & 0xFF;
    ram[7] = (inst_lw >> 24) & 0xFF;

    ops->step(cpu);

    assert(ops->get_reg(cpu, 2) == 0x12345678);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_lui(void) {
    printf("Test: LUI (load upper immediate) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* LUI x1, 0x12345: load 0x12345 into upper 20 bits */
    uint32_t inst = 0x123450B7;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    assert(ops->get_reg(cpu, 1) == 0x12345000);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_auipc(void) {
    printf("Test: AUIPC (add upper immediate to PC) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* AUIPC x1, 0x1000: rd = PC + (0x1000 << 12) */
    uint32_t inst = 0x01000097;
    ram[0x100] = inst & 0xFF;
    ram[0x101] = (inst >> 8) & 0xFF;
    ram[0x102] = (inst >> 16) & 0xFF;
    ram[0x103] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0x100);
    ops->step(cpu);

    /* Result should be 0x100 + 0x1000000 = 0x1000100 */
    assert(ops->get_reg(cpu, 1) == 0x1000100);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_lui_auipc_combo(void) {
    printf("Test: LUI + ADDI to build 32-bit constant\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* Build 0x12345678:
     * LUI x1, 0x12346 (0x12346000)
     * ADDI x1, x1, 0x678 (add lower 12 bits) */

    /* LUI x1, 0x12346 */
    uint32_t inst_lui = 0x123460B7;
    ram[0] = inst_lui & 0xFF;
    ram[1] = (inst_lui >> 8) & 0xFF;
    ram[2] = (inst_lui >> 16) & 0xFF;
    ram[3] = (inst_lui >> 24) & 0xFF;

    /* ADDI x1, x1, 0x678 */
    uint32_t inst_addi = 0x67808093;
    ram[4] = inst_addi & 0xFF;
    ram[5] = (inst_addi >> 8) & 0xFF;
    ram[6] = (inst_addi >> 16) & 0xFF;
    ram[7] = (inst_addi >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);  /* LUI */
    ops->step(cpu);  /* ADDI */

    assert(ops->get_reg(cpu, 1) == 0x12346678);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_decode_b_immediate(void) {
    printf("Test: B-type immediate extraction\n");

    /* BEQ with offset +8 (0x8)
     * B-type: imm[12|10:5] rs2 rs1 funct3 imm[4:1|11] opcode
     * offset=8: imm[12:1] = 0x004 (bits: 0 0000 0100)
     * imm[12]=0, imm[11]=0, imm[10:5]=000001, imm[4:1]=0000 */
    uint32_t inst = 0x00208463;  /* BEQ x1, x2, 8 */
    int32_t imm = get_imm_b(inst);
    assert(imm == 8);

    /* BEQ with offset -4 (0xFFC)
     * offset=-4: imm[12:1] = 0xFFE (sign-extended) */
    inst = 0xFE208EE3;  /* BEQ x1, x2, -4 */
    imm = get_imm_b(inst);
    assert(imm == -4);

    /* BEQ with offset +16 */
    inst = 0x00208863;
    imm = get_imm_b(inst);
    assert(imm == 16);

    printf("  PASS\n");
}

static void test_decode_branch_instruction(void) {
    printf("Test: Decode branch instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* BEQ x1, x2, 8 */
    uint32_t inst = 0x00208463;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 1, 5);
    ops->set_reg(cpu, 2, 5);

    /* Decoder should parse without crashing */
    uint32_t cycles = ops->step(cpu);
    assert(cycles == 1);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_branch_beq(void) {
    printf("Test: BEQ (branch if equal) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* BEQ x1, x2, 8: branch taken if x1 == x2 */
    uint32_t inst = 0x00208463;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 1, 5);
    ops->set_reg(cpu, 2, 5);  /* Equal */

    ops->step(cpu);
    assert(ops->get_pc(cpu) == 8);  /* Branch taken */

    /* Test branch not taken */
    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 1, 5);
    ops->set_reg(cpu, 2, 10);  /* Not equal */

    ops->step(cpu);
    assert(ops->get_pc(cpu) == 4);  /* Branch not taken */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_branch_bne(void) {
    printf("Test: BNE (branch if not equal) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* BNE x1, x2, 12 */
    uint32_t inst = 0x00209663;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 1, 5);
    ops->set_reg(cpu, 2, 10);  /* Not equal */

    ops->step(cpu);
    assert(ops->get_pc(cpu) == 12);  /* Branch taken */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_branch_blt(void) {
    printf("Test: BLT (branch if less than signed) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* BLT x1, x2, 8 */
    uint32_t inst = 0x0020C463;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 1, (uint32_t)-5);  /* -5 signed */
    ops->set_reg(cpu, 2, 10);

    ops->step(cpu);
    assert(ops->get_pc(cpu) == 8);  /* Branch taken: -5 < 10 */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_branch_bge(void) {
    printf("Test: BGE (branch if greater or equal signed) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* BGE x1, x2, 8 */
    uint32_t inst = 0x0020D463;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 1, 10);
    ops->set_reg(cpu, 2, 5);

    ops->step(cpu);
    assert(ops->get_pc(cpu) == 8);  /* Branch taken: 10 >= 5 */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_branch_bltu(void) {
    printf("Test: BLTU (branch if less than unsigned) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* BLTU x1, x2, 8 */
    uint32_t inst = 0x0020E463;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 1, 5);
    ops->set_reg(cpu, 2, (uint32_t)-1);  /* Large unsigned */

    ops->step(cpu);
    assert(ops->get_pc(cpu) == 8);  /* Branch taken: 5 < 0xFFFFFFFF */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_branch_bgeu(void) {
    printf("Test: BGEU (branch if greater or equal unsigned) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* BGEU x1, x2, 8 */
    uint32_t inst = 0x0020F463;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 1, (uint32_t)-1);  /* 0xFFFFFFFF unsigned */
    ops->set_reg(cpu, 2, 100);

    ops->step(cpu);
    assert(ops->get_pc(cpu) == 8);  /* Branch taken: 0xFFFFFFFF >= 100 */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_branch_backward(void) {
    printf("Test: Backward branch (negative offset)\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* BEQ x1, x2, -4 (offset 0xFFC) */
    uint32_t inst = 0xFE208EE3;
    ram[0x10] = inst & 0xFF;
    ram[0x11] = (inst >> 8) & 0xFF;
    ram[0x12] = (inst >> 16) & 0xFF;
    ram[0x13] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0x10);
    ops->set_reg(cpu, 1, 5);
    ops->set_reg(cpu, 2, 5);  /* Equal */

    ops->step(cpu);
    assert(ops->get_pc(cpu) == 0x0C);  /* 0x10 + (-4) = 0x0C */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_jal(void) {
    printf("Test: JAL (jump and link) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* JAL x1, 20: jump to PC+20, save return address in x1 */
    uint32_t inst = 0x014000EF;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    assert(ops->get_pc(cpu) == 20);     /* Jump target */
    assert(ops->get_reg(cpu, 1) == 4);  /* Return address */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_jalr(void) {
    printf("Test: JALR (jump and link register) instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* JALR x1, 8(x2): jump to x2+8, save return address in x1 */
    uint32_t inst = 0x008100E7;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 2, 0x100);

    ops->step(cpu);

    assert(ops->get_pc(cpu) == 0x108);  /* x2 + 8 */
    assert(ops->get_reg(cpu, 1) == 4);  /* Return address */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_function_call(void) {
    printf("Test: Function call pattern (JAL + JALR)\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* JAL x1, 100: call function */
    uint32_t inst_jal = 0x064000EF;
    ram[0] = inst_jal & 0xFF;
    ram[1] = (inst_jal >> 8) & 0xFF;
    ram[2] = (inst_jal >> 16) & 0xFF;
    ram[3] = (inst_jal >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    uint32_t saved_ra = ops->get_reg(cpu, 1);
    assert(saved_ra == 4);
    assert(ops->get_pc(cpu) == 100);

    /* JALR x0, 0(x1): return from function */
    uint32_t inst_ret = 0x00008067;
    ram[100] = inst_ret & 0xFF;
    ram[101] = (inst_ret >> 8) & 0xFF;
    ram[102] = (inst_ret >> 16) & 0xFF;
    ram[103] = (inst_ret >> 24) & 0xFF;

    ops->step(cpu);

    assert(ops->get_pc(cpu) == 4);  /* Returned to caller */

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_csr_rw(void) {
    printf("Test: CSR read/write instructions (CSRRW)\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* CSRRW x1, mscratch, x2: write x2 to mscratch, read old value to x1 */
    /* mscratch = 0x340 */
    uint32_t inst = 0x340110F3;
    ram[0] = inst & 0xFF;
    ram[1] = (inst >> 8) & 0xFF;
    ram[2] = (inst >> 16) & 0xFF;
    ram[3] = (inst >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 2, 0x12345678);

    ops->step(cpu);

    /* x1 should have old CSR value (0) */
    assert(ops->get_reg(cpu, 1) == 0);

    /* Write again to verify CSR was updated */
    ram[4] = inst & 0xFF;
    ram[5] = (inst >> 8) & 0xFF;
    ram[6] = (inst >> 16) & 0xFF;
    ram[7] = (inst >> 24) & 0xFF;

    ops->set_reg(cpu, 2, 0xABCDEF00);
    ops->step(cpu);

    /* x1 should now have previous value */
    assert(ops->get_reg(cpu, 1) == 0x12345678);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_csr_rs(void) {
    printf("Test: CSR read and set bits (CSRRS)\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* First set CSR to known value using CSRRW */
    uint32_t inst_w = 0x340110F3;
    ram[0] = inst_w & 0xFF;
    ram[1] = (inst_w >> 8) & 0xFF;
    ram[2] = (inst_w >> 16) & 0xFF;
    ram[3] = (inst_w >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 2, 0x0F0F0F0F);
    ops->step(cpu);

    /* CSRRS x3, mscratch, x4: set bits, read old value */
    uint32_t inst_rs = 0x340221F3;
    ram[4] = inst_rs & 0xFF;
    ram[5] = (inst_rs >> 8) & 0xFF;
    ram[6] = (inst_rs >> 16) & 0xFF;
    ram[7] = (inst_rs >> 24) & 0xFF;

    ops->set_reg(cpu, 4, 0xF0F0F0F0);
    ops->step(cpu);

    /* x3 should have old value */
    assert(ops->get_reg(cpu, 3) == 0x0F0F0F0F);

    /* Read CSR again to verify bits were set */
    /* CSRRS x3, mscratch, x0: read only (rs1=0) */
    uint32_t inst_r = 0x340021F3;
    ram[8] = inst_r & 0xFF;
    ram[9] = (inst_r >> 8) & 0xFF;
    ram[10] = (inst_r >> 16) & 0xFF;
    ram[11] = (inst_r >> 24) & 0xFF;

    ops->step(cpu);

    /* x3 should have new value with bits set */
    assert(ops->get_reg(cpu, 3) == 0xFFFFFFFF);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_csr_rc(void) {
    printf("Test: CSR read and clear bits (CSRRC)\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* Set CSR to 0xFFFFFFFF */
    uint32_t inst_w = 0x340110F3;
    ram[0] = inst_w & 0xFF;
    ram[1] = (inst_w >> 8) & 0xFF;
    ram[2] = (inst_w >> 16) & 0xFF;
    ram[3] = (inst_w >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->set_reg(cpu, 2, 0xFFFFFFFF);
    ops->step(cpu);

    /* CSRRC x3, mscratch, x4: clear bits */
    uint32_t inst_rc = 0x340231F3;
    ram[4] = inst_rc & 0xFF;
    ram[5] = (inst_rc >> 8) & 0xFF;
    ram[6] = (inst_rc >> 16) & 0xFF;
    ram[7] = (inst_rc >> 24) & 0xFF;

    ops->set_reg(cpu, 4, 0x0F0F0F0F);
    ops->step(cpu);

    /* x3 should have old value */
    assert(ops->get_reg(cpu, 3) == 0xFFFFFFFF);

    /* Read CSR again to verify bits were cleared */
    /* CSRRC x3, mscratch, x0: read only */
    uint32_t inst_r = 0x340031F3;
    ram[8] = inst_r & 0xFF;
    ram[9] = (inst_r >> 8) & 0xFF;
    ram[10] = (inst_r >> 16) & 0xFF;
    ram[11] = (inst_r >> 24) & 0xFF;

    ops->step(cpu);

    /* x3 should have new value with bits cleared */
    assert(ops->get_reg(cpu, 3) == 0xF0F0F0F0);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_csr_immediate(void) {
    printf("Test: CSR immediate instructions (CSRRWI, CSRRSI, CSRRCI)\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* CSRRWI x1, mscratch, 15: write immediate 15 */
    uint32_t inst_wi = 0x3407D0F3;
    ram[0] = inst_wi & 0xFF;
    ram[1] = (inst_wi >> 8) & 0xFF;
    ram[2] = (inst_wi >> 16) & 0xFF;
    ram[3] = (inst_wi >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    assert(ops->get_reg(cpu, 1) == 0);

    /* CSRRSI x2, mscratch, 16: set bit 4 */
    uint32_t inst_si = 0x34086173;
    ram[4] = inst_si & 0xFF;
    ram[5] = (inst_si >> 8) & 0xFF;
    ram[6] = (inst_si >> 16) & 0xFF;
    ram[7] = (inst_si >> 24) & 0xFF;

    ops->step(cpu);

    assert(ops->get_reg(cpu, 2) == 15);

    /* CSRRCI x3, mscratch, 1: clear bit 0 */
    uint32_t inst_ci = 0x3400F1F3;
    ram[8] = inst_ci & 0xFF;
    ram[9] = (inst_ci >> 8) & 0xFF;
    ram[10] = (inst_ci >> 16) & 0xFF;
    ram[11] = (inst_ci >> 24) & 0xFF;

    ops->step(cpu);

    assert(ops->get_reg(cpu, 3) == 31);  /* 15 | 16 = 31 */

    /* Final CSR value should be 30 (31 with bit 0 cleared) */
    uint32_t inst_r = 0x34002173;
    ram[12] = inst_r & 0xFF;
    ram[13] = (inst_r >> 8) & 0xFF;
    ram[14] = (inst_r >> 16) & 0xFF;
    ram[15] = (inst_r >> 24) & 0xFF;

    ops->step(cpu);
    assert(ops->get_reg(cpu, 2) == 30);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_ecall_ebreak(void) {
    printf("Test: ECALL and EBREAK instructions\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* ECALL: 0x00000073 */
    uint32_t inst_ecall = 0x00000073;
    ram[0] = inst_ecall & 0xFF;
    ram[1] = (inst_ecall >> 8) & 0xFF;
    ram[2] = (inst_ecall >> 16) & 0xFF;
    ram[3] = (inst_ecall >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    /* For now, ECALL is treated as NOP - PC should advance */
    assert(ops->get_pc(cpu) == 4);

    /* EBREAK: 0x00100073 */
    uint32_t inst_ebreak = 0x00100073;
    ram[4] = inst_ebreak & 0xFF;
    ram[5] = (inst_ebreak >> 8) & 0xFF;
    ram[6] = (inst_ebreak >> 16) & 0xFF;
    ram[7] = (inst_ebreak >> 24) & 0xFF;

    ops->step(cpu);

    /* EBREAK is also treated as NOP for now */
    assert(ops->get_pc(cpu) == 8);

    emu_memory_bus_destroy(bus);
    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_fence(void) {
    printf("Test: FENCE instruction\n");

    riscv_register();

    emu_cpu_t *cpu = emu_cpu_create("riscv32");
    const emu_cpu_ops_t *ops = emu_cpu_find("riscv32");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    uint8_t ram[1024];
    memset(ram, 0x13, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    cpu->bus = bus;

    /* FENCE: 0x0000000F (simplified encoding) */
    uint32_t inst_fence = 0x0000000F;
    ram[0] = inst_fence & 0xFF;
    ram[1] = (inst_fence >> 8) & 0xFF;
    ram[2] = (inst_fence >> 16) & 0xFF;
    ram[3] = (inst_fence >> 24) & 0xFF;

    ops->set_pc(cpu, 0);
    ops->step(cpu);

    /* FENCE is NOP in single-threaded emulator - PC should advance */
    assert(ops->get_pc(cpu) == 4);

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
    test_decode_r_type();
    test_decode_fields();
    test_alu_add();
    test_alu_sub();
    test_alu_logical();
    test_alu_shifts();
    test_alu_comparison();
    test_decode_i_type();
    test_decode_i_immediate();
    test_alu_addi();
    test_alu_i_logical();
    test_alu_i_shifts();
    test_alu_i_comparison();
    test_load_word();
    test_load_byte();
    test_load_byte_unsigned();
    test_load_halfword();
    test_load_with_offset();
    test_store_word();
    test_store_byte();
    test_store_halfword();
    test_store_with_offset();
    test_load_store_roundtrip();
    test_lui();
    test_auipc();
    test_lui_auipc_combo();
    test_decode_b_immediate();
    test_decode_branch_instruction();
    test_branch_beq();
    test_branch_bne();
    test_branch_blt();
    test_branch_bge();
    test_branch_bltu();
    test_branch_bgeu();
    test_branch_backward();
    test_jal();
    test_jalr();
    test_function_call();
    test_csr_rw();
    test_csr_rs();
    test_csr_rc();
    test_csr_immediate();
    test_ecall_ebreak();
    test_fence();

    printf("\nAll tests passed!\n");
    return 0;
}
