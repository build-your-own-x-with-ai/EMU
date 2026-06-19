#ifndef EMU_MEMORY_H
#define EMU_MEMORY_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct emu_device emu_device_t;

typedef struct {
    uint64_t base;
    uint64_t size;
    uint8_t *data;
    bool writable;
    emu_device_t *device;
} emu_memory_region_t;

typedef struct emu_memory_bus {
    emu_memory_region_t *regions;
    size_t num_regions;
    size_t capacity;
    emu_memory_region_t *last_region;
} emu_memory_bus_t;

emu_memory_bus_t* emu_memory_bus_create(void);
void emu_memory_bus_destroy(emu_memory_bus_t *bus);
int emu_memory_bus_add_region(emu_memory_bus_t *bus, uint64_t base, uint64_t size,
                               uint8_t *data, bool writable, emu_device_t *device);

uint8_t emu_mem_read8(emu_memory_bus_t *bus, uint64_t addr);
void emu_mem_write8(emu_memory_bus_t *bus, uint64_t addr, uint8_t val);

uint16_t emu_mem_read16(emu_memory_bus_t *bus, uint64_t addr);
void emu_mem_write16(emu_memory_bus_t *bus, uint64_t addr, uint16_t val);

uint32_t emu_mem_read32(emu_memory_bus_t *bus, uint64_t addr);
void emu_mem_write32(emu_memory_bus_t *bus, uint64_t addr, uint32_t val);

#endif
