#include "nes/ppu.h"
#include "emu/device.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* Mirror VRAM address based on mirroring mode */
static uint16_t mirror_vram_addr(const nes_ppu_state_t *ppu, uint16_t addr) {
    uint16_t mirrored_vram = addr & 0b10111111111111;  /* Clear bit 14 */
    uint16_t vram_index = mirrored_vram - 0x2000;
    uint16_t name_table = vram_index / 0x400;

    switch (ppu->mirroring) {
        case MIRRORING_VERTICAL:
            /* Vertical: 0↔2, 1↔3 */
            if (name_table == 2 || name_table == 3) {
                return vram_index - 0x800;
            }
            break;

        case MIRRORING_HORIZONTAL:
            /* Horizontal: 0↔1, 2↔3 */
            if (name_table == 2 || name_table == 1) {
                return vram_index - 0x400;
            }
            if (name_table == 3) {
                return vram_index - 0x800;
            }
            break;

        case MIRRORING_FOUR_SCREEN:
            /* No mirroring */
            break;
    }

    return vram_index;
}

/* Get current PPU address */
static uint16_t get_ppu_addr(const nes_ppu_state_t *ppu) {
    return ((uint16_t)ppu->addr.hi << 8) | ppu->addr.lo;
}

/* Set PPU address with mirroring */
static void set_ppu_addr(nes_ppu_state_t *ppu, uint16_t addr) {
    if (addr > 0x3fff) {
        addr &= 0x3fff;  /* Mirror down address above 0x3fff */
    }
    ppu->addr.hi = (addr >> 8) & 0xFF;
    ppu->addr.lo = addr & 0xFF;
}

/* Increment VRAM address */
static void increment_vram_addr(nes_ppu_state_t *ppu) {
    uint8_t inc = nes_ppu_ctrl_vram_increment(ppu->ctrl.bits);
    uint16_t addr = get_ppu_addr(ppu);
    set_ppu_addr(ppu, addr + inc);
}


/* PPU write handler */
static void nes_ppu_write(emu_device_t *dev, uint64_t offset, uint32_t value, int size) {
    (void)size;
    nes_ppu_state_t *ppu = (nes_ppu_state_t *)dev->priv;
    uint8_t data = value & 0xFF;

    switch (offset) {
        case 0: /* PPUCTRL (0x2000) */
        {
            bool before_nmi = nes_ppu_ctrl_generate_nmi(ppu->ctrl.bits);
            ppu->ctrl.bits = data;
            if (!before_nmi && nes_ppu_ctrl_generate_nmi(ppu->ctrl.bits) &&
                nes_ppu_status_in_vblank(ppu->status.bits)) {
                ppu->nmi_interrupt = true;
            }
            break;
        }

        case 1: /* PPUMASK (0x2001) */
            ppu->mask.bits = data;
            break;

        case 3: /* OAMADDR (0x2003) */
            ppu->oam_addr = data;
            break;

        case 4: /* OAMDATA (0x2004) */
            ppu->oam_data[ppu->oam_addr] = data;
            ppu->oam_addr++;
            break;

        case 5: /* PPUSCROLL (0x2005) */
            if (!ppu->scroll.latch) {
                ppu->scroll.scroll_x = data;
            } else {
                ppu->scroll.scroll_y = data;
            }
            ppu->scroll.latch = !ppu->scroll.latch;
            break;

        case 6: /* PPUADDR (0x2006) */
            if (ppu->addr.hi_ptr) {
                ppu->addr.hi = data;
            } else {
                ppu->addr.lo = data;
                /* Mirror down address above 0x3fff after lo byte write */
                uint16_t addr = get_ppu_addr(ppu);
                if (addr > 0x3fff) {
                    addr &= 0x3fff;
                    ppu->addr.hi = (addr >> 8) & 0xFF;
                    ppu->addr.lo = addr & 0xFF;
                }
            }
            ppu->addr.hi_ptr = !ppu->addr.hi_ptr;
            break;

        case 7: /* PPUDATA (0x2007) */
        {
            uint16_t addr = get_ppu_addr(ppu);

            if (addr <= 0x1fff) {
                /* CHR ROM - attempt to write (ignored) */
                fprintf(stderr, "Attempt to write to CHR ROM at 0x%04X\n", addr);
            } else if (addr >= 0x2000 && addr <= 0x2fff) {
                /* Nametable */
                ppu->vram[mirror_vram_addr(ppu, addr)] = data;
            } else if (addr >= 0x3000 && addr <= 0x3eff) {
                /* Mirror of nametable */
                ppu->vram[mirror_vram_addr(ppu, addr)] = data;
            } else if (addr == 0x3f10 || addr == 0x3f14 || addr == 0x3f18 || addr == 0x3f1c) {
                /* Palette mirror */
                uint16_t mirror_addr = addr - 0x10;
                ppu->palette_table[mirror_addr - 0x3f00] = data;
            } else if (addr >= 0x3f00 && addr <= 0x3fff) {
                /* Palette */
                ppu->palette_table[addr - 0x3f00] = data;
            } else {
                fprintf(stderr, "Unexpected PPU write to 0x%04X\n", addr);
            }

            increment_vram_addr(ppu);
            break;
        }
    }
}

