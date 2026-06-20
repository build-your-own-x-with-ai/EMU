#include "cpu/mcs51.h"
#include "emu/cpu.h"
#include "emu/memory.h"
#include <stdlib.h>
#include <string.h>

/* Get current register bank base address */
static inline uint8_t get_register_bank(mcs51_cpu_t *cpu) {
    return (cpu->psw & (PSW_RS1 | PSW_RS0)) << 1;  /* Banks at 0x00, 0x08, 0x10, 0x18 */
}

/* Get register value (R0-R7) from current bank */
static inline uint8_t get_register(mcs51_cpu_t *cpu, uint8_t reg) {
    uint8_t bank = get_register_bank(cpu);
    return cpu->iram[bank + (reg & 0x07)];
}

/* Set register value (R0-R7) in current bank */
static inline void set_register(mcs51_cpu_t *cpu, uint8_t reg, uint8_t value) {
    uint8_t bank = get_register_bank(cpu);
    cpu->iram[bank + (reg & 0x07)] = value;
}

/* Read from internal RAM or SFR */
static uint8_t read_direct(mcs51_cpu_t *cpu, uint8_t addr) {
    if (addr < 0x80) {
        return cpu->iram[addr];
    } else {
        /* SFR access */
        uint8_t sfr_offset = addr - 0x80;
        return cpu->sfr[sfr_offset];
    }
}

/* Write to internal RAM or SFR */
static void write_direct(mcs51_cpu_t *cpu, uint8_t addr, uint8_t value) {
    if (addr < 0x80) {
        cpu->iram[addr] = value;
    } else {
        /* SFR access */
        uint8_t sfr_offset = addr - 0x80;
        cpu->sfr[sfr_offset] = value;

        /* Update mirrors */
        switch (addr) {
            case SFR_ACC:
                cpu->acc = value;
                break;
            case SFR_B:
                cpu->b = value;
                break;
            case SFR_PSW:
                cpu->psw = value;
                break;
            case SFR_SP:
                cpu->sp = value;
                break;
            case SFR_DPL:
                cpu->dptr = (cpu->dptr & 0xFF00) | value;
                break;
            case SFR_DPH:
                cpu->dptr = (cpu->dptr & 0x00FF) | (value << 8);
                break;
        }
    }
}

/* Update parity flag */
static void update_parity(mcs51_cpu_t *cpu) {
    uint8_t acc = cpu->acc;
    uint8_t parity = 0;

    for (int i = 0; i < 8; i++) {
        parity ^= (acc & 1);
        acc >>= 1;
    }

    if (parity) {
        cpu->psw |= PSW_P;
    } else {
        cpu->psw &= ~PSW_P;
    }
}

/* Fetch next byte from program memory */
static uint8_t fetch_byte(emu_cpu_t *cpu) {
    mcs51_cpu_t *mcs51 = (mcs51_cpu_t *)cpu->arch_data;
    uint8_t byte = emu_mem_read8(cpu->bus, mcs51->pc);
    mcs51->pc++;
    return byte;
}

/* Push byte to stack */
static void push_stack(mcs51_cpu_t *cpu, uint8_t value) {
    cpu->sp++;
    write_direct(cpu, cpu->sp, value);
}

/* Pop byte from stack */
static uint8_t pop_stack(mcs51_cpu_t *cpu) {
    uint8_t value = read_direct(cpu, cpu->sp);
    cpu->sp--;
    return value;
}

