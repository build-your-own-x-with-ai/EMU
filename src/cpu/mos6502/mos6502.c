#include "cpu/mos6502.h"
#include "emu/cpu.h"
#include "emu/memory.h"
#include <stdlib.h>
#include <string.h>

/* Helper macros for status flags */
#define SET_FLAG(cpu, flag) ((cpu)->p |= (flag))
#define CLR_FLAG(cpu, flag) ((cpu)->p &= ~(flag))
#define GET_FLAG(cpu, flag) ((cpu)->p & (flag))
#define SET_FLAG_COND(cpu, flag, cond) do { \
    if (cond) SET_FLAG(cpu, flag); \
    else CLR_FLAG(cpu, flag); \
} while(0)

/* Update Zero and Negative flags based on value */
static inline void update_zn_flags(mos6502_cpu_t *cpu, uint8_t value) {
    SET_FLAG_COND(cpu, FLAG_Z, value == 0);
    SET_FLAG_COND(cpu, FLAG_N, value & 0x80);
}

/* Fetch byte from PC and increment */
static uint8_t fetch_byte(emu_cpu_t *cpu) {
    mos6502_cpu_t *mos = (mos6502_cpu_t *)cpu->arch_data;
    uint8_t byte = emu_mem_read8(cpu->bus, mos->pc);
    mos->pc++;
    mos->cycles++;
    return byte;
}

/* Fetch 16-bit word (little-endian) */
static uint16_t fetch_word(emu_cpu_t *cpu) {
    uint8_t lo = fetch_byte(cpu);
    uint8_t hi = fetch_byte(cpu);
    return (hi << 8) | lo;
}

/* Read 16-bit word from memory (little-endian) */
static uint16_t read_word(emu_cpu_t *cpu, uint16_t addr) {
    mos6502_cpu_t *mos = (mos6502_cpu_t *)cpu->arch_data;
    uint8_t lo = emu_mem_read8(cpu->bus, addr);
    uint8_t hi = emu_mem_read8(cpu->bus, addr + 1);
    mos->cycles += 2;
    return (hi << 8) | lo;
}

/* Push byte to stack */
static void push_stack(emu_cpu_t *cpu, uint8_t value) {
    mos6502_cpu_t *mos = (mos6502_cpu_t *)cpu->arch_data;
    emu_mem_write8(cpu->bus, STACK_BASE + mos->sp, value);
    mos->sp--;
    mos->cycles++;
}

/* Pop byte from stack */
static uint8_t pop_stack(emu_cpu_t *cpu) {
    mos6502_cpu_t *mos = (mos6502_cpu_t *)cpu->arch_data;
    mos->sp++;
    mos->cycles++;
    return emu_mem_read8(cpu->bus, STACK_BASE + mos->sp);
}

/* Get effective address for addressing mode */
static uint16_t get_address(emu_cpu_t *cpu, addressing_mode_t mode, bool *page_crossed) {
    mos6502_cpu_t *mos = (mos6502_cpu_t *)cpu->arch_data;
    uint16_t addr = 0;
    uint8_t zpg, lo, hi;

    if (page_crossed) *page_crossed = false;

    switch (mode) {
        case ADDR_ZERO_PAGE:
            addr = fetch_byte(cpu);
            break;

        case ADDR_ZERO_PAGE_X:
            zpg = fetch_byte(cpu);
            addr = (zpg + mos->x) & 0xFF;
            mos->cycles++;
            break;

        case ADDR_ZERO_PAGE_Y:
            zpg = fetch_byte(cpu);
            addr = (zpg + mos->y) & 0xFF;
            mos->cycles++;
            break;

        case ADDR_ABSOLUTE:
            addr = fetch_word(cpu);
            break;

        case ADDR_ABSOLUTE_X:
            addr = fetch_word(cpu);
            if (page_crossed && ((addr & 0xFF00) != ((addr + mos->x) & 0xFF00))) {
                *page_crossed = true;
            }
            addr += mos->x;
            break;

        case ADDR_ABSOLUTE_Y:
            addr = fetch_word(cpu);
            if (page_crossed && ((addr & 0xFF00) != ((addr + mos->y) & 0xFF00))) {
                *page_crossed = true;
            }
            addr += mos->y;
            break;

        case ADDR_INDIRECT:
            /* JMP ($nnnn) - with bug: doesn't cross page boundaries */
            lo = fetch_byte(cpu);
            hi = fetch_byte(cpu);
            addr = (hi << 8) | lo;
            /* 6502 bug: if lo is 0xFF, wraps within same page */
            if (lo == 0xFF) {
                addr = (emu_mem_read8(cpu->bus, (hi << 8) | 0xFF)) |
                       (emu_mem_read8(cpu->bus, (hi << 8) | 0x00) << 8);
            } else {
                addr = read_word(cpu, addr);
            }
            break;

        case ADDR_INDEXED_INDIRECT:  /* ($nn,X) */
            zpg = fetch_byte(cpu);
            zpg = (zpg + mos->x) & 0xFF;
            addr = emu_mem_read8(cpu->bus, zpg) |
                   (emu_mem_read8(cpu->bus, (zpg + 1) & 0xFF) << 8);
            mos->cycles += 2;
            break;

        case ADDR_INDIRECT_INDEXED:  /* ($nn),Y */
            zpg = fetch_byte(cpu);
            addr = emu_mem_read8(cpu->bus, zpg) |
                   (emu_mem_read8(cpu->bus, (zpg + 1) & 0xFF) << 8);
            if (page_crossed && ((addr & 0xFF00) != ((addr + mos->y) & 0xFF00))) {
                *page_crossed = true;
            }
            addr += mos->y;
            mos->cycles += 2;
            break;

        default:
            break;
    }

    return addr;
}

