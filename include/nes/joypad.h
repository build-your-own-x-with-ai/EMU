#ifndef NES_JOYPAD_H
#define NES_JOYPAD_H

#include "emu/device.h"
#include <stdint.h>
#include <stdbool.h>

/* NES joypad button definitions */
typedef enum {
    JOYPAD_BUTTON_A      = 0x01,
    JOYPAD_BUTTON_B      = 0x02,
    JOYPAD_BUTTON_SELECT = 0x04,
    JOYPAD_BUTTON_START  = 0x08,
    JOYPAD_BUTTON_UP     = 0x10,
    JOYPAD_BUTTON_DOWN   = 0x20,
    JOYPAD_BUTTON_LEFT   = 0x40,
    JOYPAD_BUTTON_RIGHT  = 0x80,
} nes_joypad_button_t;

/* NES joypad state */
typedef struct {
    bool strobe;            /* Strobe mode */
    uint8_t button_index;   /* Current button being read (0-7) */
    uint8_t button_status;  /* Button press status bitmask */
} nes_joypad_state_t;

/* Create a NES joypad device */
emu_device_t* nes_joypad_create(void);

/* Set button pressed state */
void nes_joypad_set_button(emu_device_t *dev, nes_joypad_button_t button, bool pressed);

#endif /* NES_JOYPAD_H */
