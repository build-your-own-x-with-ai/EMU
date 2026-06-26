#include "nes/bus.h"
#include "nes/memory_bus.h"
#include "emu/machine.h"
#include "emu/memory.h"
#include "emu/cpu.h"
#include "cpu/mos6502.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* NES memory map:
 * 0x0000-0x1FFF: CPU RAM (2KB, mirrored 4 times)
 * 0x2000-0x3FFF: PPU registers (8 bytes, mirrored)
 * 0x4000-0x4013: APU registers
 * 0x4014: OAM DMA
 * 0x4015: APU status
 * 0x4016: Joypad 1
 * 0x4017: Joypad 2
 * 0x4018-0x401F: Test mode
 * 0x4020-0xFFFF: Cartridge space (PRG ROM, etc.)
 */

nes_machine_t* nes_machine_create(void) {
    nes_machine_t *nes = calloc(1, sizeof(nes_machine_t));
    if (!nes) return NULL;

    /* Register MOS 6502 CPU */
    mos6502_register();

    /* Create base machine with MOS 6502 */
    nes->machine = emu_machine_create("mos6502");
    if (!nes->machine) {
        free(nes);
        return NULL;
    }

    /* Initialize CPU RAM */
    memset(nes->cpu_ram, 0, sizeof(nes->cpu_ram));

    return nes;
}

void nes_machine_destroy(nes_machine_t *nes) {
    if (!nes) return;

    if (nes->cartridge) {
        nes_cartridge_destroy(nes->cartridge);
    }

    if (nes->ppu) {
        nes_ppu_state_t *ppu_state = nes_ppu_get_state(nes->ppu);
        if (ppu_state && ppu_state->chr_rom) {
            free(ppu_state->chr_rom);
        }
        free(nes->ppu->priv);
        emu_device_destroy(nes->ppu);
    }

    if (nes->joypad1) {
        free(nes->joypad1->priv);
        emu_device_destroy(nes->joypad1);
    }

    if (nes->machine) {
        emu_machine_destroy(nes->machine);
    }

    free(nes);
}

bool nes_machine_load_cartridge(nes_machine_t *nes, const char *rom_path) {
    if (!nes) return false;

    /* Create and load cartridge */
    nes->cartridge = nes_cartridge_create();
    if (!nes->cartridge) {
        fprintf(stderr, "Failed to create cartridge\n");
        return false;
    }

    if (!nes_cartridge_load_file(nes->cartridge, rom_path)) {
        fprintf(stderr, "Failed to load ROM file: %s\n", rom_path);
        nes_cartridge_destroy(nes->cartridge);
        nes->cartridge = NULL;
        return false;
    }

    /* Create PPU with CHR ROM from cartridge */
    nes->ppu = nes_ppu_create(
        nes->cartridge->rom.chr_rom,
        nes->cartridge->rom.chr_rom_size,
        nes->cartridge->rom.mirroring
    );
    if (!nes->ppu) {
        fprintf(stderr, "Failed to create PPU\n");
        return false;
    }

    /* Register PPU with machine for ticking */
    emu_machine_add_device(nes->machine, nes->ppu);

    /* Create joypad */
    nes->joypad1 = nes_joypad_create();
    if (!nes->joypad1) {
        fprintf(stderr, "Failed to create joypad\n");
        return false;
    }

    /* Setup memory bus for NES-specific memory mapping */
    nes_setup_memory_bus(nes);

    /* Reset the machine */
    nes_machine_reset(nes);

    printf("Cartridge loaded successfully\n");
    printf("  PRG ROM size: %zu bytes\n", nes->cartridge->rom.prg_rom_size);
    printf("  CHR ROM size: %zu bytes\n", nes->cartridge->rom.chr_rom_size);
    printf("  Mapper: %d\n", nes->cartridge->rom.mapper);
    printf("  Mirroring: %s\n",
           nes->cartridge->rom.mirroring == MIRRORING_VERTICAL ? "Vertical" :
           nes->cartridge->rom.mirroring == MIRRORING_HORIZONTAL ? "Horizontal" :
           "Four-Screen");

    return true;
}

void nes_machine_reset(nes_machine_t *nes) {
    if (!nes || !nes->machine) return;

    /* Reset machine (CPU, etc.) */
    emu_machine_reset(nes->machine);

    /* Read reset vector from cartridge */
    if (nes->cartridge) {
        uint8_t lo = nes_cartridge_read_prg(nes->cartridge, 0xFFFC);
        uint8_t hi = nes_cartridge_read_prg(nes->cartridge, 0xFFFD);
        uint16_t reset_vector = (hi << 8) | lo;

        /* Set PC to reset vector */
        nes->machine->cpu->ops->set_pc(nes->machine->cpu, reset_vector);

        printf("Reset vector: 0x%04X\n", reset_vector);
    }
}

