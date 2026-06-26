#include "nes/joypad.h"
#include "emu/device.h"
#include <stdlib.h>
#include <string.h>

/* Joypad write handler (register 0x4016) */
static void nes_joypad_write(emu_device_t *dev, uint64_t offset, uint32_t value, int size) {
    (void)offset;
    (void)size;

    nes_joypad_state_t *joypad = (nes_joypad_state_t *)dev->priv;

    /* Write to strobe bit */
    joypad->strobe = (value & 1) == 1;

    /* Reset button index when strobe is set */
    if (joypad->strobe) {
        joypad->button_index = 0;
    }
}

/* Joypad read handler (register 0x4016) */
static uint32_t nes_joypad_read(emu_device_t *dev, uint64_t offset, int size) {
    (void)offset;
    (void)size;

    nes_joypad_state_t *joypad = (nes_joypad_state_t *)dev->priv;

    /* Return 1 (with open bus bits set) if we've read all 8 buttons */
    if (joypad->button_index > 7) {
        return 0x41;  /* Bit 0 = 1, bit 6 = 1 (open bus) */
    }

    /* Read current button state */
    uint8_t response = (joypad->button_status >> joypad->button_index) & 1;

    /* Set open bus bits (bits 1-7 typically return 1 on real NES) */
    response |= 0x40;  /* Bit 6 is usually set on Famicom/NES */

    /* Increment index unless in strobe mode */
    if (!joypad->strobe && joypad->button_index <= 7) {
        joypad->button_index++;
    }

    return response;
}
emu_device_t* nes_joypad_create(void) {
    emu_device_t *dev = emu_device_create("nes_joypad");
    if (!dev) return NULL;

    nes_joypad_state_t *joypad = calloc(1, sizeof(nes_joypad_state_t));
    if (!joypad) {
        emu_device_destroy(dev);
        return NULL;
    }

    /* Initialize state */
    joypad->strobe = false;
    joypad->button_index = 0;
    joypad->button_status = 0;

    /* Set up device callbacks */
    dev->priv = joypad;
    dev->read = nes_joypad_read;
    dev->write = nes_joypad_write;
    dev->tick = NULL;  /* Joypad doesn't need tick */

    return dev;
}

void nes_joypad_set_button(emu_device_t *dev, nes_joypad_button_t button, bool pressed) {
    if (!dev || !dev->priv) return;

    nes_joypad_state_t *joypad = (nes_joypad_state_t *)dev->priv;

    if (pressed) {
        joypad->button_status |= button;
    } else {
        joypad->button_status &= ~button;
    }
}
