#include "nes/frame.h"
#include <stdlib.h>
#include <string.h>

nes_frame_t* nes_frame_create(void) {
    nes_frame_t *frame = malloc(sizeof(nes_frame_t));
    if (frame) {
        nes_frame_clear(frame);
    }
    return frame;
}

void nes_frame_destroy(nes_frame_t *frame) {
    free(frame);
}

void nes_frame_clear(nes_frame_t *frame) {
    if (frame) {
        memset(frame->data, 0, sizeof(frame->data));
    }
}

void nes_frame_set_pixel(nes_frame_t *frame, int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    if (!frame) return;

    /* Bounds check */
    if (x < 0 || x >= NES_SCREEN_WIDTH || y < 0 || y >= NES_SCREEN_HEIGHT) {
        return;
    }

    int index = (y * NES_SCREEN_WIDTH + x) * 3;
    frame->data[index + 0] = r;
    frame->data[index + 1] = g;
    frame->data[index + 2] = b;
}

const uint8_t* nes_frame_get_data(const nes_frame_t *frame) {
    return frame ? frame->data : NULL;
}
