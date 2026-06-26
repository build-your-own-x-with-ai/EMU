#include "nes/cartridge.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* iNES format constants */
static const uint8_t NES_TAG[4] = {0x4E, 0x45, 0x53, 0x1A};  /* "NES" + MS-DOS EOF */
#define PRG_ROM_PAGE_SIZE 16384  /* 16KB */
#define CHR_ROM_PAGE_SIZE 8192   /* 8KB */

nes_cartridge_t* nes_cartridge_create(void) {
    nes_cartridge_t *cart = calloc(1, sizeof(nes_cartridge_t));
    return cart;
}

void nes_cartridge_destroy(nes_cartridge_t *cart) {
    if (!cart) return;

    if (cart->rom.prg_rom) {
        free(cart->rom.prg_rom);
    }
    if (cart->rom.chr_rom) {
        free(cart->rom.chr_rom);
    }
    free(cart);
}

bool nes_cartridge_load_file(nes_cartridge_t *cart, const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) {
        fprintf(stderr, "Failed to open file: %s\n", path);
        return false;
    }

    /* Get file size */
    fseek(file, 0, SEEK_END);
    size_t size = ftell(file);
    fseek(file, 0, SEEK_SET);

    /* Read file into buffer */
    uint8_t *data = malloc(size);
    if (!data) {
        fclose(file);
        return false;
    }

    size_t read = fread(data, 1, size, file);
    fclose(file);

    if (read != size) {
        free(data);
        return false;
    }

    bool result = nes_cartridge_load_data(cart, data, size);
    free(data);
    return result;
}

bool nes_cartridge_load_data(nes_cartridge_t *cart, const uint8_t *data, size_t size) {
    if (!cart || !data) return false;

    /* Check minimum size */
    if (size < 16) {
        fprintf(stderr, "File too small to be iNES format\n");
        return false;
    }

    /* Verify iNES signature */
    if (memcmp(data, NES_TAG, 4) != 0) {
        fprintf(stderr, "File is not in iNES format\n");
        return false;
    }

    /* Parse mapper number */
    uint8_t mapper_lo = (data[6] >> 4) & 0x0F;
    uint8_t mapper_hi = data[7] & 0xF0;
    cart->rom.mapper = mapper_lo | mapper_hi;

    /* Check iNES version (only support 1.0) */
    uint8_t ines_ver = (data[7] >> 2) & 0x03;
    if (ines_ver != 0) {
        fprintf(stderr, "NES2.0 format is not supported\n");
        return false;
    }

    /* Parse mirroring mode */
    bool four_screen = (data[6] & 0b1000) != 0;
    bool vertical_mirroring = (data[6] & 0b1) != 0;

    if (four_screen) {
        cart->rom.mirroring = MIRRORING_FOUR_SCREEN;
    } else if (vertical_mirroring) {
        cart->rom.mirroring = MIRRORING_VERTICAL;
    } else {
        cart->rom.mirroring = MIRRORING_HORIZONTAL;
    }

    /* Calculate ROM sizes */
    size_t prg_rom_size = (size_t)data[4] * PRG_ROM_PAGE_SIZE;
    size_t chr_rom_size = (size_t)data[5] * CHR_ROM_PAGE_SIZE;

    /* Check for trainer */
    bool skip_trainer = (data[6] & 0b100) != 0;

    /* Calculate data offsets */
    size_t prg_rom_start = 16 + (skip_trainer ? 512 : 0);
    size_t chr_rom_start = prg_rom_start + prg_rom_size;

    /* Verify file size */
    if (size < chr_rom_start + chr_rom_size) {
        fprintf(stderr, "File is truncated\n");
        return false;
    }

    /* Free old ROM data if exists */
    if (cart->rom.prg_rom) {
        free(cart->rom.prg_rom);
    }
    if (cart->rom.chr_rom) {
        free(cart->rom.chr_rom);
    }

    /* Allocate and copy PRG ROM */
    cart->rom.prg_rom = malloc(prg_rom_size);
    if (!cart->rom.prg_rom) {
        return false;
    }
    cart->rom.prg_rom_size = prg_rom_size;
    memcpy(cart->rom.prg_rom, data + prg_rom_start, prg_rom_size);

    /* Allocate and copy CHR ROM */
    cart->rom.chr_rom = malloc(chr_rom_size);
    if (!cart->rom.chr_rom) {
        free(cart->rom.prg_rom);
        cart->rom.prg_rom = NULL;
        return false;
    }
    cart->rom.chr_rom_size = chr_rom_size;
    memcpy(cart->rom.chr_rom, data + chr_rom_start, chr_rom_size);

    return true;
}

uint8_t nes_cartridge_read_prg(const nes_cartridge_t *cart, uint16_t addr) {
    if (!cart || !cart->rom.prg_rom) return 0;

    /* PRG ROM mapped at 0x8000-0xFFFF */
    if (addr >= 0x8000) {
        size_t index = addr - 0x8000;

        /* Mirror if 16KB ROM */
        if (cart->rom.prg_rom_size == PRG_ROM_PAGE_SIZE && index >= PRG_ROM_PAGE_SIZE) {
            index = index % PRG_ROM_PAGE_SIZE;
        }

        if (index < cart->rom.prg_rom_size) {
            return cart->rom.prg_rom[index];
        }
    }

    return 0;
}

uint8_t nes_cartridge_read_chr(const nes_cartridge_t *cart, uint16_t addr) {
    if (!cart || !cart->rom.chr_rom) return 0;

    if (addr < cart->rom.chr_rom_size) {
        return cart->rom.chr_rom[addr];
    }

    return 0;
}
