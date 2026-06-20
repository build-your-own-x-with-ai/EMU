#include "cpu/riscv.h"
#include "emu/cpu.h"
#include "emu/memory.h"
#include <stdlib.h>
#include <string.h>

static emu_cpu_t* riscv_create(void) {
    emu_cpu_t *cpu = malloc(sizeof(emu_cpu_t));
    if (!cpu) {
        return NULL;
    }

    riscv_cpu_t *rv = malloc(sizeof(riscv_cpu_t));
    if (!rv) {
        free(cpu);
        return NULL;
    }

    memset(rv->regs, 0, sizeof(rv->regs));
    rv->pc = 0;
    memset(rv->csr, 0, sizeof(rv->csr));

    cpu->arch_data = rv;
    cpu->bus = NULL;
    cpu->ops = NULL;

    return cpu;
}

static void riscv_destroy(emu_cpu_t *cpu) {
    if (!cpu) {
        return;
    }

    free(cpu->arch_data);
    free(cpu);
}

static void riscv_reset(emu_cpu_t *cpu) {
    if (!cpu || !cpu->arch_data) {
        return;
    }

    riscv_cpu_t *rv = (riscv_cpu_t *)cpu->arch_data;
    memset(rv->regs, 0, sizeof(rv->regs));
    rv->pc = 0;
    memset(rv->csr, 0, sizeof(rv->csr));
}