static uint32_t mcs51_step(emu_cpu_t *cpu) {
    mcs51_cpu_t *mcs51 = (mcs51_cpu_t *)cpu->arch_data;

    /* Fetch opcode */
    uint8_t opcode = fetch_byte(cpu);

    /* Decode and execute instruction */
    switch (opcode) {
        case 0x00:  /* NOP */
            break;

        case 0x02: {  /* LJMP addr16 */
            uint8_t high = fetch_byte(cpu);
            uint8_t low = fetch_byte(cpu);
            mcs51->pc = (high << 8) | low;
            break;
        }

        case 0x04:  /* INC A */
            mcs51->acc++;
            update_parity(mcs51);
            break;

        case 0x05: {  /* INC direct */
            uint8_t addr = fetch_byte(cpu);
            uint8_t value = read_direct(mcs51, addr);
            write_direct(mcs51, addr, value + 1);
            break;
        }

        case 0x08:  /* INC R0 */
        case 0x09:  /* INC R1 */
        case 0x0A:  /* INC R2 */
        case 0x0B:  /* INC R3 */
        case 0x0C:  /* INC R4 */
        case 0x0D:  /* INC R5 */
        case 0x0E:  /* INC R6 */
        case 0x0F: {  /* INC R7 */
            uint8_t reg = opcode & 0x07;
            uint8_t bank = get_register_bank(mcs51);
            mcs51->iram[bank + reg]++;
            break;
        }

        case 0x14:  /* DEC A */
            mcs51->acc--;
            update_parity(mcs51);
            break;

        case 0x15: {  /* DEC direct */
            uint8_t addr = fetch_byte(cpu);
            uint8_t value = read_direct(mcs51, addr);
            write_direct(mcs51, addr, value - 1);
            break;
        }

        case 0x18:  /* DEC R0 */
        case 0x19:  /* DEC R1 */
        case 0x1A:  /* DEC R2 */
        case 0x1B:  /* DEC R3 */
        case 0x1C:  /* DEC R4 */
        case 0x1D:  /* DEC R5 */
        case 0x1E:  /* DEC R6 */
        case 0x1F: {  /* DEC R7 */
            uint8_t reg = opcode & 0x07;
            uint8_t bank = get_register_bank(mcs51);
            mcs51->iram[bank + reg]--;
            break;
        }

        case 0x24: {  /* ADD A, #data */
            uint8_t data = fetch_byte(cpu);
            uint16_t result = mcs51->acc + data;

            /* Set carry flag */
            if (result > 0xFF) {
                mcs51->psw |= PSW_CY;
            } else {
                mcs51->psw &= ~PSW_CY;
            }

            /* Set auxiliary carry */
            if (((mcs51->acc & 0x0F) + (data & 0x0F)) > 0x0F) {
                mcs51->psw |= PSW_AC;
            } else {
                mcs51->psw &= ~PSW_AC;
            }

            /* Set overflow flag */
            uint8_t old_acc = mcs51->acc;
            mcs51->acc = result & 0xFF;
            if (((old_acc ^ data ^ 0x80) & (old_acc ^ mcs51->acc) & 0x80)) {
                mcs51->psw |= PSW_OV;
            } else {
                mcs51->psw &= ~PSW_OV;
            }

            update_parity(mcs51);
            break;
        }

        case 0x25: {  /* ADD A, direct */
            uint8_t addr = fetch_byte(cpu);
            uint8_t data = read_direct(mcs51, addr);
            uint16_t result = mcs51->acc + data;

            if (result > 0xFF) {
                mcs51->psw |= PSW_CY;
            } else {
                mcs51->psw &= ~PSW_CY;
            }

            if (((mcs51->acc & 0x0F) + (data & 0x0F)) > 0x0F) {
                mcs51->psw |= PSW_AC;
            } else {
                mcs51->psw &= ~PSW_AC;
            }

            uint8_t old_acc = mcs51->acc;
            mcs51->acc = result & 0xFF;
            if (((old_acc ^ data ^ 0x80) & (old_acc ^ mcs51->acc) & 0x80)) {
                mcs51->psw |= PSW_OV;
            } else {
                mcs51->psw &= ~PSW_OV;
            }

            update_parity(mcs51);
            break;
        }

        case 0x74: {  /* MOV A, #data */
            mcs51->acc = fetch_byte(cpu);
            update_parity(mcs51);
            break;
        }

        case 0x75: {  /* MOV direct, #data */
            uint8_t addr = fetch_byte(cpu);
            uint8_t data = fetch_byte(cpu);
            write_direct(mcs51, addr, data);
            break;
        }

        case 0x78:  /* MOV R0, #data */
        case 0x79:  /* MOV R1, #data */
        case 0x7A:  /* MOV R2, #data */
        case 0x7B:  /* MOV R3, #data */
        case 0x7C:  /* MOV R4, #data */
        case 0x7D:  /* MOV R5, #data */
        case 0x7E:  /* MOV R6, #data */
        case 0x7F: {  /* MOV R7, #data */
            uint8_t reg = opcode & 0x07;
            uint8_t bank = get_register_bank(mcs51);
            mcs51->iram[bank + reg] = fetch_byte(cpu);
            break;
        }

        case 0x80: {  /* SJMP rel */
            int8_t offset = (int8_t)fetch_byte(cpu);
            mcs51->pc += offset;
            break;
        }

        case 0x90: {  /* MOV DPTR, #data16 */
            uint8_t high = fetch_byte(cpu);
            uint8_t low = fetch_byte(cpu);
            mcs51->dptr = (high << 8) | low;
            write_direct(mcs51, SFR_DPH, high);
            write_direct(mcs51, SFR_DPL, low);
            break;
        }

        case 0xC0: {  /* PUSH direct */
            uint8_t addr = fetch_byte(cpu);
            uint8_t value = read_direct(mcs51, addr);
            push_stack(mcs51, value);
            break;
        }

        case 0xD0: {  /* POP direct */
            uint8_t addr = fetch_byte(cpu);
            uint8_t value = pop_stack(mcs51);
            write_direct(mcs51, addr, value);
            break;
        }

        case 0xE5: {  /* MOV A, direct */
            uint8_t addr = fetch_byte(cpu);
            mcs51->acc = read_direct(mcs51, addr);
            update_parity(mcs51);
            break;
        }

        case 0xF5: {  /* MOV direct, A */
            uint8_t addr = fetch_byte(cpu);
            write_direct(mcs51, addr, mcs51->acc);
            break;
        }

        /* ANL - Logical AND */
        case 0x54: {  /* ANL A, #data */
            uint8_t data = fetch_byte(cpu);
            mcs51->acc &= data;
            update_parity(mcs51);
            break;
        }

        case 0x55: {  /* ANL A, direct */
            uint8_t addr = fetch_byte(cpu);
            uint8_t data = read_direct(mcs51, addr);
            mcs51->acc &= data;
            update_parity(mcs51);
            break;
        }

        /* ORL - Logical OR */
        case 0x44: {  /* ORL A, #data */
            uint8_t data = fetch_byte(cpu);
            mcs51->acc |= data;
            update_parity(mcs51);
            break;
        }

        case 0x45: {  /* ORL A, direct */
            uint8_t addr = fetch_byte(cpu);
            uint8_t data = read_direct(mcs51, addr);
            mcs51->acc |= data;
            update_parity(mcs51);
            break;
        }

        /* XRL - Logical XOR */
        case 0x64: {  /* XRL A, #data */
            uint8_t data = fetch_byte(cpu);
            mcs51->acc ^= data;
            update_parity(mcs51);
            break;
        }

        case 0x65: {  /* XRL A, direct */
            uint8_t addr = fetch_byte(cpu);
            uint8_t data = read_direct(mcs51, addr);
            mcs51->acc ^= data;
            update_parity(mcs51);
            break;
        }

        /* CPL - Complement */
        case 0xF4:  /* CPL A */
            mcs51->acc = ~mcs51->acc;
            update_parity(mcs51);
            break;

        /* CLR - Clear */
        case 0xE4:  /* CLR A */
            mcs51->acc = 0;
            update_parity(mcs51);
            break;

        /* SUBB - Subtract with borrow */
        case 0x94: {  /* SUBB A, #data */
            uint8_t data = fetch_byte(cpu);
            uint16_t result = mcs51->acc - data - ((mcs51->psw & PSW_CY) ? 1 : 0);

            /* Set carry flag */
            if (result > 0xFF) {
                mcs51->psw |= PSW_CY;
            } else {
                mcs51->psw &= ~PSW_CY;
            }

            /* Set auxiliary carry */
            if (((mcs51->acc & 0x0F) - (data & 0x0F) - ((mcs51->psw & PSW_CY) ? 1 : 0)) < 0) {
                mcs51->psw |= PSW_AC;
            } else {
                mcs51->psw &= ~PSW_AC;
            }

            /* Set overflow flag */
            uint8_t old_acc = mcs51->acc;
            mcs51->acc = result & 0xFF;
            if (((old_acc ^ data) & (old_acc ^ mcs51->acc) & 0x80)) {
                mcs51->psw |= PSW_OV;
            } else {
                mcs51->psw &= ~PSW_OV;
            }

            update_parity(mcs51);
            break;
        }

        /* MUL - Multiply */
        case 0xA4: {  /* MUL AB */
            uint16_t result = mcs51->acc * mcs51->b;
            mcs51->acc = result & 0xFF;
            mcs51->b = (result >> 8) & 0xFF;

            mcs51->psw &= ~PSW_CY;  /* CY always cleared */
            if (result > 0xFF) {
                mcs51->psw |= PSW_OV;  /* OV set if result > 255 */
            } else {
                mcs51->psw &= ~PSW_OV;
            }

            update_parity(mcs51);
            break;
        }

        /* DIV - Divide */
        case 0x84: {  /* DIV AB */
            if (mcs51->b == 0) {
                /* Division by zero - set OV, result undefined */
                mcs51->psw |= PSW_OV;
                mcs51->psw &= ~PSW_CY;
            } else {
                uint8_t quotient = mcs51->acc / mcs51->b;
                uint8_t remainder = mcs51->acc % mcs51->b;
                mcs51->acc = quotient;
                mcs51->b = remainder;
                mcs51->psw &= ~(PSW_CY | PSW_OV);
            }
            update_parity(mcs51);
            break;
        }

        /* RR - Rotate right */
        case 0x03: {  /* RR A */
            uint8_t bit0 = mcs51->acc & 0x01;
            mcs51->acc = (mcs51->acc >> 1) | (bit0 << 7);
            update_parity(mcs51);
            break;
        }

        /* RL - Rotate left */
        case 0x23: {  /* RL A */
            uint8_t bit7 = (mcs51->acc & 0x80) >> 7;
            mcs51->acc = (mcs51->acc << 1) | bit7;
            update_parity(mcs51);
            break;
        }

        /* RRC - Rotate right through carry */
        case 0x13: {  /* RRC A */
            uint8_t bit0 = mcs51->acc & 0x01;
            uint8_t carry = (mcs51->psw & PSW_CY) ? 1 : 0;
            mcs51->acc = (mcs51->acc >> 1) | (carry << 7);
            if (bit0) {
                mcs51->psw |= PSW_CY;
            } else {
                mcs51->psw &= ~PSW_CY;
            }
            update_parity(mcs51);
            break;
        }

        /* RLC - Rotate left through carry */
        case 0x33: {  /* RLC A */
            uint8_t bit7 = (mcs51->acc & 0x80) ? 1 : 0;
            uint8_t carry = (mcs51->psw & PSW_CY) ? 1 : 0;
            mcs51->acc = (mcs51->acc << 1) | carry;
            if (bit7) {
                mcs51->psw |= PSW_CY;
            } else {
                mcs51->psw &= ~PSW_CY;
            }
            update_parity(mcs51);
            break;
        }

        /* SWAP - Swap nibbles */
        case 0xC4: {  /* SWAP A */
            uint8_t hi = (mcs51->acc & 0xF0) >> 4;
            uint8_t lo = (mcs51->acc & 0x0F) << 4;
            mcs51->acc = hi | lo;
            update_parity(mcs51);
            break;
        }

        /* JZ - Jump if A is zero */
        case 0x60: {  /* JZ rel */
            int8_t offset = (int8_t)fetch_byte(cpu);
            if (mcs51->acc == 0) {
                mcs51->pc += offset;
            }
            break;
        }

        /* JNZ - Jump if A is not zero */
        case 0x70: {  /* JNZ rel */
            int8_t offset = (int8_t)fetch_byte(cpu);
            if (mcs51->acc != 0) {
                mcs51->pc += offset;
            }
            break;
        }

        /* CJNE - Compare and jump if not equal */
        case 0xB4: {  /* CJNE A, #data, rel */
            uint8_t data = fetch_byte(cpu);
            int8_t offset = (int8_t)fetch_byte(cpu);
            if (mcs51->acc < data) {
                mcs51->psw |= PSW_CY;
            } else {
                mcs51->psw &= ~PSW_CY;
            }
            if (mcs51->acc != data) {
                mcs51->pc += offset;
            }
            break;
        }

        /* DJNZ - Decrement and jump if not zero */
        case 0xD5: {  /* DJNZ direct, rel */
            uint8_t addr = fetch_byte(cpu);
            int8_t offset = (int8_t)fetch_byte(cpu);
            uint8_t value = read_direct(mcs51, addr);
            value--;
            write_direct(mcs51, addr, value);
            if (value != 0) {
                mcs51->pc += offset;
            }
            break;
        }

        /* CALL/RET */
        case 0x12: {  /* LCALL addr16 */
            uint8_t high = fetch_byte(cpu);
            uint8_t low = fetch_byte(cpu);
            /* Push PC onto stack */
            push_stack(mcs51, mcs51->pc & 0xFF);
            push_stack(mcs51, (mcs51->pc >> 8) & 0xFF);
            mcs51->pc = (high << 8) | low;
            break;
        }

        case 0x22: {  /* RET */
            uint8_t high = pop_stack(mcs51);
            uint8_t low = pop_stack(mcs51);
            mcs51->pc = (high << 8) | low;
            break;
        }

        /* MOVC - Move code byte */
        case 0x93: {  /* MOVC A, @A+DPTR */
            uint16_t addr = mcs51->acc + mcs51->dptr;
            mcs51->acc = emu_mem_read8(cpu->bus, addr);
            update_parity(mcs51);
            break;
        }

        case 0x83: {  /* MOVC A, @A+PC */
            uint16_t addr = mcs51->acc + mcs51->pc;
            mcs51->acc = emu_mem_read8(cpu->bus, addr);
            update_parity(mcs51);
            break;
        }

        /* MOVX - Move external */
        case 0xE0: {  /* MOVX A, @DPTR */
            mcs51->acc = emu_mem_read8(cpu->bus, mcs51->dptr);
            update_parity(mcs51);
            break;
        }

        case 0xF0: {  /* MOVX @DPTR, A */
            emu_mem_write8(cpu->bus, mcs51->dptr, mcs51->acc);
            break;
        }

        case 0xE2:  /* MOVX A, @R0 */
        case 0xE3: {  /* MOVX A, @R1 */
            uint8_t reg = opcode & 0x01;
            uint8_t addr = get_register(mcs51, reg);
            mcs51->acc = emu_mem_read8(cpu->bus, addr);
            update_parity(mcs51);
            break;
        }

        case 0xF2:  /* MOVX @R0, A */
        case 0xF3: {  /* MOVX @R1, A */
            uint8_t reg = opcode & 0x01;
            uint8_t addr = get_register(mcs51, reg);
            emu_mem_write8(cpu->bus, addr, mcs51->acc);
            break;
        }

        /* XCH - Exchange */
        case 0xC5: {  /* XCH A, direct */
            uint8_t addr = fetch_byte(cpu);
            uint8_t temp = mcs51->acc;
            mcs51->acc = read_direct(mcs51, addr);
            write_direct(mcs51, addr, temp);
            update_parity(mcs51);
            break;
        }

        case 0xC8:  /* XCH A, R0 */
        case 0xC9:  /* XCH A, R1 */
        case 0xCA:  /* XCH A, R2 */
        case 0xCB:  /* XCH A, R3 */
        case 0xCC:  /* XCH A, R4 */
        case 0xCD:  /* XCH A, R5 */
        case 0xCE:  /* XCH A, R6 */
        case 0xCF: {  /* XCH A, R7 */
            uint8_t reg = opcode & 0x07;
            uint8_t temp = mcs51->acc;
            mcs51->acc = get_register(mcs51, reg);
            set_register(mcs51, reg, temp);
            update_parity(mcs51);
            break;
        }

        /* XCHD - Exchange digit */
        case 0xD6:  /* XCHD A, @R0 */
        case 0xD7: {  /* XCHD A, @R1 */
            uint8_t reg = opcode & 0x01;
            uint8_t addr = get_register(mcs51, reg);
            uint8_t data = mcs51->iram[addr];
            uint8_t temp = mcs51->acc & 0x0F;
            mcs51->acc = (mcs51->acc & 0xF0) | (data & 0x0F);
            mcs51->iram[addr] = (data & 0xF0) | temp;
            update_parity(mcs51);
            break;
        }

        /* MOVC - Move code byte */
        case 0xD4: {  /* DA A */
            uint8_t correction = 0;
            if ((mcs51->acc & 0x0F) > 9 || (mcs51->psw & PSW_AC)) {
                correction = 0x06;
            }
            if ((mcs51->acc & 0xF0) > 0x90 || (mcs51->psw & PSW_CY)) {
                correction |= 0x60;
            }
            uint16_t result = mcs51->acc + correction;
            if (result > 0xFF) {
                mcs51->psw |= PSW_CY;
            }
            mcs51->acc = result & 0xFF;
            update_parity(mcs51);
            break;
        }

        /* ACALL - Absolute call */
        case 0x11: case 0x31: case 0x51: case 0x71:
        case 0x91: case 0xB1: case 0xD1: case 0xF1: {
            uint8_t addr11_low = fetch_byte(cpu);
            uint16_t target = (mcs51->pc & 0xF800) | ((opcode & 0xE0) << 3) | addr11_low;
            push_stack(mcs51, mcs51->pc & 0xFF);
            push_stack(mcs51, (mcs51->pc >> 8) & 0xFF);
            mcs51->pc = target;
            break;
        }

        /* AJMP - Absolute jump */
        case 0x01: case 0x21: case 0x41: case 0x61:
        case 0x81: case 0xA1: case 0xC1: case 0xE1: {
            uint8_t addr11_low = fetch_byte(cpu);
            uint16_t target = (mcs51->pc & 0xF800) | ((opcode & 0xE0) << 3) | addr11_low;
            mcs51->pc = target;
            break;
        }

        /* JC/JNC - Jump if carry */
        case 0x40: {  /* JC rel */
            int8_t offset = (int8_t)fetch_byte(cpu);
            if (mcs51->psw & PSW_CY) {
                mcs51->pc += offset;
            }
            break;
        }

        case 0x50: {  /* JNC rel */
            int8_t offset = (int8_t)fetch_byte(cpu);
            if (!(mcs51->psw & PSW_CY)) {
                mcs51->pc += offset;
            }
            break;
        }

        /* JB/JNB - Jump if bit */
        case 0x20: {  /* JB bit, rel */
            uint8_t bit = fetch_byte(cpu);
            int8_t offset = (int8_t)fetch_byte(cpu);
            /* Bit addressing: bits 0-7F are in bit-addressable RAM (0x20-0x2F) */
            /* Bits 80-FF are in SFRs */
            bool bit_value;
            if (bit < 0x80) {
                uint8_t byte_addr = 0x20 + (bit >> 3);
                uint8_t bit_pos = bit & 0x07;
                bit_value = (mcs51->iram[byte_addr] >> bit_pos) & 1;
            } else {
                uint8_t byte_addr = bit & 0xF8;
                uint8_t bit_pos = bit & 0x07;
                bit_value = (read_direct(mcs51, byte_addr) >> bit_pos) & 1;
            }
            if (bit_value) {
                mcs51->pc += offset;
            }
            break;
        }

        case 0x30: {  /* JNB bit, rel */
            uint8_t bit = fetch_byte(cpu);
            int8_t offset = (int8_t)fetch_byte(cpu);
            bool bit_value;
            if (bit < 0x80) {
                uint8_t byte_addr = 0x20 + (bit >> 3);
                uint8_t bit_pos = bit & 0x07;
                bit_value = (mcs51->iram[byte_addr] >> bit_pos) & 1;
            } else {
                uint8_t byte_addr = bit & 0xF8;
                uint8_t bit_pos = bit & 0x07;
                bit_value = (read_direct(mcs51, byte_addr) >> bit_pos) & 1;
            }
            if (!bit_value) {
                mcs51->pc += offset;
            }
            break;
        }

        /* JBC - Jump if bit set and clear */
        case 0x10: {  /* JBC bit, rel */
            uint8_t bit = fetch_byte(cpu);
            int8_t offset = (int8_t)fetch_byte(cpu);
            bool bit_value;
            if (bit < 0x80) {
                uint8_t byte_addr = 0x20 + (bit >> 3);
                uint8_t bit_pos = bit & 0x07;
                bit_value = (mcs51->iram[byte_addr] >> bit_pos) & 1;
                if (bit_value) {
                    mcs51->iram[byte_addr] &= ~(1 << bit_pos);
                }
            } else {
                uint8_t byte_addr = bit & 0xF8;
                uint8_t bit_pos = bit & 0x07;
                uint8_t byte_val = read_direct(mcs51, byte_addr);
                bit_value = (byte_val >> bit_pos) & 1;
                if (bit_value) {
                    write_direct(mcs51, byte_addr, byte_val & ~(1 << bit_pos));
                }
            }
            if (bit_value) {
                mcs51->pc += offset;
            }
            break;
        }

        /* SETB/CLR - Set/clear bit */
        case 0xD2: {  /* SETB bit */
            uint8_t bit = fetch_byte(cpu);
            if (bit < 0x80) {
                uint8_t byte_addr = 0x20 + (bit >> 3);
                uint8_t bit_pos = bit & 0x07;
                mcs51->iram[byte_addr] |= (1 << bit_pos);
            } else {
                uint8_t byte_addr = bit & 0xF8;
                uint8_t bit_pos = bit & 0x07;
                write_direct(mcs51, byte_addr, read_direct(mcs51, byte_addr) | (1 << bit_pos));
            }
            break;
        }

        case 0xC2: {  /* CLR bit */
            uint8_t bit = fetch_byte(cpu);
            if (bit < 0x80) {
                uint8_t byte_addr = 0x20 + (bit >> 3);
                uint8_t bit_pos = bit & 0x07;
                mcs51->iram[byte_addr] &= ~(1 << bit_pos);
            } else {
                uint8_t byte_addr = bit & 0xF8;
                uint8_t bit_pos = bit & 0x07;
                write_direct(mcs51, byte_addr, read_direct(mcs51, byte_addr) & ~(1 << bit_pos));
            }
            break;
        }

        /* CPL bit - Complement bit */
        case 0xB2: {  /* CPL bit */
            uint8_t bit = fetch_byte(cpu);
            if (bit < 0x80) {
                uint8_t byte_addr = 0x20 + (bit >> 3);
                uint8_t bit_pos = bit & 0x07;
                mcs51->iram[byte_addr] ^= (1 << bit_pos);
            } else {
                uint8_t byte_addr = bit & 0xF8;
                uint8_t bit_pos = bit & 0x07;
                write_direct(mcs51, byte_addr, read_direct(mcs51, byte_addr) ^ (1 << bit_pos));
            }
            break;
        }

        /* MOV bit operations */
        case 0x92: {  /* MOV bit, C */
            uint8_t bit = fetch_byte(cpu);
            bool carry = (mcs51->psw & PSW_CY) != 0;
            if (bit < 0x80) {
                uint8_t byte_addr = 0x20 + (bit >> 3);
                uint8_t bit_pos = bit & 0x07;
                if (carry) {
                    mcs51->iram[byte_addr] |= (1 << bit_pos);
                } else {
                    mcs51->iram[byte_addr] &= ~(1 << bit_pos);
                }
            } else {
                uint8_t byte_addr = bit & 0xF8;
                uint8_t bit_pos = bit & 0x07;
                uint8_t byte_val = read_direct(mcs51, byte_addr);
                if (carry) {
                    write_direct(mcs51, byte_addr, byte_val | (1 << bit_pos));
                } else {
                    write_direct(mcs51, byte_addr, byte_val & ~(1 << bit_pos));
                }
            }
            break;
        }

        case 0xA2: {  /* MOV C, bit */
            uint8_t bit = fetch_byte(cpu);
            bool bit_value;
            if (bit < 0x80) {
                uint8_t byte_addr = 0x20 + (bit >> 3);
                uint8_t bit_pos = bit & 0x07;
                bit_value = (mcs51->iram[byte_addr] >> bit_pos) & 1;
            } else {
                uint8_t byte_addr = bit & 0xF8;
                uint8_t bit_pos = bit & 0x07;
                bit_value = (read_direct(mcs51, byte_addr) >> bit_pos) & 1;
            }
            if (bit_value) {
                mcs51->psw |= PSW_CY;
            } else {
                mcs51->psw &= ~PSW_CY;
            }
            break;
        }

        /* ADD with indirect addressing */
        case 0x26:  /* ADD A, @R0 */
        case 0x27: {  /* ADD A, @R1 */
            uint8_t reg = opcode & 0x01;
            uint8_t addr = get_register(mcs51, reg);
            uint8_t value = mcs51->iram[addr];
            uint16_t result = mcs51->acc + value;

            if (result > 0xFF) {
                mcs51->psw |= PSW_CY;
            } else {
                mcs51->psw &= ~PSW_CY;
            }

            if (((mcs51->acc & 0x0F) + (value & 0x0F)) > 0x0F) {
                mcs51->psw |= PSW_AC;
            } else {
                mcs51->psw &= ~PSW_AC;
            }

            if (((mcs51->acc ^ result) & (value ^ result) & 0x80)) {
                mcs51->psw |= PSW_OV;
            } else {
                mcs51->psw &= ~PSW_OV;
            }

            mcs51->acc = result & 0xFF;
            update_parity(mcs51);
            break;
        }

        /* ADD with register addressing */
        case 0x28:  /* ADD A, R0 */
        case 0x29:  /* ADD A, R1 */
        case 0x2A:  /* ADD A, R2 */
        case 0x2B:  /* ADD A, R3 */
        case 0x2C:  /* ADD A, R4 */
        case 0x2D:  /* ADD A, R5 */
        case 0x2E:  /* ADD A, R6 */
        case 0x2F: {  /* ADD A, R7 */
            uint8_t reg = opcode & 0x07;
            uint8_t value = get_register(mcs51, reg);
            uint16_t result = mcs51->acc + value;

            if (result > 0xFF) {
                mcs51->psw |= PSW_CY;
            } else {
                mcs51->psw &= ~PSW_CY;
            }

            if (((mcs51->acc & 0x0F) + (value & 0x0F)) > 0x0F) {
                mcs51->psw |= PSW_AC;
            } else {
                mcs51->psw &= ~PSW_AC;
            }

            if (((mcs51->acc ^ result) & (value ^ result) & 0x80)) {
                mcs51->psw |= PSW_OV;
            } else {
                mcs51->psw &= ~PSW_OV;
            }

            mcs51->acc = result & 0xFF;
            update_parity(mcs51);
            break;
        }

        /* More ANL/ORL/XRL variants with indirect and register addressing */
        case 0x56:  /* ANL A, @R0 */
        case 0x57: {  /* ANL A, @R1 */
            uint8_t reg = opcode & 0x01;
            uint8_t addr = get_register(mcs51, reg);
            mcs51->acc &= mcs51->iram[addr];
            update_parity(mcs51);
            break;
        }

        case 0x58:  /* ANL A, R0 */
        case 0x59:  /* ANL A, R1 */
        case 0x5A:  /* ANL A, R2 */
        case 0x5B:  /* ANL A, R3 */
        case 0x5C:  /* ANL A, R4 */
        case 0x5D:  /* ANL A, R5 */
        case 0x5E:  /* ANL A, R6 */
        case 0x5F: {  /* ANL A, R7 */
            uint8_t reg = opcode & 0x07;
            mcs51->acc &= get_register(mcs51, reg);
            update_parity(mcs51);
            break;
        }

        case 0x46:  /* ORL A, @R0 */
        case 0x47: {  /* ORL A, @R1 */
            uint8_t reg = opcode & 0x01;
            uint8_t addr = get_register(mcs51, reg);
            mcs51->acc |= mcs51->iram[addr];
            update_parity(mcs51);
            break;
        }

        case 0x48:  /* ORL A, R0 */
        case 0x49:  /* ORL A, R1 */
        case 0x4A:  /* ORL A, R2 */
        case 0x4B:  /* ORL A, R3 */
        case 0x4C:  /* ORL A, R4 */
        case 0x4D:  /* ORL A, R5 */
        case 0x4E:  /* ORL A, R6 */
        case 0x4F: {  /* ORL A, R7 */
            uint8_t reg = opcode & 0x07;
            mcs51->acc |= get_register(mcs51, reg);
            update_parity(mcs51);
            break;
        }

        case 0x66:  /* XRL A, @R0 */
        case 0x67: {  /* XRL A, @R1 */
            uint8_t reg = opcode & 0x01;
            uint8_t addr = get_register(mcs51, reg);
            mcs51->acc ^= mcs51->iram[addr];
            update_parity(mcs51);
            break;
        }

        case 0x68:  /* XRL A, R0 */
        case 0x69:  /* XRL A, R1 */
        case 0x6A:  /* XRL A, R2 */
        case 0x6B:  /* XRL A, R3 */
        case 0x6C:  /* XRL A, R4 */
        case 0x6D:  /* XRL A, R5 */
        case 0x6E:  /* XRL A, R6 */
        case 0x6F: {  /* XRL A, R7 */
            uint8_t reg = opcode & 0x07;
            mcs51->acc ^= get_register(mcs51, reg);
            update_parity(mcs51);
            break;
        }

        /* More MOV variants with indirect addressing */
        case 0xE6:  /* MOV A, @R0 */
        case 0xE7: {  /* MOV A, @R1 */
            uint8_t reg = opcode & 0x01;
            uint8_t addr = get_register(mcs51, reg);
            mcs51->acc = mcs51->iram[addr];
            update_parity(mcs51);
            break;
        }

        case 0xF6:  /* MOV @R0, A */
        case 0xF7: {  /* MOV @R1, A */
            uint8_t reg = opcode & 0x01;
            uint8_t addr = get_register(mcs51, reg);
            mcs51->iram[addr] = mcs51->acc;
            break;
        }

        case 0xA6:  /* MOV @R0, direct */
        case 0xA7: {  /* MOV @R1, direct */
            uint8_t reg = opcode & 0x01;
            uint8_t src = fetch_byte(cpu);
            uint8_t addr = get_register(mcs51, reg);
            mcs51->iram[addr] = read_direct(mcs51, src);
            break;
        }

        case 0x76:  /* MOV @R0, #data */
        case 0x77: {  /* MOV @R1, #data */
            uint8_t reg = opcode & 0x01;
            uint8_t data = fetch_byte(cpu);
            uint8_t addr = get_register(mcs51, reg);
            mcs51->iram[addr] = data;
            break;
        }

        /* MOV register to/from direct and A */
        case 0xA9:  /* MOV R1, direct */
        case 0xAA:  /* MOV R2, direct */
        case 0xAB:  /* MOV R3, direct */
        case 0xAC:  /* MOV R4, direct */
        case 0xAD:  /* MOV R5, direct */
        case 0xAE:  /* MOV R6, direct */
        case 0xAF: {  /* MOV R7, direct */
            uint8_t reg = opcode & 0x07;
            uint8_t addr = fetch_byte(cpu);
            set_register(mcs51, reg, read_direct(mcs51, addr));
            break;
        }

        case 0x88:  /* MOV direct, R0 */
        case 0x89:  /* MOV direct, R1 */
        case 0x8A:  /* MOV direct, R2 */
        case 0x8B:  /* MOV direct, R3 */
        case 0x8C:  /* MOV direct, R4 */
        case 0x8D:  /* MOV direct, R5 */
        case 0x8E:  /* MOV direct, R6 */
        case 0x8F: {  /* MOV direct, R7 */
            uint8_t reg = opcode & 0x07;
            uint8_t addr = fetch_byte(cpu);
            write_direct(mcs51, addr, get_register(mcs51, reg));
            break;
        }

        case 0xE8:  /* MOV A, R0 */
        case 0xE9:  /* MOV A, R1 */
        case 0xEA:  /* MOV A, R2 */
        case 0xEB:  /* MOV A, R3 */
        case 0xEC:  /* MOV A, R4 */
        case 0xED:  /* MOV A, R5 */
        case 0xEE:  /* MOV A, R6 */
        case 0xEF: {  /* MOV A, R7 */
            uint8_t reg = opcode & 0x07;
            mcs51->acc = get_register(mcs51, reg);
            update_parity(mcs51);
            break;
        }

        case 0xF8:  /* MOV R0, A */
        case 0xF9:  /* MOV R1, A */
        case 0xFA:  /* MOV R2, A */
        case 0xFB:  /* MOV R3, A */
        case 0xFC:  /* MOV R4, A */
        case 0xFD:  /* MOV R5, A */
        case 0xFE:  /* MOV R6, A */
        case 0xFF: {  /* MOV R7, A */
            uint8_t reg = opcode & 0x07;
            set_register(mcs51, reg, mcs51->acc);
            break;
        }

        /* More CJNE variants */
        case 0xB5: {  /* CJNE A, direct, rel */
            uint8_t addr = fetch_byte(cpu);
            int8_t offset = (int8_t)fetch_byte(cpu);
            uint8_t value = read_direct(mcs51, addr);
            if (mcs51->acc < value) {
                mcs51->psw |= PSW_CY;
            } else {
                mcs51->psw &= ~PSW_CY;
            }
            if (mcs51->acc != value) {
                mcs51->pc += offset;
            }
            break;
        }

        case 0xB6:  /* CJNE @R0, #data, rel */
        case 0xB7: {  /* CJNE @R1, #data, rel */
            uint8_t reg = opcode & 0x01;
            uint8_t data = fetch_byte(cpu);
            int8_t offset = (int8_t)fetch_byte(cpu);
            uint8_t addr = get_register(mcs51, reg);
            uint8_t value = mcs51->iram[addr];
            if (value < data) {
                mcs51->psw |= PSW_CY;
            } else {
                mcs51->psw &= ~PSW_CY;
            }
            if (value != data) {
                mcs51->pc += offset;
            }
            break;
        }

        case 0xB8:  /* CJNE R0, #data, rel */
        case 0xB9:  /* CJNE R1, #data, rel */
        case 0xBA:  /* CJNE R2, #data, rel */
        case 0xBB:  /* CJNE R3, #data, rel */
        case 0xBC:  /* CJNE R4, #data, rel */
        case 0xBD:  /* CJNE R5, #data, rel */
        case 0xBE:  /* CJNE R6, #data, rel */
        case 0xBF: {  /* CJNE R7, #data, rel */
            uint8_t reg = opcode & 0x07;
            uint8_t data = fetch_byte(cpu);
            int8_t offset = (int8_t)fetch_byte(cpu);
            uint8_t value = get_register(mcs51, reg);
            if (value < data) {
                mcs51->psw |= PSW_CY;
            } else {
                mcs51->psw &= ~PSW_CY;
            }
            if (value != data) {
                mcs51->pc += offset;
            }
            break;
        }

        /* More DJNZ variants */
        case 0xD8:  /* DJNZ R0, rel */
        case 0xD9:  /* DJNZ R1, rel */
        case 0xDA:  /* DJNZ R2, rel */
        case 0xDB:  /* DJNZ R3, rel */
        case 0xDC:  /* DJNZ R4, rel */
        case 0xDD:  /* DJNZ R5, rel */
        case 0xDE:  /* DJNZ R6, rel */
        case 0xDF: {  /* DJNZ R7, rel */
            uint8_t reg = opcode & 0x07;
            int8_t offset = (int8_t)fetch_byte(cpu);
            uint8_t value = get_register(mcs51, reg);
            value--;
            set_register(mcs51, reg, value);
            if (value != 0) {
                mcs51->pc += offset;
            }
            break;
        }

        /* RETI - Return from interrupt */
        case 0x32: {  /* RETI */
            uint8_t high = pop_stack(mcs51);
            uint8_t low = pop_stack(mcs51);
            mcs51->pc = (high << 8) | low;
            /* TODO: Re-enable interrupts if needed */
            break;
        }

        /* Bit logic operations */
        case 0x82: {  /* ANL C, bit */
            uint8_t bit = fetch_byte(cpu);
            bool bit_value;
            if (bit < 0x80) {
                uint8_t byte_addr = 0x20 + (bit >> 3);
                uint8_t bit_pos = bit & 0x07;
                bit_value = (mcs51->iram[byte_addr] >> bit_pos) & 1;
            } else {
                uint8_t byte_addr = bit & 0xF8;
                uint8_t bit_pos = bit & 0x07;
                bit_value = (read_direct(mcs51, byte_addr) >> bit_pos) & 1;
            }
            if (!(mcs51->psw & PSW_CY) || !bit_value) {
                mcs51->psw &= ~PSW_CY;
            }
            break;
        }

        case 0xB0: {  /* ANL C, /bit */
            uint8_t bit = fetch_byte(cpu);
            bool bit_value;
            if (bit < 0x80) {
                uint8_t byte_addr = 0x20 + (bit >> 3);
                uint8_t bit_pos = bit & 0x07;
                bit_value = (mcs51->iram[byte_addr] >> bit_pos) & 1;
            } else {
                uint8_t byte_addr = bit & 0xF8;
                uint8_t bit_pos = bit & 0x07;
                bit_value = (read_direct(mcs51, byte_addr) >> bit_pos) & 1;
            }
            if (!(mcs51->psw & PSW_CY) || bit_value) {
                mcs51->psw &= ~PSW_CY;
            }
            break;
        }

        case 0x72: {  /* ORL C, bit */
            uint8_t bit = fetch_byte(cpu);
            bool bit_value;
            if (bit < 0x80) {
                uint8_t byte_addr = 0x20 + (bit >> 3);
                uint8_t bit_pos = bit & 0x07;
                bit_value = (mcs51->iram[byte_addr] >> bit_pos) & 1;
            } else {
                uint8_t byte_addr = bit & 0xF8;
                uint8_t bit_pos = bit & 0x07;
                bit_value = (read_direct(mcs51, byte_addr) >> bit_pos) & 1;
            }
            if ((mcs51->psw & PSW_CY) || bit_value) {
                mcs51->psw |= PSW_CY;
            }
            break;
        }

        case 0xA0: {  /* ORL C, /bit */
            uint8_t bit = fetch_byte(cpu);
            bool bit_value;
            if (bit < 0x80) {
                uint8_t byte_addr = 0x20 + (bit >> 3);
                uint8_t bit_pos = bit & 0x07;
                bit_value = (mcs51->iram[byte_addr] >> bit_pos) & 1;
            } else {
                uint8_t byte_addr = bit & 0xF8;
                uint8_t bit_pos = bit & 0x07;
                bit_value = (read_direct(mcs51, byte_addr) >> bit_pos) & 1;
            }
            if ((mcs51->psw & PSW_CY) || !bit_value) {
                mcs51->psw |= PSW_CY;
            }
            break;
        }

        /* CLR/SETB C - Clear/set carry */
        case 0xC3:  /* CLR C */
            mcs51->psw &= ~PSW_CY;
            break;

        case 0xD3:  /* SETB C */
            mcs51->psw |= PSW_CY;
            break;

        /* CPL C - Complement carry */
        case 0xB3:  /* CPL C */
            mcs51->psw ^= PSW_CY;
            break;

        default:
            /* Unknown instruction - treat as NOP for now */
            break;
    }

    /* Sync SFR mirrors */
    mcs51->sfr[SFR_ACC - 0x80] = mcs51->acc;
    mcs51->sfr[SFR_B - 0x80] = mcs51->b;
    mcs51->sfr[SFR_PSW - 0x80] = mcs51->psw;
    mcs51->sfr[SFR_SP - 0x80] = mcs51->sp;

    return 1;  /* 1 machine cycle (12 clock cycles on original 8051) */
}

