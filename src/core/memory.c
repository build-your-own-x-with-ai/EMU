#include "emu/memory.h"
#include "emu/device.h"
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
    bus->last_region = NULL;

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

    /* Fast path: check last accessed region */
    if (bus->last_region) {
        if (addr >= bus->last_region->base &&
            addr < bus->last_region->base + bus->last_region->size) {
            return bus->last_region;
        }
    }

    /* Slow path: linear search */
    for (size_t i = 0; i < bus->num_regions; i++) {
        emu_memory_region_t *region = &bus->regions[i];
        if (addr >= region->base && addr < region->base + region->size) {
            bus->last_region = region;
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

    if (region->device && region->device->read) {
        return (uint8_t)region->device->read(region->device, addr - region->base, 1);
    }

    uint64_t offset = addr - region->base;
    return region->data[offset];
}

void emu_mem_write8(emu_memory_bus_t *bus, uint64_t addr, uint8_t val) {
    emu_memory_region_t *region = find_region(bus, addr);
    if (!region) {
        return;
    }

    if (region->device && region->device->write) {
        region->device->write(region->device, addr - region->base, val, 1);
        return;
    }

    if (!region->writable) {
        return;
    }

    uint64_t offset = addr - region->base;
    region->data[offset] = val;
}

uint16_t emu_mem_read16(emu_memory_bus_t *bus, uint64_t addr) {
    uint8_t lo = emu_mem_read8(bus, addr);
    uint8_t hi = emu_mem_read8(bus, addr + 1);
    return (uint16_t)lo | ((uint16_t)hi << 8);
}

void emu_mem_write16(emu_memory_bus_t *bus, uint64_t addr, uint16_t val) {
    emu_mem_write8(bus, addr, (uint8_t)(val & 0xFF));
    emu_mem_write8(bus, addr + 1, (uint8_t)((val >> 8) & 0xFF));
}

uint32_t emu_mem_read32(emu_memory_bus_t *bus, uint64_t addr) {
    emu_memory_region_t *region = find_region(bus, addr);
    if (!region) {
        return 0xFFFFFFFF;
    }

    /* If it's a device, do a single 32-bit read */
    if (region->device && region->device->read) {
        return region->device->read(region->device, addr - region->base, 4);
    }

    /* For memory, read 4 bytes */
    uint64_t offset = addr - region->base;
    uint8_t b0 = region->data[offset];
    uint8_t b1 = region->data[offset + 1];
    uint8_t b2 = region->data[offset + 2];
    uint8_t b3 = region->data[offset + 3];
    return (uint32_t)b0 | ((uint32_t)b1 << 8) |
           ((uint32_t)b2 << 16) | ((uint32_t)b3 << 24);
}

void emu_mem_write32(emu_memory_bus_t *bus, uint64_t addr, uint32_t val) {
    emu_memory_region_t *region = find_region(bus, addr);
    if (!region) {
        return;
    }

    /* If it's a device, do a single 32-bit write */
    if (region->device && region->device->write) {
        region->device->write(region->device, addr - region->base, val, 4);
        return;
    }

    /* For memory, write 4 bytes */
    if (!region->writable) {
        return;
    }

    uint64_t offset = addr - region->base;
    region->data[offset] = (uint8_t)(val & 0xFF);
    region->data[offset + 1] = (uint8_t)((val >> 8) & 0xFF);
    region->data[offset + 2] = (uint8_t)((val >> 16) & 0xFF);
    region->data[offset + 3] = (uint8_t)((val >> 24) & 0xFF);
}
