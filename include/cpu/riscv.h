#ifndef CPU_RISCV_H
#define CPU_RISCV_H

#include <stdint.h>
#include <stdbool.h>

/* RISC-V RV32I CPU state */
typedef struct {
    uint32_t regs[32];  /* x0-x31: general purpose registers */
    uint32_t pc;        /* Program counter */
} riscv_cpu_t;

#endif