static uint64_t mcs51_get_pc(emu_cpu_t *cpu) {
    if (!cpu || !cpu->arch_data) {
        return 0;
    }

    mcs51_cpu_t *mcs51 = (mcs51_cpu_t *)cpu->arch_data;
    return mcs51->pc;
}

static void mcs51_set_pc(emu_cpu_t *cpu, uint64_t pc) {
    if (!cpu || !cpu->arch_data) {
        return;
    }

    mcs51_cpu_t *mcs51 = (mcs51_cpu_t *)cpu->arch_data;
    mcs51->pc = pc & 0xFFFF;
}

static uint64_t mcs51_get_reg(emu_cpu_t *cpu, int reg) {
    if (!cpu || !cpu->arch_data) {
        return 0;
    }

    mcs51_cpu_t *mcs51 = (mcs51_cpu_t *)cpu->arch_data;

    /* Register mapping:
     * 0 = ACC, 1 = B, 2 = PSW, 3 = SP, 4 = DPTR
     * 8-15 = R0-R7 (current bank)
     */
    if (reg == 0) {
        return mcs51->acc;
    } else if (reg == 1) {
        return mcs51->b;
    } else if (reg == 2) {
        return mcs51->psw;
    } else if (reg == 3) {
        return mcs51->sp;
    } else if (reg == 4) {
        return mcs51->dptr;
    } else if (reg >= 8 && reg <= 15) {
        uint8_t bank = get_register_bank(mcs51);
        return mcs51->iram[bank + (reg - 8)];
    }

    return 0;
}

