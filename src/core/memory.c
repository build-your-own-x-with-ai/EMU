#include "emu/memory.h"
#include <stdlib.h>
#include <string.h>

emu_memory_bus_t* emu_memory_bus_create(void) {
    emu_memory_bus_t *bus = malloc(sizeof(emu_memory_bus_t));
    if (!bus) {
        return NULL;
    }

    bus->regions = NULL;
    bus->num_regions = 0;
    bus->capacity = 0;

    return bus;
}

void emu_memory_bus_destroy(emu_memory_bus_t *bus) {
    if (!bus) {
        return;
    }

    free(bus->regions);
    free(bus);
}

int emu_memory_bus_add_region(emu_memory_bus_t *bus, uint64_t base, uint64_t size,
                               uint8_t *data, bool writable, emu_device_t *device) {
    if (!bus) {
        return -1;
    }

    if (bus->num_regions >= bus->capacity) {
        size_t new_capacity = bus->capacity == 0 ? 4 : bus->capacity * 2;
        emu_memory_region_t *new_regions = realloc(bus->regions,
                                                    new_capacity * sizeof(emu_memory_region_t));
        if (!new_regions) {
            return -1;
        }
        bus->regions = new_regions;
        bus->capacity = new_capacity;
    }

    emu_memory_region_t *region = &bus->regions[bus->num_regions];
    region->base = base;
    region->size = size;
    region->data = data;
    region->writable = writable;
    region->device = device;

    bus->num_regions++;

    return 0;
}

static emu_memory_region_t* find_region(emu_memory_bus_t *bus, uint64_t addr) {
    if (!bus) {
        return NULL;
    }

    for (size_t i = 0; i < bus->num_regions; i++) {
        emu_memory_region_t *region = &bus->regions[i];
        if (addr >= region->base && addr < region->base + region->size) {
            return region;
        }
    }

    return NULL;
}

uint8_t emu_mem_read8(emu_memory_bus_t *bus, uint64_t addr) {
    emu_memory_region_t *region = find_region(bus, addr);
    if (!region) {
        return 0xFF;
    }

    if (region->device) {
        /* Device MMIO not yet implemented - will be added in commit 7 */
        return 0xFF;
    }

    uint64_t offset = addr - region->base;
    return region->data[offset];
}

void emu_mem_write8(emu_memory_bus_t *bus, uint64_t addr, uint8_t val) {
    emu_memory_region_t *region = find_region(bus, addr);
    if (!region) {
        return;
    }

    if (region->device) {
        /* Device MMIO not yet implemented - will be added in commit 7 */
        return;
    }

    if (!region->writable) {
        return;
    }

    uint64_t offset = addr - region->base;
    region->data[offset] = val;
}
