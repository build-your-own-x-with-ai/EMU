#ifndef CPU_MOS6502_H
#define CPU_MOS6502_H

#include <stdint.h>

/* Register MOS 6502 CPU with the emulator */
void mos6502_register(void);

/* 6502 CPU state */
typedef struct {
    /* Accumulator */
    uint8_t a;

    /* Index registers */
    uint8_t x;
    uint8_t y;

    /* Stack pointer (8-bit, stack is at 0x0100-0x01FF) */
    uint8_t sp;

    /* Program counter (16-bit) */
    uint16_t pc;

    /* Status flags (Processor Status Register) */
    uint8_t p;

    /* Cycle counter for timing */
    uint64_t cycles;
} mos6502_cpu_t;

/* Status flag bits */
#define FLAG_C  0x01  /* Carry */
#define FLAG_Z  0x02  /* Zero */
#define FLAG_I  0x04  /* Interrupt Disable */
#define FLAG_D  0x08  /* Decimal Mode (not used in NES) */
#define FLAG_B  0x10  /* Break Command */
#define FLAG_U  0x20  /* Unused (always 1) */
#define FLAG_V  0x40  /* Overflow */
#define FLAG_N  0x80  /* Negative */

/* Interrupt vectors */
#define VECTOR_NMI    0xFFFA  /* Non-maskable interrupt */
#define VECTOR_RESET  0xFFFC  /* Reset */
#define VECTOR_IRQ    0xFFFE  /* Interrupt request */

/* Stack base address */
#define STACK_BASE    0x0100

/* Addressing modes */
typedef enum {
    ADDR_IMPLIED,       /* No operand */
    ADDR_ACCUMULATOR,   /* A */
    ADDR_IMMEDIATE,     /* #$nn */
    ADDR_ZERO_PAGE,     /* $nn */
    ADDR_ZERO_PAGE_X,   /* $nn,X */
    ADDR_ZERO_PAGE_Y,   /* $nn,Y */
    ADDR_RELATIVE,      /* Branch offset */
    ADDR_ABSOLUTE,      /* $nnnn */
    ADDR_ABSOLUTE_X,    /* $nnnn,X */
    ADDR_ABSOLUTE_Y,    /* $nnnn,Y */
    ADDR_INDIRECT,      /* ($nnnn) - JMP only */
    ADDR_INDEXED_INDIRECT,  /* ($nn,X) */
    ADDR_INDIRECT_INDEXED,  /* ($nn),Y */
} addressing_mode_t;

#endif