static uint32_t riscv_step(emu_cpu_t *cpu) {
    if (!cpu || !cpu->arch_data || !cpu->bus) {
        return 1;
    }

    riscv_cpu_t *rv = (riscv_cpu_t *)cpu->arch_data;

    /* Fetch instruction from PC */
    uint32_t inst = emu_mem_read32(cpu->bus, rv->pc);

    /* Increment PC (will be overridden by branches/jumps) */
    rv->pc += 4;

    /* Decode */
    uint32_t opcode = get_opcode(inst);
    uint32_t rd = get_rd(inst);
    uint32_t funct3 = get_funct3(inst);
    uint32_t rs1 = get_rs1(inst);
    uint32_t rs2 = get_rs2(inst);
    uint32_t funct7 = get_funct7(inst);
    int32_t imm_i = get_imm_i(inst);
    int32_t imm_s = get_imm_s(inst);
    uint32_t imm_u = get_imm_u(inst);
    int32_t imm_b = get_imm_b(inst);
    int32_t imm_j = get_imm_j(inst);

    /* Execute based on opcode */
    switch (opcode) {
        case OPCODE_OP: {
            /* R-type ALU operations */
            uint32_t src1 = (rs1 == 0) ? 0 : rv->regs[rs1];
            uint32_t src2 = (rs2 == 0) ? 0 : rv->regs[rs2];
            uint32_t result = 0;

            if (funct3 == 0x0) {
                if (funct7 == 0x00) {
                    /* ADD */
                    result = src1 + src2;
                } else if (funct7 == 0x20) {
                    /* SUB */
                    result = src1 - src2;
                }
            } else if (funct3 == 0x1) {
                /* SLL - shift left logical */
                result = src1 << (src2 & 0x1F);
            } else if (funct3 == 0x2) {
                /* SLT - set less than (signed) */
                result = ((int32_t)src1 < (int32_t)src2) ? 1 : 0;
            } else if (funct3 == 0x3) {
                /* SLTU - set less than unsigned */
                result = (src1 < src2) ? 1 : 0;
            } else if (funct3 == 0x4) {
                /* XOR */
                result = src1 ^ src2;
            } else if (funct3 == 0x5) {
                if (funct7 == 0x00) {
                    /* SRL - shift right logical */
                    result = src1 >> (src2 & 0x1F);
                } else if (funct7 == 0x20) {
                    /* SRA - shift right arithmetic */
                    result = (uint32_t)((int32_t)src1 >> (src2 & 0x1F));
                }
            } else if (funct3 == 0x6) {
                /* OR */
                result = src1 | src2;
            } else if (funct3 == 0x7) {
                /* AND */
                result = src1 & src2;
            }

            /* Write result (x0 writes are ignored) */
            if (rd != 0) {
                rv->regs[rd] = result;
            }
            break;
        }

        case OPCODE_OP_IMM: {
            /* I-type ALU operations */
            uint32_t src1 = (rs1 == 0) ? 0 : rv->regs[rs1];
            uint32_t result = 0;

            if (funct3 == 0x0) {
                /* ADDI */
                result = src1 + (uint32_t)imm_i;
            } else if (funct3 == 0x2) {
                /* SLTI - set less than immediate (signed) */
                result = ((int32_t)src1 < imm_i) ? 1 : 0;
            } else if (funct3 == 0x3) {
                /* SLTIU - set less than immediate unsigned */
                result = (src1 < (uint32_t)imm_i) ? 1 : 0;
            } else if (funct3 == 0x4) {
                /* XORI */
                result = src1 ^ (uint32_t)imm_i;
            } else if (funct3 == 0x6) {
                /* ORI */
                result = src1 | (uint32_t)imm_i;
            } else if (funct3 == 0x7) {
                /* ANDI */
                result = src1 & (uint32_t)imm_i;
            } else if (funct3 == 0x1) {
                /* SLLI - shift left logical immediate */
                uint32_t shamt = imm_i & 0x1F;
                result = src1 << shamt;
            } else if (funct3 == 0x5) {
                uint32_t shamt = imm_i & 0x1F;
                if ((imm_i & 0x400) == 0) {
                    /* SRLI - shift right logical immediate */
                    result = src1 >> shamt;
                } else {
                    /* SRAI - shift right arithmetic immediate */
                    result = (uint32_t)((int32_t)src1 >> shamt);
                }
            }

            /* Write result (x0 writes are ignored) */
            if (rd != 0) {
                rv->regs[rd] = result;
            }
            break;
        }

        case OPCODE_LOAD: {
            /* Load instructions: LB, LH, LW, LBU, LHU */
            uint32_t base = (rs1 == 0) ? 0 : rv->regs[rs1];
            uint32_t addr = base + (uint32_t)imm_i;
            uint32_t result = 0;

            if (funct3 == 0x0) {
                /* LB - load byte (sign-extended) */
                uint8_t val = emu_mem_read8(cpu->bus, addr);
                result = (uint32_t)(int32_t)(int8_t)val;
            } else if (funct3 == 0x1) {
                /* LH - load halfword (sign-extended) */
                uint16_t val = emu_mem_read16(cpu->bus, addr);
                result = (uint32_t)(int32_t)(int16_t)val;
            } else if (funct3 == 0x2) {
                /* LW - load word */
                result = emu_mem_read32(cpu->bus, addr);
            } else if (funct3 == 0x4) {
                /* LBU - load byte unsigned */
                result = emu_mem_read8(cpu->bus, addr);
            } else if (funct3 == 0x5) {
                /* LHU - load halfword unsigned */
                result = emu_mem_read16(cpu->bus, addr);
            }

            /* Write result (x0 writes are ignored) */
            if (rd != 0) {
                rv->regs[rd] = result;
            }
            break;
        }

        case OPCODE_STORE: {
            /* Store instructions: SB, SH, SW */
            uint32_t base = (rs1 == 0) ? 0 : rv->regs[rs1];
            uint32_t addr = base + (uint32_t)imm_s;
            uint32_t value = (rs2 == 0) ? 0 : rv->regs[rs2];

            if (funct3 == 0x0) {
                /* SB - store byte */
                emu_mem_write8(cpu->bus, addr, (uint8_t)value);
            } else if (funct3 == 0x1) {
                /* SH - store halfword */
                emu_mem_write16(cpu->bus, addr, (uint16_t)value);
            } else if (funct3 == 0x2) {
                /* SW - store word */
                emu_mem_write32(cpu->bus, addr, value);
            }
            break;
        }

        case OPCODE_LUI: {
            /* LUI - load upper immediate */
            if (rd != 0) {
                rv->regs[rd] = imm_u;
            }
            break;
        }

        case OPCODE_AUIPC: {
            /* AUIPC - add upper immediate to PC */
            uint32_t result = (rv->pc - 4) + imm_u;  /* PC was already incremented */
            if (rd != 0) {
                rv->regs[rd] = result;
            }
            break;
        }

        case OPCODE_BRANCH: {
            /* Branch instructions: BEQ, BNE, BLT, BGE, BLTU, BGEU */
            uint32_t src1 = (rs1 == 0) ? 0 : rv->regs[rs1];
            uint32_t src2 = (rs2 == 0) ? 0 : rv->regs[rs2];
            bool taken = false;

            if (funct3 == 0x0) {
                /* BEQ - branch if equal */
                taken = (src1 == src2);
            } else if (funct3 == 0x1) {
                /* BNE - branch if not equal */
                taken = (src1 != src2);
            } else if (funct3 == 0x4) {
                /* BLT - branch if less than (signed) */
                taken = ((int32_t)src1 < (int32_t)src2);
            } else if (funct3 == 0x5) {
                /* BGE - branch if greater or equal (signed) */
                taken = ((int32_t)src1 >= (int32_t)src2);
            } else if (funct3 == 0x6) {
                /* BLTU - branch if less than (unsigned) */
                taken = (src1 < src2);
            } else if (funct3 == 0x7) {
                /* BGEU - branch if greater or equal (unsigned) */
                taken = (src1 >= src2);
            }

            if (taken) {
                /* Branch taken: PC = PC - 4 + offset (PC already incremented) */
                rv->pc = (rv->pc - 4) + (uint32_t)imm_b;
            }
            break;
        }

        case OPCODE_JAL: {
            /* JAL - jump and link */
            uint32_t return_addr = rv->pc;  /* PC already incremented */
            rv->pc = (rv->pc - 4) + (uint32_t)imm_j;

            if (rd != 0) {
                rv->regs[rd] = return_addr;
            }
            break;
        }

        case OPCODE_JALR: {
            /* JALR - jump and link register */
            uint32_t base = (rs1 == 0) ? 0 : rv->regs[rs1];
            uint32_t target = (base + (uint32_t)imm_i) & ~1;  /* Clear LSB */
            uint32_t return_addr = rv->pc;  /* PC already incremented */

            rv->pc = target;

            if (rd != 0) {
                rv->regs[rd] = return_addr;
            }
            break;
        }

        case OPCODE_SYSTEM: {
            /* ECALL, EBREAK, and CSR instructions */
            if (funct3 == 0x0) {
                if (imm_i == 0) {
                    /* ECALL - environment call */
                    /* For now, treat as NOP - will implement trap handling later */
                } else if (imm_i == 1) {
                    /* EBREAK - breakpoint */
                    /* For now, treat as NOP - will implement trap handling later */
                }
            } else {
                /* CSR instructions */
                uint32_t csr_addr = (uint32_t)imm_i & 0xFFF;
                uint32_t csr_val = rv->csr[csr_addr];
                uint32_t src_val = (rs1 == 0) ? 0 : rv->regs[rs1];
                uint32_t new_csr_val = csr_val;

                if (funct3 == 0x1) {
                    /* CSRRW - CSR read/write */
                    new_csr_val = src_val;
                } else if (funct3 == 0x2) {
                    /* CSRRS - CSR read and set bits */
                    if (rs1 != 0) {
                        new_csr_val = csr_val | src_val;
                    }
                } else if (funct3 == 0x3) {
                    /* CSRRC - CSR read and clear bits */
                    if (rs1 != 0) {
                        new_csr_val = csr_val & ~src_val;
                    }
                } else if (funct3 == 0x5) {
                    /* CSRRWI - CSR read/write immediate */
                    new_csr_val = rs1;  /* rs1 field contains immediate value */
                } else if (funct3 == 0x6) {
                    /* CSRRSI - CSR read and set bits immediate */
                    if (rs1 != 0) {
                        new_csr_val = csr_val | rs1;
                    }
                } else if (funct3 == 0x7) {
                    /* CSRRCI - CSR read and clear bits immediate */
                    if (rs1 != 0) {
                        new_csr_val = csr_val & ~rs1;
                    }
                }

                /* Write old CSR value to rd */
                if (rd != 0) {
                    rv->regs[rd] = csr_val;
                }

                /* Update CSR with new value */
                rv->csr[csr_addr] = new_csr_val;
            }
            break;
        }

        case OPCODE_FENCE: {
            /* FENCE - memory ordering (NOP for single-threaded emulator) */
            break;
        }

        default:
            /* Unknown instruction - treat as NOP for now */
            break;
    }

    return 1; /* 1 cycle per instruction for now */
}


