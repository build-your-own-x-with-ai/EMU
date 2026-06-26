#include "nes/render.h"
#include "nes/palette.h"
#include "nes/ppu.h"
#include "nes/frame.h"
#include <string.h>
#include <stdio.h>

/* Rectangle for viewport clipping */
typedef struct {
    int x1, y1, x2, y2;
} rect_t;

/* Get background palette (4 colors) for a tile */
static void get_bg_palette(const nes_ppu_state_t *ppu, const uint8_t *attribute_table,
                           int tile_column, int tile_row, uint8_t palette[4]) {
    int attr_table_idx = (tile_row / 4) * 8 + (tile_column / 4);
    uint8_t attr_byte = attribute_table[attr_table_idx];

    int attr_quad_x = (tile_column % 4) / 2;
    int attr_quad_y = (tile_row % 4) / 2;
    int attr_shift = (attr_quad_y * 2 + attr_quad_x) * 2;
    uint8_t palette_idx = (attr_byte >> attr_shift) & 0x03;

    int palette_start = 1 + palette_idx * 4;
    palette[0] = ppu->palette_table[0];
    palette[1] = ppu->palette_table[palette_start];
    palette[2] = ppu->palette_table[palette_start + 1];
    palette[3] = ppu->palette_table[palette_start + 2];
}

/* Get sprite palette (4 colors) */
static void get_sprite_palette(const nes_ppu_state_t *ppu, uint8_t palette_idx, uint8_t palette[4]) {
    int start = 0x11 + palette_idx * 4;
    palette[0] = 0;  /* Transparent */
    palette[1] = ppu->palette_table[start];
    palette[2] = ppu->palette_table[start + 1];
    palette[3] = ppu->palette_table[start + 2];
}

/* Render a single nametable */
static void render_nametable(const nes_ppu_state_t *ppu, nes_frame_t *frame,
                            const uint8_t *name_table, const rect_t *viewport,
                            int shift_x, int shift_y) {
    uint16_t bank = nes_ppu_ctrl_background_pattern_addr(ppu->frame_ctrl);
    const uint8_t *attribute_table = &name_table[0x3c0];

    /* Iterate through all tiles in the nametable (32×30 = 960 tiles) */
    for (int i = 0; i < 0x3c0; i++) {
        int tile_column = i % 32;
        int tile_row = i / 32;
        uint8_t tile_idx = name_table[i];

        /* Get tile data from CHR ROM */
        if (bank + tile_idx * 16 + 15 >= ppu->chr_rom_size) continue;
        const uint8_t *tile = &ppu->chr_rom[bank + tile_idx * 16];

        /* Get palette for this tile */
        uint8_t palette[4];
        get_bg_palette(ppu, attribute_table, tile_column, tile_row, palette);

        /* Render 8×8 tile */
        for (int y = 0; y <= 7; y++) {
            uint8_t upper = tile[y];
            uint8_t lower = tile[y + 8];

            for (int x = 7; x >= 0; x--) {
                uint8_t value = ((lower & 1) << 1) | (upper & 1);
                upper >>= 1;
                lower >>= 1;

                /* Get color from palette */
                uint8_t color_idx;
                switch (value) {
                    case 0: color_idx = ppu->palette_table[0]; break;
                    case 1: color_idx = palette[1]; break;
                    case 2: color_idx = palette[2]; break;
                    case 3: color_idx = palette[3]; break;
                    default: color_idx = 0; break;
                }

                uint8_t r, g, b;
                nes_palette_get_color(color_idx, &r, &g, &b);

                int pixel_x = tile_column * 8 + x;
                int pixel_y = tile_row * 8 + y;

                /* Check viewport bounds */
                if (pixel_x >= viewport->x1 && pixel_x < viewport->x2 &&
                    pixel_y >= viewport->y1 && pixel_y < viewport->y2) {
                    nes_frame_set_pixel(frame, shift_x + pixel_x, shift_y + pixel_y, r, g, b);
                }
            }
        }
    }
}

