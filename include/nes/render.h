#ifndef NES_RENDER_H
#define NES_RENDER_H

#include "nes/ppu.h"
#include "nes/frame.h"

/* Render the current frame from PPU state */
void nes_render_frame(const nes_ppu_state_t *ppu, nes_frame_t *frame);

#endif /* NES_RENDER_H */