/* PPU read handler */
static uint32_t nes_ppu_read(emu_device_t *dev, uint64_t offset, int size) {
    (void)size;
    nes_ppu_state_t *ppu = (nes_ppu_state_t *)dev->priv;

    switch (offset) {
        case 2: /* PPUSTATUS (0x2002) */
        {
            uint8_t data = ppu->status.bits;
            /* Clear VBLANK flag */
            ppu->status.bits &= ~PPU_STATUS_VBLANK_STARTED;
            /* Reset address and scroll latches */
            ppu->addr.hi_ptr = true;
            ppu->scroll.latch = false;
            return data;
        }

        case 4: /* OAMDATA (0x2004) */
            return ppu->oam_data[ppu->oam_addr];

        case 7: /* PPUDATA (0x2007) */
        {
            uint16_t addr = get_ppu_addr(ppu);

            if (addr <= 0x1fff) {
                /* CHR ROM - buffered read */
                uint8_t result = ppu->internal_data_buf;
                ppu->internal_data_buf = (addr < ppu->chr_rom_size) ? ppu->chr_rom[addr] : 0;
                increment_vram_addr(ppu);
                return result;
            } else if (addr >= 0x2000 && addr <= 0x2fff) {
                /* Nametable - buffered read */
                uint8_t result = ppu->internal_data_buf;
                ppu->internal_data_buf = ppu->vram[mirror_vram_addr(ppu, addr)];
                increment_vram_addr(ppu);
                return result;
            } else if (addr >= 0x3000 && addr <= 0x3eff) {
                /* Mirror of nametable - buffered read */
                uint8_t result = ppu->internal_data_buf;
                ppu->internal_data_buf = ppu->vram[mirror_vram_addr(ppu, addr)];
                increment_vram_addr(ppu);
                return result;
            } else if (addr == 0x3f10 || addr == 0x3f14 || addr == 0x3f18 || addr == 0x3f1c) {
                /* Palette mirror - immediate read */
                uint16_t mirror_addr = addr - 0x10;
                increment_vram_addr(ppu);
                return ppu->palette_table[mirror_addr - 0x3f00];
            } else if (addr >= 0x3f00 && addr <= 0x3fff) {
                /* Palette - immediate read */
                increment_vram_addr(ppu);
                return ppu->palette_table[addr - 0x3f00];
            } else {
                fprintf(stderr, "Unexpected PPU read from 0x%04X\n", addr);
                increment_vram_addr(ppu);
                return 0;
            }
        }
    }

    return 0;
}

