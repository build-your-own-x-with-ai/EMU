#ifndef NES_BUS_H
#define NES_BUS_H

#include "emu/machine.h"
#include "nes/cartridge.h"
#include "nes/ppu.h"
#include "nes/joypad.h"
#include <stdint.h>
#include <stdbool.h>

/* NES machine */
typedef struct {
    emu_machine_t *machine;     /* Base machine */
    nes_cartridge_t *cartridge; /* Cartridge */
    emu_device_t *ppu;          /* PPU device */
    emu_device_t *joypad1;      /* Joypad 1 */
    uint8_t cpu_ram[2048];      /* 2KB CPU RAM */
} nes_machine_t;

/* Create a NES machine */
nes_machine_t* nes_machine_create(void);

/* Destroy NES machine */
void nes_machine_destroy(nes_machine_t *nes);

/* Load cartridge into NES */
bool nes_machine_load_cartridge(nes_machine_t *nes, const char *rom_path);

/* Reset NES */
void nes_machine_reset(nes_machine_t *nes);

/* Run NES for specified number of CPU cycles */
void nes_machine_run(nes_machine_t *nes, uint64_t cycles);

/* Check and handle NMI interrupt */
void nes_machine_check_nmi(nes_machine_t *nes);

/* Get joypad device for input */
emu_device_t* nes_machine_get_joypad(nes_machine_t *nes);

/* Get PPU device for rendering */
emu_device_t* nes_machine_get_ppu(nes_machine_t *nes);

#endif /* NES_BUS_H */