static void mcs51_set_reg(emu_cpu_t *cpu, int reg, uint64_t value) {
    if (!cpu || !cpu->arch_data) {
        return;
    }

    mcs51_cpu_t *mcs51 = (mcs51_cpu_t *)cpu->arch_data;

    if (reg == 0) {
        mcs51->acc = value & 0xFF;
        update_parity(mcs51);
    } else if (reg == 1) {
        mcs51->b = value & 0xFF;
    } else if (reg == 2) {
        mcs51->psw = value & 0xFF;
    } else if (reg == 3) {
        mcs51->sp = value & 0xFF;
    } else if (reg == 4) {
        mcs51->dptr = value & 0xFFFF;
        write_direct(mcs51, SFR_DPH, (value >> 8) & 0xFF);
        write_direct(mcs51, SFR_DPL, value & 0xFF);
    } else if (reg >= 8 && reg <= 15) {
        uint8_t bank = get_register_bank(mcs51);
        mcs51->iram[bank + (reg - 8)] = value & 0xFF;
    }
}

static void mcs51_reset(emu_cpu_t *cpu) {
    if (!cpu || !cpu->arch_data) {
        return;
    }

    mcs51_cpu_t *mcs51 = (mcs51_cpu_t *)cpu->arch_data;

    /* Reset CPU state */
    memset(mcs51, 0, sizeof(mcs51_cpu_t));

    /* Initialize stack pointer */
    mcs51->sp = 0x07;
    write_direct(mcs51, SFR_SP, 0x07);

    /* PC starts at 0x0000 */
    mcs51->pc = 0x0000;
}

