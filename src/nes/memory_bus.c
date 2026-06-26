#include "nes/bus.h"
#include "emu/device.h"
#include "emu/memory.h"
#include <stdlib.h>

/* NES memory device - handles all NES-specific memory routing */
typedef struct {
    nes_machine_t *nes;
} nes_memory_device_t;

static uint32_t nes_memory_read(emu_device_t *dev, uint64_t offset, int size) {
    (void)size;
    nes_memory_device_t *mem_dev = (nes_memory_device_t *)dev->priv;
    nes_machine_t *nes = mem_dev->nes;
    uint16_t addr = (uint16_t)offset;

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
            return nes->joypad1->read(nes->joypad1, 0, 1);
        }
        return 0;
    }

    /* Cartridge PRG ROM (0x8000-0xFFFF) */
    if (addr >= 0x8000 && nes->cartridge) {
        return nes_cartridge_read_prg(nes->cartridge, addr);
    }

    return 0;
}

static void nes_memory_write(emu_device_t *dev, uint64_t offset, uint32_t value, int size) {
    (void)size;
    nes_memory_device_t *mem_dev = (nes_memory_device_t *)dev->priv;
    nes_machine_t *nes = mem_dev->nes;
    uint16_t addr = (uint16_t)offset;
    uint8_t data = value & 0xFF;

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
                        uint8_t byte = nes->cpu_ram[(dma_addr + i) & 0x07FF];
                        ppu_state->oam_data[ppu_state->oam_addr] = byte;
                        ppu_state->oam_addr++;
                    }
                }
            }
            return;
        }

        if (addr == 0x4016 && nes->joypad1 && nes->joypad1->write) {
            nes->joypad1->write(nes->joypad1, 0, data, 1);
            return;
        }
        return;
    }
}

void nes_setup_memory_bus(nes_machine_t *nes) {
    if (!nes || !nes->machine || !nes->machine->bus) return;

    /* Create NES memory device */
    emu_device_t *mem_dev = emu_device_create("nes_memory");
    if (!mem_dev) return;

    nes_memory_device_t *priv = malloc(sizeof(nes_memory_device_t));
    if (!priv) {
        emu_device_destroy(mem_dev);
        return;
    }

    priv->nes = nes;
    mem_dev->priv = priv;
    mem_dev->read = nes_memory_read;
    mem_dev->write = nes_memory_write;

    /* Add one large region covering all NES address space */
    emu_memory_bus_add_region(nes->machine->bus, 0x0000, 0x10000, NULL, false, mem_dev);
}
