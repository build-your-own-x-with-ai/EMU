#ifndef CPU_RISCV_H
#define CPU_RISCV_H

#include <stdint.h>
#include <stdbool.h>

/* RISC-V RV32I CPU state */
typedef struct {
    uint32_t regs[32];  /* x0-x31: general purpose registers */
    uint32_t pc;        /* Program counter */
    uint32_t csr[4096]; /* Control and Status Registers */
} riscv_cpu_t;

/* Instruction decode helpers */
static inline uint32_t get_opcode(uint32_t inst) {
    return inst & 0x7F;
}

static inline uint32_t get_rd(uint32_t inst) {
    return (inst >> 7) & 0x1F;
}

static inline uint32_t get_funct3(uint32_t inst) {
    return (inst >> 12) & 0x7;
}

static inline uint32_t get_rs1(uint32_t inst) {
    return (inst >> 15) & 0x1F;
}

static inline uint32_t get_rs2(uint32_t inst) {
    return (inst >> 20) & 0x1F;
}

static inline uint32_t get_funct7(uint32_t inst) {
    return (inst >> 25) & 0x7F;
}

/* I-type immediate: sign-extend bits [31:20] */
static inline int32_t get_imm_i(uint32_t inst) {
    int32_t imm = (int32_t)inst >> 20;  /* Arithmetic shift sign-extends */
    return imm;
}

/* S-type immediate: sign-extend bits [31:25|11:7] */
static inline int32_t get_imm_s(uint32_t inst) {
    int32_t imm = ((int32_t)(inst & 0xFE000000) >> 20) | ((inst >> 7) & 0x1F);
    return imm;
}

/* U-type immediate: bits [31:12] shifted left 12 */
static inline uint32_t get_imm_u(uint32_t inst) {
    return inst & 0xFFFFF000;
}

/* B-type immediate: sign-extend bits [31|7|30:25|11:8] << 1 */
static inline int32_t get_imm_b(uint32_t inst) {
    int32_t imm = ((int32_t)(inst & 0x80000000) >> 19) |  /* imm[12] */
                  ((inst & 0x80) << 4) |                    /* imm[11] */
                  ((inst >> 20) & 0x7E0) |                  /* imm[10:5] */
                  ((inst >> 7) & 0x1E);                     /* imm[4:1] */
    return imm;
}

/* J-type immediate: sign-extend bits [31|19:12|20|30:21] << 1 */
static inline int32_t get_imm_j(uint32_t inst) {
    int32_t imm = ((int32_t)(inst & 0x80000000) >> 11) |  /* imm[20] */
                  (inst & 0xFF000) |                        /* imm[19:12] */
                  ((inst >> 9) & 0x800) |                   /* imm[11] */
                  ((inst >> 20) & 0x7FE);                   /* imm[10:1] */
    return imm;
}

/* Opcodes */
#define OPCODE_OP       0x33  /* R-type ALU operations */
#define OPCODE_OP_IMM   0x13  /* I-type ALU operations */
#define OPCODE_LOAD     0x03  /* Load instructions */
#define OPCODE_STORE    0x23  /* Store instructions */
#define OPCODE_BRANCH   0x63  /* Branch instructions */
#define OPCODE_JAL      0x6F  /* JAL */
#define OPCODE_JALR     0x67  /* JALR */
#define OPCODE_LUI      0x37  /* LUI */
#define OPCODE_AUIPC    0x17  /* AUIPC */
#define OPCODE_SYSTEM   0x73  /* ECALL, EBREAK, CSR */
#define OPCODE_FENCE    0x0F  /* FENCE */

/* CSR addresses (commonly used) */
#define CSR_MSTATUS     0x300
#define CSR_MISA        0x301
#define CSR_MIE         0x304
#define CSR_MTVEC       0x305
#define CSR_MSCRATCH    0x340
#define CSR_MEPC        0x341
#define CSR_MCAUSE      0x342
#define CSR_MTVAL       0x343
#define CSR_MIP         0x344

/* Exception causes */
#define CAUSE_ECALL_FROM_M  11
#define CAUSE_BREAKPOINT    3

#endif
