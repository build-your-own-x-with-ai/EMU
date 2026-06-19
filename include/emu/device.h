#ifndef EMU_DEVICE_H
#define EMU_DEVICE_H

#include <stdint.h>

typedef struct emu_device {
    const char *name;

    /* MMIO callbacks */
    uint32_t (*read)(struct emu_device *dev, uint64_t offset, int size);
    void (*write)(struct emu_device *dev, uint64_t offset, uint32_t value, int size);

    /* Tick callback for devices needing periodic updates */
    void (*tick)(struct emu_device *dev, uint32_t cycles);

    /* Device-specific state */
    void *priv;
} emu_device_t;

emu_device_t* emu_device_create(const char *name);
void emu_device_destroy(emu_device_t *dev);

#endif
