#ifndef NES_CARTRIDGE_H
#define NES_CARTRIDGE_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* NES screen mirroring modes */
typedef enum {
    MIRRORING_VERTICAL,
    MIRRORING_HORIZONTAL,
    MIRRORING_FOUR_SCREEN,
} nes_mirroring_t;

/* NES ROM structure */
typedef struct {
    uint8_t *prg_rom;           /* Program ROM data */
    size_t prg_rom_size;        /* PRG ROM size in bytes */
    uint8_t *chr_rom;           /* Character ROM data */
    size_t chr_rom_size;        /* CHR ROM size in bytes */
    uint8_t mapper;             /* Mapper number */
    nes_mirroring_t mirroring;  /* Screen mirroring mode */
} nes_rom_t;

/* NES cartridge */
typedef struct {
    nes_rom_t rom;
} nes_cartridge_t;

/* Create a new cartridge */
nes_cartridge_t* nes_cartridge_create(void);

/* Destroy cartridge and free memory */
void nes_cartridge_destroy(nes_cartridge_t *cart);

/* Load ROM from file (iNES format) */
bool nes_cartridge_load_file(nes_cartridge_t *cart, const char *path);

/* Load ROM from memory buffer (iNES format) */
bool nes_cartridge_load_data(nes_cartridge_t *cart, const uint8_t *data, size_t size);

/* Read from PRG ROM */
uint8_t nes_cartridge_read_prg(const nes_cartridge_t *cart, uint16_t addr);

/* Read from CHR ROM */
uint8_t nes_cartridge_read_chr(const nes_cartridge_t *cart, uint16_t addr);

#endif /* NES_CARTRIDGE_H */
