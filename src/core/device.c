#include "emu/device.h"
#include <stdlib.h>
#include <string.h>

emu_device_t* emu_device_create(const char *name) {
    emu_device_t *dev = malloc(sizeof(emu_device_t));
    if (!dev) {
        return NULL;
    }

    dev->name = name;
    dev->read = NULL;
    dev->write = NULL;
    dev->tick = NULL;
    dev->priv = NULL;

    return dev;
}

void emu_device_destroy(emu_device_t *dev) {
    if (!dev) {
        return;
    }

    /* Note: priv is managed by device implementation */
    free(dev);
}