/* Execute one instruction */
static uint32_t mos6502_step(emu_cpu_t *cpu) {
    mos6502_cpu_t *mos = (mos6502_cpu_t *)cpu->arch_data;

    uint64_t cycles_before = mos->cycles;
    uint8_t opcode = fetch_byte(cpu);
    uint16_t addr;
    bool page_crossed;

    switch (opcode) {
        /* LDA - Load Accumulator */
        case 0xA9: mos->a = fetch_byte(cpu); update_zn_flags(mos, mos->a); break;  /* Immediate */
        case 0xA5: mos->a = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE, NULL)); update_zn_flags(mos, mos->a); mos->cycles++; break;
        case 0xB5: mos->a = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE_X, NULL)); update_zn_flags(mos, mos->a); mos->cycles++; break;
        case 0xAD: mos->a = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ABSOLUTE, NULL)); update_zn_flags(mos, mos->a); mos->cycles++; break;
        case 0xBD: addr = get_address(cpu, ADDR_ABSOLUTE_X, &page_crossed); mos->a = emu_mem_read8(cpu->bus, addr); update_zn_flags(mos, mos->a); mos->cycles += page_crossed ? 2 : 1; break;
        case 0xB9: addr = get_address(cpu, ADDR_ABSOLUTE_Y, &page_crossed); mos->a = emu_mem_read8(cpu->bus, addr); update_zn_flags(mos, mos->a); mos->cycles += page_crossed ? 2 : 1; break;
        case 0xA1: mos->a = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_INDEXED_INDIRECT, NULL)); update_zn_flags(mos, mos->a); mos->cycles++; break;
        case 0xB1: addr = get_address(cpu, ADDR_INDIRECT_INDEXED, &page_crossed); mos->a = emu_mem_read8(cpu->bus, addr); update_zn_flags(mos, mos->a); mos->cycles += page_crossed ? 2 : 1; break;

        /* LDX - Load X Register */
        case 0xA2: mos->x = fetch_byte(cpu); update_zn_flags(mos, mos->x); break;
        case 0xA6: mos->x = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE, NULL)); update_zn_flags(mos, mos->x); mos->cycles++; break;
        case 0xB6: mos->x = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE_Y, NULL)); update_zn_flags(mos, mos->x); mos->cycles++; break;
        case 0xAE: mos->x = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ABSOLUTE, NULL)); update_zn_flags(mos, mos->x); mos->cycles++; break;
        case 0xBE: addr = get_address(cpu, ADDR_ABSOLUTE_Y, &page_crossed); mos->x = emu_mem_read8(cpu->bus, addr); update_zn_flags(mos, mos->x); mos->cycles += page_crossed ? 2 : 1; break;

        /* LDY - Load Y Register */
        case 0xA0: mos->y = fetch_byte(cpu); update_zn_flags(mos, mos->y); break;
        case 0xA4: mos->y = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE, NULL)); update_zn_flags(mos, mos->y); mos->cycles++; break;
        case 0xB4: mos->y = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE_X, NULL)); update_zn_flags(mos, mos->y); mos->cycles++; break;
        case 0xAC: mos->y = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ABSOLUTE, NULL)); update_zn_flags(mos, mos->y); mos->cycles++; break;
        case 0xBC: addr = get_address(cpu, ADDR_ABSOLUTE_X, &page_crossed); mos->y = emu_mem_read8(cpu->bus, addr); update_zn_flags(mos, mos->y); mos->cycles += page_crossed ? 2 : 1; break;

        /* STA - Store Accumulator */
        case 0x85: emu_mem_write8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE, NULL), mos->a); mos->cycles++; break;
        case 0x95: emu_mem_write8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE_X, NULL), mos->a); mos->cycles++; break;
        case 0x8D: emu_mem_write8(cpu->bus, get_address(cpu, ADDR_ABSOLUTE, NULL), mos->a); mos->cycles++; break;
        case 0x9D: emu_mem_write8(cpu->bus, get_address(cpu, ADDR_ABSOLUTE_X, NULL), mos->a); mos->cycles++; break;
        case 0x99: emu_mem_write8(cpu->bus, get_address(cpu, ADDR_ABSOLUTE_Y, NULL), mos->a); mos->cycles++; break;
        case 0x81: emu_mem_write8(cpu->bus, get_address(cpu, ADDR_INDEXED_INDIRECT, NULL), mos->a); mos->cycles++; break;
        case 0x91: emu_mem_write8(cpu->bus, get_address(cpu, ADDR_INDIRECT_INDEXED, NULL), mos->a); mos->cycles++; break;

        /* STX - Store X Register */
        case 0x86: emu_mem_write8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE, NULL), mos->x); mos->cycles++; break;
        case 0x96: emu_mem_write8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE_Y, NULL), mos->x); mos->cycles++; break;
        case 0x8E: emu_mem_write8(cpu->bus, get_address(cpu, ADDR_ABSOLUTE, NULL), mos->x); mos->cycles++; break;

        /* STY - Store Y Register */
        case 0x84: emu_mem_write8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE, NULL), mos->y); mos->cycles++; break;
        case 0x94: emu_mem_write8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE_X, NULL), mos->y); mos->cycles++; break;
        case 0x8C: emu_mem_write8(cpu->bus, get_address(cpu, ADDR_ABSOLUTE, NULL), mos->y); mos->cycles++; break;

        /* Transfer instructions */
        case 0xAA: mos->x = mos->a; update_zn_flags(mos, mos->x); mos->cycles++; break;  /* TAX */
        case 0x8A: mos->a = mos->x; update_zn_flags(mos, mos->a); mos->cycles++; break;  /* TXA */
        case 0xA8: mos->y = mos->a; update_zn_flags(mos, mos->y); mos->cycles++; break;  /* TAY */
        case 0x98: mos->a = mos->y; update_zn_flags(mos, mos->a); mos->cycles++; break;  /* TYA */
        case 0xBA: mos->x = mos->sp; update_zn_flags(mos, mos->x); mos->cycles++; break;  /* TSX */
        case 0x9A: mos->sp = mos->x; mos->cycles++; break;  /* TXS */

        /* Stack operations */
        case 0x48: push_stack(cpu, mos->a); break;  /* PHA */
        case 0x68: mos->a = pop_stack(cpu); update_zn_flags(mos, mos->a); mos->cycles++; break;  /* PLA */
        case 0x08: push_stack(cpu, mos->p | FLAG_B | FLAG_U); break;  /* PHP */
        case 0x28: mos->p = pop_stack(cpu) | FLAG_U; mos->p &= ~FLAG_B; mos->cycles++; break;  /* PLP */

        /* NOP */
        case 0xEA: mos->cycles++; break;

        /* ADC - Add with Carry */
        case 0x69: { /* ADC #imm */
            uint8_t value = fetch_byte(cpu);
            uint16_t result = mos->a + value + (GET_FLAG(mos, FLAG_C) ? 1 : 0);
            SET_FLAG_COND(mos, FLAG_C, result > 0xFF);
            SET_FLAG_COND(mos, FLAG_V, (~(mos->a ^ value) & (mos->a ^ result) & 0x80));
            mos->a = result & 0xFF;
            update_zn_flags(mos, mos->a);
            break;
        }
        case 0x65: { /* ADC zpg */
            addr = get_address(cpu, ADDR_ZERO_PAGE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            uint16_t result = mos->a + value + (GET_FLAG(mos, FLAG_C) ? 1 : 0);
            SET_FLAG_COND(mos, FLAG_C, result > 0xFF);
            SET_FLAG_COND(mos, FLAG_V, (~(mos->a ^ value) & (mos->a ^ result) & 0x80));
            mos->a = result & 0xFF;
            update_zn_flags(mos, mos->a);
            mos->cycles++;
            break;
        }
        case 0x6D: { /* ADC abs */
            addr = get_address(cpu, ADDR_ABSOLUTE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            uint16_t result = mos->a + value + (GET_FLAG(mos, FLAG_C) ? 1 : 0);
            SET_FLAG_COND(mos, FLAG_C, result > 0xFF);
            SET_FLAG_COND(mos, FLAG_V, (~(mos->a ^ value) & (mos->a ^ result) & 0x80));
            mos->a = result & 0xFF;
            update_zn_flags(mos, mos->a);
            mos->cycles++;
            break;
        }

        /* SBC - Subtract with Carry */
        case 0xE9: { /* SBC #imm */
            uint8_t value = fetch_byte(cpu);
            uint16_t result = mos->a - value - (GET_FLAG(mos, FLAG_C) ? 0 : 1);
            SET_FLAG_COND(mos, FLAG_C, result < 0x100);
            SET_FLAG_COND(mos, FLAG_V, ((mos->a ^ value) & (mos->a ^ result) & 0x80));
            mos->a = result & 0xFF;
            update_zn_flags(mos, mos->a);
            break;
        }

        /* AND - Logical AND */
        case 0x29: mos->a &= fetch_byte(cpu); update_zn_flags(mos, mos->a); break;  /* AND #imm */
        case 0x25: mos->a &= emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE, NULL)); update_zn_flags(mos, mos->a); mos->cycles++; break;
        case 0x2D: mos->a &= emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ABSOLUTE, NULL)); update_zn_flags(mos, mos->a); mos->cycles++; break;

        /* ORA - Logical OR */
        case 0x09: mos->a |= fetch_byte(cpu); update_zn_flags(mos, mos->a); break;  /* ORA #imm */
        case 0x05: mos->a |= emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE, NULL)); update_zn_flags(mos, mos->a); mos->cycles++; break;
        case 0x0D: mos->a |= emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ABSOLUTE, NULL)); update_zn_flags(mos, mos->a); mos->cycles++; break;

        /* EOR - Exclusive OR */
        case 0x49: mos->a ^= fetch_byte(cpu); update_zn_flags(mos, mos->a); break;  /* EOR #imm */
        case 0x45: mos->a ^= emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE, NULL)); update_zn_flags(mos, mos->a); mos->cycles++; break;
        case 0x4D: mos->a ^= emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ABSOLUTE, NULL)); update_zn_flags(mos, mos->a); mos->cycles++; break;

        /* CMP - Compare Accumulator */
        case 0xC9: { /* CMP #imm */
            uint8_t value = fetch_byte(cpu);
            uint16_t result = mos->a - value;
            SET_FLAG_COND(mos, FLAG_C, mos->a >= value);
            update_zn_flags(mos, result & 0xFF);
            break;
        }
        case 0xC5: { /* CMP zpg */
            uint8_t value = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE, NULL));
            uint16_t result = mos->a - value;
            SET_FLAG_COND(mos, FLAG_C, mos->a >= value);
            update_zn_flags(mos, result & 0xFF);
            mos->cycles++;
            break;
        }
        case 0xCD: { /* CMP abs */
            uint8_t value = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ABSOLUTE, NULL));
            uint16_t result = mos->a - value;
            SET_FLAG_COND(mos, FLAG_C, mos->a >= value);
            update_zn_flags(mos, result & 0xFF);
            mos->cycles++;
            break;
        }

        /* CPX - Compare X Register */
        case 0xE0: { /* CPX #imm */
            uint8_t value = fetch_byte(cpu);
            uint16_t result = mos->x - value;
            SET_FLAG_COND(mos, FLAG_C, mos->x >= value);
            update_zn_flags(mos, result & 0xFF);
            break;
        }
        case 0xE4: { /* CPX zpg */
            uint8_t value = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE, NULL));
            uint16_t result = mos->x - value;
            SET_FLAG_COND(mos, FLAG_C, mos->x >= value);
            update_zn_flags(mos, result & 0xFF);
            mos->cycles++;
            break;
        }

        /* CPY - Compare Y Register */
        case 0xC0: { /* CPY #imm */
            uint8_t value = fetch_byte(cpu);
            uint16_t result = mos->y - value;
            SET_FLAG_COND(mos, FLAG_C, mos->y >= value);
            update_zn_flags(mos, result & 0xFF);
            break;
        }
        case 0xC4: { /* CPY zpg */
            uint8_t value = emu_mem_read8(cpu->bus, get_address(cpu, ADDR_ZERO_PAGE, NULL));
            uint16_t result = mos->y - value;
            SET_FLAG_COND(mos, FLAG_C, mos->y >= value);
            update_zn_flags(mos, result & 0xFF);
            mos->cycles++;
            break;
        }

        /* INC - Increment Memory */
        case 0xE6: { /* INC zpg */
            addr = get_address(cpu, ADDR_ZERO_PAGE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            value++;
            emu_mem_write8(cpu->bus, addr, value);
            update_zn_flags(mos, value);
            mos->cycles += 2;
            break;
        }
        case 0xEE: { /* INC abs */
            addr = get_address(cpu, ADDR_ABSOLUTE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            value++;
            emu_mem_write8(cpu->bus, addr, value);
            update_zn_flags(mos, value);
            mos->cycles += 2;
            break;
        }

        /* DEC - Decrement Memory */
        case 0xC6: { /* DEC zpg */
            addr = get_address(cpu, ADDR_ZERO_PAGE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            value--;
            emu_mem_write8(cpu->bus, addr, value);
            update_zn_flags(mos, value);
            mos->cycles += 2;
            break;
        }
        case 0xCE: { /* DEC abs */
            addr = get_address(cpu, ADDR_ABSOLUTE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            value--;
            emu_mem_write8(cpu->bus, addr, value);
            update_zn_flags(mos, value);
            mos->cycles += 2;
            break;
        }

        /* INX, INY, DEX, DEY */
        case 0xE8: mos->x++; update_zn_flags(mos, mos->x); mos->cycles++; break;  /* INX */
        case 0xC8: mos->y++; update_zn_flags(mos, mos->y); mos->cycles++; break;  /* INY */
        case 0xCA: mos->x--; update_zn_flags(mos, mos->x); mos->cycles++; break;  /* DEX */
        case 0x88: mos->y--; update_zn_flags(mos, mos->y); mos->cycles++; break;  /* DEY */

        /* Branch Instructions */
        case 0x90: { /* BCC - Branch if Carry Clear */
            int8_t offset = (int8_t)fetch_byte(cpu);
            if (!GET_FLAG(mos, FLAG_C)) {
                mos->pc += offset;
                mos->cycles++;
            }
            break;
        }
        case 0xB0: { /* BCS - Branch if Carry Set */
            int8_t offset = (int8_t)fetch_byte(cpu);
            if (GET_FLAG(mos, FLAG_C)) {
                mos->pc += offset;
                mos->cycles++;
            }
            break;
        }
        case 0xF0: { /* BEQ - Branch if Equal (Z set) */
            int8_t offset = (int8_t)fetch_byte(cpu);
            if (GET_FLAG(mos, FLAG_Z)) {
                mos->pc += offset;
                mos->cycles++;
            }
            break;
        }
        case 0xD0: { /* BNE - Branch if Not Equal (Z clear) */
            int8_t offset = (int8_t)fetch_byte(cpu);
            if (!GET_FLAG(mos, FLAG_Z)) {
                mos->pc += offset;
                mos->cycles++;
            }
            break;
        }
        case 0x30: { /* BMI - Branch if Minus (N set) */
            int8_t offset = (int8_t)fetch_byte(cpu);
            if (GET_FLAG(mos, FLAG_N)) {
                mos->pc += offset;
                mos->cycles++;
            }
            break;
        }
        case 0x10: { /* BPL - Branch if Plus (N clear) */
            int8_t offset = (int8_t)fetch_byte(cpu);
            if (!GET_FLAG(mos, FLAG_N)) {
                mos->pc += offset;
                mos->cycles++;
            }
            break;
        }
        case 0x50: { /* BVC - Branch if Overflow Clear */
            int8_t offset = (int8_t)fetch_byte(cpu);
            if (!GET_FLAG(mos, FLAG_V)) {
                mos->pc += offset;
                mos->cycles++;
            }
            break;
        }
        case 0x70: { /* BVS - Branch if Overflow Set */
            int8_t offset = (int8_t)fetch_byte(cpu);
            if (GET_FLAG(mos, FLAG_V)) {
                mos->pc += offset;
                mos->cycles++;
            }
            break;
        }

        /* Jump and Subroutine */
        case 0x4C: { /* JMP abs */
            mos->pc = fetch_word(cpu);
            break;
        }
        case 0x6C: { /* JMP ind */
            mos->pc = get_address(cpu, ADDR_INDIRECT, NULL);
            break;
        }
        case 0x20: { /* JSR - Jump to Subroutine */
            uint16_t target = fetch_word(cpu);
            uint16_t return_addr = mos->pc - 1;
            push_stack(cpu, (return_addr >> 8) & 0xFF);
            push_stack(cpu, return_addr & 0xFF);
            mos->pc = target;
            mos->cycles++;
            break;
        }
        case 0x60: { /* RTS - Return from Subroutine */
            uint8_t lo = pop_stack(cpu);
            uint8_t hi = pop_stack(cpu);
            mos->pc = ((hi << 8) | lo) + 1;
            mos->cycles += 3;
            break;
        }

        /* Flag Instructions */
        case 0x18: CLR_FLAG(mos, FLAG_C); mos->cycles++; break;  /* CLC */
        case 0x38: SET_FLAG(mos, FLAG_C); mos->cycles++; break;  /* SEC */
        case 0x58: CLR_FLAG(mos, FLAG_I); mos->cycles++; break;  /* CLI */
        case 0x78: SET_FLAG(mos, FLAG_I); mos->cycles++; break;  /* SEI */
        case 0xB8: CLR_FLAG(mos, FLAG_V); mos->cycles++; break;  /* CLV */
        case 0xD8: CLR_FLAG(mos, FLAG_D); mos->cycles++; break;  /* CLD */
        case 0xF8: SET_FLAG(mos, FLAG_D); mos->cycles++; break;  /* SED */

        /* ASL - Arithmetic Shift Left */
        case 0x0A: { /* ASL A */
            SET_FLAG_COND(mos, FLAG_C, mos->a & 0x80);
            mos->a <<= 1;
            update_zn_flags(mos, mos->a);
            mos->cycles++;
            break;
        }
        case 0x06: { /* ASL zpg */
            addr = get_address(cpu, ADDR_ZERO_PAGE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            SET_FLAG_COND(mos, FLAG_C, value & 0x80);
            value <<= 1;
            emu_mem_write8(cpu->bus, addr, value);
            update_zn_flags(mos, value);
            mos->cycles += 2;
            break;
        }
        case 0x0E: { /* ASL abs */
            addr = get_address(cpu, ADDR_ABSOLUTE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            SET_FLAG_COND(mos, FLAG_C, value & 0x80);
            value <<= 1;
            emu_mem_write8(cpu->bus, addr, value);
            update_zn_flags(mos, value);
            mos->cycles += 2;
            break;
        }

        /* LSR - Logical Shift Right */
        case 0x4A: { /* LSR A */
            SET_FLAG_COND(mos, FLAG_C, mos->a & 0x01);
            mos->a >>= 1;
            update_zn_flags(mos, mos->a);
            mos->cycles++;
            break;
        }
        case 0x46: { /* LSR zpg */
            addr = get_address(cpu, ADDR_ZERO_PAGE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            SET_FLAG_COND(mos, FLAG_C, value & 0x01);
            value >>= 1;
            emu_mem_write8(cpu->bus, addr, value);
            update_zn_flags(mos, value);
            mos->cycles += 2;
            break;
        }
        case 0x4E: { /* LSR abs */
            addr = get_address(cpu, ADDR_ABSOLUTE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            SET_FLAG_COND(mos, FLAG_C, value & 0x01);
            value >>= 1;
            emu_mem_write8(cpu->bus, addr, value);
            update_zn_flags(mos, value);
            mos->cycles += 2;
            break;
        }

        /* ROL - Rotate Left */
        case 0x2A: { /* ROL A */
            uint8_t old_carry = GET_FLAG(mos, FLAG_C) ? 1 : 0;
            SET_FLAG_COND(mos, FLAG_C, mos->a & 0x80);
            mos->a = (mos->a << 1) | old_carry;
            update_zn_flags(mos, mos->a);
            mos->cycles++;
            break;
        }
        case 0x26: { /* ROL zpg */
            addr = get_address(cpu, ADDR_ZERO_PAGE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            uint8_t old_carry = GET_FLAG(mos, FLAG_C) ? 1 : 0;
            SET_FLAG_COND(mos, FLAG_C, value & 0x80);
            value = (value << 1) | old_carry;
            emu_mem_write8(cpu->bus, addr, value);
            update_zn_flags(mos, value);
            mos->cycles += 2;
            break;
        }
        case 0x2E: { /* ROL abs */
            addr = get_address(cpu, ADDR_ABSOLUTE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            uint8_t old_carry = GET_FLAG(mos, FLAG_C) ? 1 : 0;
            SET_FLAG_COND(mos, FLAG_C, value & 0x80);
            value = (value << 1) | old_carry;
            emu_mem_write8(cpu->bus, addr, value);
            update_zn_flags(mos, value);
            mos->cycles += 2;
            break;
        }

        /* ROR - Rotate Right */
        case 0x6A: { /* ROR A */
            uint8_t old_carry = GET_FLAG(mos, FLAG_C) ? 1 : 0;
            SET_FLAG_COND(mos, FLAG_C, mos->a & 0x01);
            mos->a = (mos->a >> 1) | (old_carry << 7);
            update_zn_flags(mos, mos->a);
            mos->cycles++;
            break;
        }
        case 0x66: { /* ROR zpg */
            addr = get_address(cpu, ADDR_ZERO_PAGE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            uint8_t old_carry = GET_FLAG(mos, FLAG_C) ? 1 : 0;
            SET_FLAG_COND(mos, FLAG_C, value & 0x01);
            value = (value >> 1) | (old_carry << 7);
            emu_mem_write8(cpu->bus, addr, value);
            update_zn_flags(mos, value);
            mos->cycles += 2;
            break;
        }
        case 0x6E: { /* ROR abs */
            addr = get_address(cpu, ADDR_ABSOLUTE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            uint8_t old_carry = GET_FLAG(mos, FLAG_C) ? 1 : 0;
            SET_FLAG_COND(mos, FLAG_C, value & 0x01);
            value = (value >> 1) | (old_carry << 7);
            emu_mem_write8(cpu->bus, addr, value);
            update_zn_flags(mos, value);
            mos->cycles += 2;
            break;
        }

        /* BIT - Bit Test */
        case 0x24: { /* BIT zpg */
            addr = get_address(cpu, ADDR_ZERO_PAGE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            uint8_t result = mos->a & value;
            SET_FLAG_COND(mos, FLAG_Z, result == 0);
            SET_FLAG_COND(mos, FLAG_N, value & 0x80);
            SET_FLAG_COND(mos, FLAG_V, value & 0x40);
            mos->cycles++;
            break;
        }
        case 0x2C: { /* BIT abs */
            addr = get_address(cpu, ADDR_ABSOLUTE, NULL);
            uint8_t value = emu_mem_read8(cpu->bus, addr);
            uint8_t result = mos->a & value;
            SET_FLAG_COND(mos, FLAG_Z, result == 0);
            SET_FLAG_COND(mos, FLAG_N, value & 0x80);
            SET_FLAG_COND(mos, FLAG_V, value & 0x40);
            mos->cycles++;
            break;
        }

        /* RTI - Return from Interrupt */
        case 0x40: {
            mos->p = pop_stack(cpu);
            mos->p |= FLAG_U;
            mos->p &= ~FLAG_B;
            uint8_t lo = pop_stack(cpu);
            uint8_t hi = pop_stack(cpu);
            mos->pc = (hi << 8) | lo;
            mos->cycles += 3;
            break;
        }

        /* BRK - Break */
        case 0x00: {
            mos->pc++;
            push_stack(cpu, (mos->pc >> 8) & 0xFF);
            push_stack(cpu, mos->pc & 0xFF);
            push_stack(cpu, mos->p | FLAG_B | FLAG_U);
            SET_FLAG(mos, FLAG_I);
            mos->pc = read_word(cpu, VECTOR_IRQ);
            mos->cycles += 4;
            break;
        }

        default:
            /* Unknown opcode - treat as NOP */
            mos->cycles++;
            break;
    }

    return (uint32_t)(mos->cycles - cycles_before);
}

static uint64_t mos6502_get_pc(emu_cpu_t *cpu) {
    if (!cpu || !cpu->arch_data) return 0;
    mos6502_cpu_t *mos = (mos6502_cpu_t *)cpu->arch_data;
    return mos->pc;
}

static void mos6502_set_pc(emu_cpu_t *cpu, uint64_t pc) {
    if (!cpu || !cpu->arch_data) return;
    mos6502_cpu_t *mos = (mos6502_cpu_t *)cpu->arch_data;
    mos->pc = pc & 0xFFFF;
}

static uint64_t mos6502_get_reg(emu_cpu_t *cpu, int reg) {
    if (!cpu || !cpu->arch_data) return 0;
    mos6502_cpu_t *mos = (mos6502_cpu_t *)cpu->arch_data;

    /* Register mapping: 0=A, 1=X, 2=Y, 3=SP, 4=P */
    switch (reg) {
        case 0: return mos->a;
        case 1: return mos->x;
        case 2: return mos->y;
        case 3: return mos->sp;
        case 4: return mos->p;
        default: return 0;
    }
}

static void mos6502_set_reg(emu_cpu_t *cpu, int reg, uint64_t value) {
    if (!cpu || !cpu->arch_data) return;
    mos6502_cpu_t *mos = (mos6502_cpu_t *)cpu->arch_data;

    switch (reg) {
        case 0: mos->a = value & 0xFF; break;
        case 1: mos->x = value & 0xFF; break;
        case 2: mos->y = value & 0xFF; break;
        case 3: mos->sp = value & 0xFF; break;
        case 4: mos->p = value & 0xFF; break;
    }
}

static void mos6502_reset(emu_cpu_t *cpu) {
    if (!cpu || !cpu->arch_data) return;
    mos6502_cpu_t *mos = (mos6502_cpu_t *)cpu->arch_data;

    /* Reset CPU state */
    mos->a = 0;
    mos->x = 0;
    mos->y = 0;
    mos->sp = 0xFD;  /* Stack pointer starts at 0xFD */
    mos->p = FLAG_U | FLAG_I;  /* Unused always 1, interrupts disabled */
    mos->cycles = 0;

    /* Load PC from reset vector */
    mos->pc = read_word(cpu, VECTOR_RESET);
}

static emu_cpu_t* mos6502_create(void) {
    emu_cpu_t *cpu = malloc(sizeof(emu_cpu_t));
    if (!cpu) return NULL;

    mos6502_cpu_t *mos = malloc(sizeof(mos6502_cpu_t));
    if (!mos) {
        free(cpu);
        return NULL;
    }

    memset(mos, 0, sizeof(mos6502_cpu_t));
    mos->sp = 0xFD;
    mos->p = FLAG_U | FLAG_I;

    cpu->arch_data = mos;
    cpu->bus = NULL;
    cpu->ops = NULL;

    return cpu;
}

static void mos6502_destroy(emu_cpu_t *cpu) {
    if (!cpu) return;
    if (cpu->arch_data) free(cpu->arch_data);
    free(cpu);
}

static const emu_cpu_ops_t mos6502_ops = {
    .name = "mos6502",
    .create = mos6502_create,
    .destroy = mos6502_destroy,
    .step = mos6502_step,
    .reset = mos6502_reset,
    .get_pc = mos6502_get_pc,
    .set_pc = mos6502_set_pc,
    .get_reg = mos6502_get_reg,
    .set_reg = mos6502_set_reg,
};

void mos6502_register(void) {
    emu_cpu_register(&mos6502_ops);
}

