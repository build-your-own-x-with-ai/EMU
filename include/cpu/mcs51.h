#ifndef CPU_8051_H
#define CPU_8051_H

#include <stdint.h>

/* Register 8051 CPU with the emulator */
void mcs51_register(void);

/* 8051 CPU state */
typedef struct {
    /* 8-bit accumulator */
    uint8_t acc;

    /* B register (used for multiply/divide) */
    uint8_t b;

    /* Program Status Word */
    uint8_t psw;

    /* Stack Pointer */
    uint8_t sp;

    /* Data Pointer (16-bit) */
    uint16_t dptr;

    /* Program Counter (16-bit) */
    uint16_t pc;

    /* 128 bytes of internal RAM (00h-7Fh) */
    uint8_t iram[128];

    /* 128 bytes of SFR space (80h-FFh) */
    uint8_t sfr[128];

    /* Bit-addressable area is part of iram[0x20-0x2F] */
} mcs51_cpu_t;

/* PSW bit definitions */
#define PSW_CY   0x80  /* Carry flag */
#define PSW_AC   0x40  /* Auxiliary Carry */
#define PSW_F0   0x20  /* User flag 0 */
#define PSW_RS1  0x10  /* Register bank select bit 1 */
#define PSW_RS0  0x08  /* Register bank select bit 0 */
#define PSW_OV   0x04  /* Overflow flag */
#define PSW_P    0x01  /* Parity flag */

/* SFR addresses */
#define SFR_P0    0x80  /* Port 0 */
#define SFR_SP    0x81  /* Stack Pointer */
#define SFR_DPL   0x82  /* Data Pointer Low */
#define SFR_DPH   0x83  /* Data Pointer High */
#define SFR_PCON  0x87  /* Power Control */
#define SFR_TCON  0x88  /* Timer Control */
#define SFR_TMOD  0x89  /* Timer Mode */
#define SFR_TL0   0x8A  /* Timer 0 Low */
#define SFR_TL1   0x8B  /* Timer 1 Low */
#define SFR_TH0   0x8C  /* Timer 0 High */
#define SFR_TH1   0x8D  /* Timer 1 High */
#define SFR_P1    0x90  /* Port 1 */
#define SFR_SCON  0x98  /* Serial Control */
#define SFR_SBUF  0x99  /* Serial Buffer */
#define SFR_P2    0xA0  /* Port 2 */
#define SFR_IE    0xA8  /* Interrupt Enable */
#define SFR_P3    0xB0  /* Port 3 */
#define SFR_IP    0xB8  /* Interrupt Priority */
#define SFR_PSW   0xD0  /* Program Status Word */
#define SFR_ACC   0xE0  /* Accumulator */
#define SFR_B     0xF0  /* B Register */

#endif