/* Custom memory read function for NES addressing */
static uint8_t nes_read_byte(nes_machine_t *nes, uint16_t addr) {
    /* CPU RAM (0x0000-0x1FFF, mirrored) */
    if (addr < 0x2000) {
        return nes->cpu_ram[addr & 0x07FF];
    }

    /* PPU registers (0x2000-0x3FFF, mirrored every 8 bytes) */
    if (addr >= 0x2000 && addr < 0x4000) {
        uint16_t ppu_reg = (addr - 0x2000) & 0x07;
        if (nes->ppu && nes->ppu->read) {
            return nes->ppu->read(nes->ppu, ppu_reg, 1);
        }
        return 0;
    }

    /* APU and I/O registers */
    if (addr >= 0x4000 && addr < 0x4020) {
        if (addr == 0x4016 && nes->joypad1 && nes->joypad1->read) {
            /* Joypad 1 */
            return nes->joypad1->read(nes->joypad1, 0, 1);
        }
        /* Other I/O registers not implemented */
        return 0;
    }

    /* Cartridge PRG ROM (0x8000-0xFFFF) */
    if (addr >= 0x8000 && nes->cartridge) {
        return nes_cartridge_read_prg(nes->cartridge, addr);
    }

    return 0;
}

/* Custom memory write function for NES addressing */
static void nes_write_byte(nes_machine_t *nes, uint16_t addr, uint8_t data) {
    /* CPU RAM (0x0000-0x1FFF, mirrored) */
    if (addr < 0x2000) {
        nes->cpu_ram[addr & 0x07FF] = data;
        return;
    }

    /* PPU registers (0x2000-0x3FFF, mirrored every 8 bytes) */
    if (addr >= 0x2000 && addr < 0x4000) {
        uint16_t ppu_reg = (addr - 0x2000) & 0x07;
        if (nes->ppu && nes->ppu->write) {
            nes->ppu->write(nes->ppu, ppu_reg, data, 1);
        }
        return;
    }

    /* APU and I/O registers */
    if (addr >= 0x4000 && addr < 0x4020) {
        if (addr == 0x4014) {
            /* OAM DMA - copy 256 bytes from CPU RAM to PPU OAM */
            if (nes->ppu) {
                nes_ppu_state_t *ppu_state = nes_ppu_get_state(nes->ppu);
                if (ppu_state) {
                    uint16_t dma_addr = ((uint16_t)data) << 8;
                    for (int i = 0; i < 256; i++) {
                        uint8_t byte = nes_read_byte(nes, dma_addr + i);
                        ppu_state->oam_data[ppu_state->oam_addr] = byte;
                        ppu_state->oam_addr++;
                    }
                }
            }
            return;
        }

        if (addr == 0x4016 && nes->joypad1 && nes->joypad1->write) {
            /* Joypad 1 */
            nes->joypad1->write(nes->joypad1, 0, data, 1);
            return;
        }

        /* Other I/O registers not implemented */
        return;
    }
}

void nes_machine_run(nes_machine_t *nes, uint64_t cycles) {
    if (!nes || !nes->machine || !nes->machine->cpu || !nes->machine->cpu->ops) return;

    uint64_t target_cycles = nes->machine->total_cycles + cycles;
    emu_cpu_t *cpu = nes->machine->cpu;

    while (nes->machine->total_cycles < target_cycles) {
        /* Step CPU by one instruction */
        uint32_t cpu_cycles = cpu->ops->step(cpu);
        nes->machine->total_cycles += cpu_cycles;

        /* Tick PPU (3x CPU speed) */
        if (nes->ppu) {
            nes_ppu_tick_batch(nes->ppu, (uint64_t)cpu_cycles * 3);
        }

        /* Check for NMI after each instruction */
        nes_machine_check_nmi(nes);
    }

    (void)nes_read_byte;   /* Mark as used */
    (void)nes_write_byte;  /* Mark as used */
}

void nes_machine_check_nmi(nes_machine_t *nes) {
    if (!nes || !nes->ppu || !nes->machine) return;

    /* Check if PPU has pending NMI */
    if (nes_ppu_poll_nmi(nes->ppu)) {
        /* Trigger NMI on CPU */
        if (nes->machine->cpu && nes->machine->cpu->ops->deliver_interrupt) {
            nes->machine->cpu->ops->deliver_interrupt(nes->machine->cpu, -1);  /* -1 for NMI */
        }
    }
}

emu_device_t* nes_machine_get_joypad(nes_machine_t *nes) {
    return nes ? nes->joypad1 : NULL;
}

emu_device_t* nes_machine_get_ppu(nes_machine_t *nes) {
    return nes ? nes->ppu : NULL;
}