/* Create PPU device */
emu_device_t* nes_ppu_create(const uint8_t *chr_rom, size_t chr_rom_size, nes_mirroring_t mirroring) {
    emu_device_t *dev = emu_device_create("nes_ppu");
    if (!dev) return NULL;

    nes_ppu_state_t *ppu = calloc(1, sizeof(nes_ppu_state_t));
    if (!ppu) {
        emu_device_destroy(dev);
        return NULL;
    }

    /* Copy CHR ROM */
    if (chr_rom && chr_rom_size > 0) {
        ppu->chr_rom = malloc(chr_rom_size);
        if (!ppu->chr_rom) {
            free(ppu);
            emu_device_destroy(dev);
            return NULL;
        }
        memcpy(ppu->chr_rom, chr_rom, chr_rom_size);
        ppu->chr_rom_size = chr_rom_size;
    }

    ppu->mirroring = mirroring;
    ppu->addr.hi_ptr = true;  /* First write goes to hi byte */

    /* Set up device callbacks */
    dev->priv = ppu;
    dev->read = nes_ppu_read;
    dev->write = nes_ppu_write;
    dev->tick = NULL;  /* PPU is ticked manually in nes_machine_run */

    return dev;
}

/* Poll NMI interrupt */
bool nes_ppu_poll_nmi(emu_device_t *dev) {
    if (!dev || !dev->priv) return false;

    nes_ppu_state_t *ppu = (nes_ppu_state_t *)dev->priv;
    if (ppu->nmi_interrupt) {
        ppu->nmi_interrupt = false;
        return true;
    }
    return false;
}

/* Get PPU state */
nes_ppu_state_t* nes_ppu_get_state(emu_device_t *dev) {
    if (!dev) return NULL;
    return (nes_ppu_state_t *)dev->priv;
}

/* Control register helpers */
uint16_t nes_ppu_ctrl_nametable_addr(uint8_t ctrl) {
    switch (ctrl & 0x03) {
        case 0: return 0x2000;
        case 1: return 0x2400;
        case 2: return 0x2800;
        case 3: return 0x2C00;
    }
    return 0x2000;
}

uint8_t nes_ppu_ctrl_vram_increment(uint8_t ctrl) {
    return (ctrl & PPU_CTRL_VRAM_ADD_INCREMENT) ? 32 : 1;
}

uint16_t nes_ppu_ctrl_sprite_pattern_addr(uint8_t ctrl) {
    return (ctrl & PPU_CTRL_SPRITE_PATTERN_ADDR) ? 0x1000 : 0x0000;
}

uint16_t nes_ppu_ctrl_background_pattern_addr(uint8_t ctrl) {
    return (ctrl & PPU_CTRL_BACKROUND_PATTERN_ADDR) ? 0x1000 : 0x0000;
}

bool nes_ppu_ctrl_generate_nmi(uint8_t ctrl) {
    return (ctrl & PPU_CTRL_GENERATE_NMI) != 0;
}

/* Mask register helpers */
bool nes_ppu_mask_show_background(uint8_t mask) {
    return (mask & PPU_MASK_SHOW_BACKGROUND) != 0;
}

bool nes_ppu_mask_show_sprites(uint8_t mask) {
    return (mask & PPU_MASK_SHOW_SPRITES) != 0;
}

/* Status register helpers */
bool nes_ppu_status_in_vblank(uint8_t status) {
    return (status & PPU_STATUS_VBLANK_STARTED) != 0;
}