static emu_cpu_t* mcs51_create(void) {
    emu_cpu_t *cpu = malloc(sizeof(emu_cpu_t));
    if (!cpu) {
        return NULL;
    }

    mcs51_cpu_t *mcs51 = malloc(sizeof(mcs51_cpu_t));
    if (!mcs51) {
        free(cpu);
        return NULL;
    }

    /* Initialize CPU state */
    memset(mcs51, 0, sizeof(mcs51_cpu_t));
    mcs51->sp = 0x07;
    mcs51->pc = 0x0000;

    cpu->arch_data = mcs51;
    cpu->bus = NULL;
    cpu->ops = NULL;

    return cpu;
}

static void mcs51_destroy(emu_cpu_t *cpu) {
    if (!cpu) {
        return;
    }

    if (cpu->arch_data) {
        free(cpu->arch_data);
    }

    free(cpu);
}

static const emu_cpu_ops_t mcs51_ops = {
    .name = "mcs51",
    .create = mcs51_create,
    .destroy = mcs51_destroy,
    .step = mcs51_step,
    .reset = mcs51_reset,
    .get_pc = mcs51_get_pc,
    .set_pc = mcs51_set_pc,
    .get_reg = mcs51_get_reg,
    .set_reg = mcs51_set_reg,
};

void mcs51_register(void) {
    emu_cpu_register(&mcs51_ops);
}
