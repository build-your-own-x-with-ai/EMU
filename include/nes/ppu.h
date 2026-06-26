#ifndef NES_PPU_H
#define NES_PPU_H

#include "emu/device.h"
#include "nes/cartridge.h"
#include <stdint.h>
#include <stdbool.h>

/* PPU Control Register (0x2000) */
typedef struct {
    uint8_t bits;
} nes_ppu_ctrl_t;

/* PPU Mask Register (0x2001) */
typedef struct {
    uint8_t bits;
} nes_ppu_mask_t;

/* PPU Status Register (0x2002) */
typedef struct {
    uint8_t bits;
} nes_ppu_status_t;

/* PPU Address Register (0x2006) */
typedef struct {
    uint8_t hi;
    uint8_t lo;
    bool hi_ptr;  /* true = next write goes to hi, false = lo */
} nes_ppu_addr_t;

/* PPU Scroll Register (0x2005) */
typedef struct {
    uint8_t scroll_x;
    uint8_t scroll_y;
    bool latch;  /* false = x, true = y */
} nes_ppu_scroll_t;

/* PPU state */
typedef struct {
    /* CHR ROM and mirroring */
    uint8_t *chr_rom;
    size_t chr_rom_size;
    nes_mirroring_t mirroring;

    /* Registers */
    nes_ppu_ctrl_t ctrl;
    nes_ppu_mask_t mask;
    nes_ppu_status_t status;
    nes_ppu_addr_t addr;
    nes_ppu_scroll_t scroll;

    /* Memory */
    uint8_t vram[2048];         /* 2KB VRAM (nametables) */
    uint8_t oam_data[256];      /* Object Attribute Memory (sprites) */
    uint8_t palette_table[32];  /* Palette RAM */

    /* State */
    uint8_t oam_addr;           /* OAM address register */
    uint8_t internal_data_buf;  /* Internal read buffer */
    uint16_t scanline;          /* Current scanline (0-261) */
    size_t cycles;              /* Cycles within current scanline */
    bool nmi_interrupt;         /* NMI interrupt pending */
    bool frame_ready;           /* Frame is ready to render (set at VBLANK start) */

    /* Frame snapshot (captured at scanline 240 for stable rendering) */
    uint8_t frame_scroll_x;
    uint8_t frame_scroll_y;
    uint8_t frame_ctrl;         /* Ctrl register snapshot */
    uint8_t frame_oam[256];     /* OAM snapshot */
} nes_ppu_state_t;

/* Control register bit masks */
#define PPU_CTRL_NAMETABLE1             0x01
#define PPU_CTRL_NAMETABLE2             0x02
#define PPU_CTRL_VRAM_ADD_INCREMENT     0x04
#define PPU_CTRL_SPRITE_PATTERN_ADDR    0x08
#define PPU_CTRL_BACKROUND_PATTERN_ADDR 0x10
#define PPU_CTRL_SPRITE_SIZE            0x20
#define PPU_CTRL_MASTER_SLAVE_SELECT    0x40
#define PPU_CTRL_GENERATE_NMI           0x80

/* Mask register bit masks */
#define PPU_MASK_GREYSCALE              0x01
#define PPU_MASK_LEFTMOST_8PXL_BG       0x02
#define PPU_MASK_LEFTMOST_8PXL_SPRITE   0x04
#define PPU_MASK_SHOW_BACKGROUND        0x08
#define PPU_MASK_SHOW_SPRITES           0x10
#define PPU_MASK_EMPHASISE_RED          0x20
#define PPU_MASK_EMPHASISE_GREEN        0x40
#define PPU_MASK_EMPHASISE_BLUE         0x80

/* Status register bit masks */
#define PPU_STATUS_SPRITE_OVERFLOW      0x20
#define PPU_STATUS_SPRITE_ZERO_HIT      0x40
#define PPU_STATUS_VBLANK_STARTED       0x80

/* Create a NES PPU device */
emu_device_t* nes_ppu_create(const uint8_t *chr_rom, size_t chr_rom_size, nes_mirroring_t mirroring);

/* Poll and clear NMI interrupt status */
bool nes_ppu_poll_nmi(emu_device_t *dev);

/* Get PPU state for rendering */
nes_ppu_state_t* nes_ppu_get_state(emu_device_t *dev);

/* Helper functions for control register */
uint16_t nes_ppu_ctrl_nametable_addr(uint8_t ctrl);
uint8_t nes_ppu_ctrl_vram_increment(uint8_t ctrl);
uint16_t nes_ppu_ctrl_sprite_pattern_addr(uint8_t ctrl);
uint16_t nes_ppu_ctrl_background_pattern_addr(uint8_t ctrl);
bool nes_ppu_ctrl_generate_nmi(uint8_t ctrl);

/* Helper functions for mask register */
bool nes_ppu_mask_show_background(uint8_t mask);
bool nes_ppu_mask_show_sprites(uint8_t mask);

/* Helper functions for status register */
bool nes_ppu_status_in_vblank(uint8_t status);

/* Tick PPU by one PPU cycle (for manual ticking in NES bus) */
void nes_ppu_tick_once(emu_device_t *ppu);

/* Batch tick PPU by multiple cycles (for performance) */
void nes_ppu_tick_batch(emu_device_t *ppu, uint64_t ppu_cycles);

/* Check if a frame is ready to render, and clear the flag */
bool nes_ppu_check_frame_ready(emu_device_t *dev);

#endif /* NES_PPU_H */