/* Render sprites from OAM snapshot */
static void render_sprites(const nes_ppu_state_t *ppu, nes_frame_t *frame) {
    uint16_t bank = nes_ppu_ctrl_sprite_pattern_addr(ppu->frame_ctrl);
    const uint8_t *oam = ppu->frame_oam;

    /* Render sprites in reverse order (priority) */
    for (int i = 252; i >= 0; i -= 4) {
        uint8_t tile_y = oam[i];
        uint8_t tile_idx = oam[i + 1];
        uint8_t attributes = oam[i + 2];
        uint8_t tile_x = oam[i + 3];

        bool flip_vertical = (attributes & 0x80) != 0;
        bool flip_horizontal = (attributes & 0x40) != 0;
        uint8_t palette_idx = attributes & 0x03;

        /* Get sprite palette */
        uint8_t palette[4];
        get_sprite_palette(ppu, palette_idx, palette);

        /* Get tile data */
        if (bank + tile_idx * 16 + 15 >= ppu->chr_rom_size) continue;
        const uint8_t *tile = &ppu->chr_rom[bank + tile_idx * 16];

        /* Render 8×8 sprite */
        for (int y = 0; y <= 7; y++) {
            uint8_t upper = tile[y];
            uint8_t lower = tile[y + 8];

            for (int x = 7; x >= 0; x--) {
                uint8_t value = ((lower & 1) << 1) | (upper & 1);
                upper >>= 1;
                lower >>= 1;

                /* Skip transparent pixels */
                if (value == 0) continue;

                /* Get color from palette */
                uint8_t color_idx;
                switch (value) {
                    case 1: color_idx = palette[1]; break;
                    case 2: color_idx = palette[2]; break;
                    case 3: color_idx = palette[3]; break;
                    default: continue;
                }

                uint8_t r, g, b;
                nes_palette_get_color(color_idx, &r, &g, &b);

                /* Apply flipping */
                int px, py;
                if (!flip_horizontal && !flip_vertical) {
                    px = tile_x + x;
                    py = tile_y + y;
                } else if (flip_horizontal && !flip_vertical) {
                    px = tile_x + 7 - x;
                    py = tile_y + y;
                } else if (!flip_horizontal && flip_vertical) {
                    px = tile_x + x;
                    py = tile_y + 7 - y;
                } else {
                    px = tile_x + 7 - x;
                    py = tile_y + 7 - y;
                }

                /* Draw pixel if in bounds */
                if (px >= 0 && px < 256 && py >= 0 && py < 240) {
                    nes_frame_set_pixel(frame, px, py, r, g, b);
                }
            }
        }
    }
}

void nes_render_frame(const nes_ppu_state_t *ppu, nes_frame_t *frame) {
    if (!ppu || !frame) return;

    nes_frame_clear(frame);

    int scroll_x = ppu->frame_scroll_x;
    int scroll_y = ppu->frame_scroll_y;

    const uint8_t *main_nametable;
    const uint8_t *second_nametable;

    uint16_t nt_addr = nes_ppu_ctrl_nametable_addr(ppu->frame_ctrl);

    if ((ppu->mirroring == MIRRORING_VERTICAL && (nt_addr == 0x2000 || nt_addr == 0x2800)) ||
        (ppu->mirroring == MIRRORING_HORIZONTAL && (nt_addr == 0x2000 || nt_addr == 0x2400))) {
        main_nametable = &ppu->vram[0];
        second_nametable = &ppu->vram[0x400];
    } else {
        main_nametable = &ppu->vram[0x400];
        second_nametable = &ppu->vram[0];
    }

    rect_t viewport = {scroll_x, scroll_y, 256, 240};
    render_nametable(ppu, frame, main_nametable, &viewport, -scroll_x, -scroll_y);

    if (scroll_x > 0) {
        rect_t viewport2 = {0, 0, scroll_x, 240};
        render_nametable(ppu, frame, second_nametable, &viewport2, 256 - scroll_x, 0);
    } else if (scroll_y > 0) {
        rect_t viewport2 = {0, 0, 256, scroll_y};
        render_nametable(ppu, frame, second_nametable, &viewport2, 0, 240 - scroll_y);
    }

    render_sprites(ppu, frame);
}
