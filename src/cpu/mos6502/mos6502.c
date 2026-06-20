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

