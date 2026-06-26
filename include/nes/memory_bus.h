#ifndef NES_MEMORY_BUS_H
#define NES_MEMORY_BUS_H

#include "emu/memory.h"
#include "nes/bus.h"

/* Setup NES-specific memory bus for a machine */
void nes_setup_memory_bus(nes_machine_t *nes);

#endif /* NES_MEMORY_BUS_H */