void nes_ppu_tick_once(emu_device_t *ppu_dev) {
    if (!ppu_dev) return;
    nes_ppu_state_t *ppu = nes_ppu_get_state(ppu_dev);
    if (!ppu) return;

    ppu->cycles++;

    if (ppu->cycles >= 341) {
        ppu->cycles -= 341;
        ppu->scanline++;

        /* Check for sprite 0 hit on visible scanlines */
        if (ppu->scanline < 240) {
            uint8_t sprite0_y = ppu->oam_data[0];
            uint8_t sprite0_tile = ppu->oam_data[1];
            if (sprite0_tile != 0 && ppu->scanline >= sprite0_y && ppu->scanline < sprite0_y + 8) {
                ppu->status.bits |= PPU_STATUS_SPRITE_ZERO_HIT;
            }
        }

        /* Scanline 241: Enter VBLANK */
        if (ppu->scanline == 241) {
            ppu->status.bits |= PPU_STATUS_VBLANK_STARTED;
            ppu->status.bits &= ~PPU_STATUS_SPRITE_ZERO_HIT;

            if (nes_ppu_ctrl_generate_nmi(ppu->ctrl.bits)) {
                ppu->nmi_interrupt = true;
            }
        }

        /* Scanline 262: Reset to 0, exit VBLANK */
        if (ppu->scanline >= 262) {
            ppu->scanline = 0;
            ppu->nmi_interrupt = false;
            ppu->status.bits &= ~PPU_STATUS_SPRITE_ZERO_HIT;
            ppu->status.bits &= ~PPU_STATUS_VBLANK_STARTED;
        }
    }
}

/* Batch tick PPU by multiple cycles for better performance */
void nes_ppu_tick_batch(emu_device_t *ppu_dev, uint64_t ppu_cycles) {
    if (!ppu_dev || ppu_cycles == 0) return;
    nes_ppu_state_t *ppu = nes_ppu_get_state(ppu_dev);
    if (!ppu) return;

    ppu->cycles += ppu_cycles;

    /* Process complete scanlines */
    while (ppu->cycles >= 341) {
        ppu->cycles -= 341;
        ppu->scanline++;

        /* Sprite 0 hit detection: set when scanline reaches sprite 0's Y position */
        if (ppu->scanline < 240) {
            uint8_t sprite0_y = ppu->oam_data[0];
            uint8_t sprite0_tile = ppu->oam_data[1];
            if (sprite0_tile != 0 && ppu->scanline >= sprite0_y && ppu->scanline < sprite0_y + 8) {
                ppu->status.bits |= PPU_STATUS_SPRITE_ZERO_HIT;
            }
        }

        /* Scanline 240: End of visible frame, capture snapshot for stable rendering */
        if (ppu->scanline == 240) {
            ppu->frame_scroll_x = ppu->scroll.scroll_x;
            ppu->frame_scroll_y = ppu->scroll.scroll_y;
            ppu->frame_ctrl = ppu->ctrl.bits;
            memcpy(ppu->frame_oam, ppu->oam_data, 256);
        }

        /* Scanline 241: Enter VBLANK, frame is ready to render */
        if (ppu->scanline == 241) {
            ppu->status.bits |= PPU_STATUS_VBLANK_STARTED;
            ppu->status.bits &= ~PPU_STATUS_SPRITE_ZERO_HIT;
            ppu->frame_ready = true;

            if (nes_ppu_ctrl_generate_nmi(ppu->ctrl.bits)) {
                ppu->nmi_interrupt = true;
            }
        }

        /* Scanline 262: Reset to 0, exit VBLANK */
        if (ppu->scanline >= 262) {
            ppu->scanline = 0;
            ppu->nmi_interrupt = false;
            ppu->status.bits &= ~PPU_STATUS_SPRITE_ZERO_HIT;
            ppu->status.bits &= ~PPU_STATUS_VBLANK_STARTED;
        }
    }
}

/* Check if a frame is ready to render, and clear the flag */
bool nes_ppu_check_frame_ready(emu_device_t *dev) {
    if (!dev) return false;
    nes_ppu_state_t *ppu = nes_ppu_get_state(dev);
    if (!ppu) return false;

    bool ready = ppu->frame_ready;
    ppu->frame_ready = false;
    return ready;
}
