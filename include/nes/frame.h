#ifndef NES_FRAME_H
#define NES_FRAME_H

#include <stdint.h>
#include <stdbool.h>

#define NES_SCREEN_WIDTH  256
#define NES_SCREEN_HEIGHT 240

/* NES frame buffer - 256×240 RGB pixels */
typedef struct {
    uint8_t data[NES_SCREEN_WIDTH * NES_SCREEN_HEIGHT * 3];  /* RGB format */
} nes_frame_t;

/* Create a new frame buffer */
nes_frame_t* nes_frame_create(void);

/* Destroy frame buffer */
void nes_frame_destroy(nes_frame_t *frame);

/* Clear frame to black */
void nes_frame_clear(nes_frame_t *frame);

/* Set a pixel at (x, y) with RGB color */
void nes_frame_set_pixel(nes_frame_t *frame, int x, int y, uint8_t r, uint8_t g, uint8_t b);

/* Get pixel data pointer (for SDL rendering) */
const uint8_t* nes_frame_get_data(const nes_frame_t *frame);

#endif /* NES_FRAME_H */
