#ifndef NES_PALETTE_H
#define NES_PALETTE_H

#include <stdint.h>

/* NES system palette - 64 colors in RGB format */
extern const uint8_t NES_PALETTE[64][3];

/* Convert NES palette index (0-63) to RGB */
void nes_palette_get_color(uint8_t index, uint8_t *r, uint8_t *g, uint8_t *b);

#endif /* NES_PALETTE_H */