static uint64_t riscv_get_pc(emu_cpu_t *cpu) {
    if (!cpu || !cpu->arch_data) {
        return 0;
    }

    riscv_cpu_t *rv = (riscv_cpu_t *)cpu->arch_data;
    return rv->pc;
}

static void riscv_set_pc(emu_cpu_t *cpu, uint64_t pc) {
    if (!cpu || !cpu->arch_data) {
        return;
    }

    riscv_cpu_t *rv = (riscv_cpu_t *)cpu->arch_data;
    rv->pc = (uint32_t)pc;
}

static uint64_t riscv_get_reg(emu_cpu_t *cpu, int reg_id) {
    if (!cpu || !cpu->arch_data || reg_id < 0 || reg_id >= 32) {
        return 0;
    }

    riscv_cpu_t *rv = (riscv_cpu_t *)cpu->arch_data;

    /* x0 is hardwired to zero */
    if (reg_id == 0) {
        return 0;
    }

    return rv->regs[reg_id];
}

static void riscv_set_reg(emu_cpu_t *cpu, int reg_id, uint64_t value) {
    if (!cpu || !cpu->arch_data || reg_id < 0 || reg_id >= 32) {
        return;
    }

    /* x0 is hardwired to zero - writes are ignored */
    if (reg_id == 0) {
        return;
    }

    riscv_cpu_t *rv = (riscv_cpu_t *)cpu->arch_data;
    rv->regs[reg_id] = (uint32_t)value;
}

static void riscv_deliver_interrupt(emu_cpu_t *cpu, int irq) {
    /* Will be implemented in commit 28 */
    (void)cpu;
    (void)irq;
}

static void riscv_dump_state(emu_cpu_t *cpu) {
    if (!cpu || !cpu->arch_data) {
        return;
    }

    riscv_cpu_t *rv = (riscv_cpu_t *)cpu->arch_data;

    /* Print PC and first few registers */
    for (int i = 0; i < 8; i++) {
        /* x0 always reads as zero */
        uint32_t val = (i == 0) ? 0 : rv->regs[i];
        (void)val; /* Suppress unused warning - will print in future commit */
    }
}

static const emu_cpu_ops_t riscv_ops = {
    .name = "riscv32",
    .create = riscv_create,
    .destroy = riscv_destroy,
    .reset = riscv_reset,
    .step = riscv_step,
    .get_pc = riscv_get_pc,
    .set_pc = riscv_set_pc,
    .get_reg = riscv_get_reg,
    .set_reg = riscv_set_reg,
    .deliver_interrupt = riscv_deliver_interrupt,
    .dump_state = riscv_dump_state,
};

void riscv_register(void) {
    emu_cpu_register(&riscv_ops);
}
