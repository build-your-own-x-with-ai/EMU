#include "nes/bus.h"
#include "nes/cartridge.h"
#include "nes/ppu.h"
#include "nes/joypad.h"
#include <stdio.h>
#include <stdlib.h>

/* Simple demo that loads a NES ROM and runs it */

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <rom_file.nes>\n", argv[0]);
        return 1;
    }

    const char *rom_path = argv[1];

    printf("=== NES Emulator Demo ===\n");
    printf("Loading ROM: %s\n\n", rom_path);

    /* Create NES machine */
    nes_machine_t *nes = nes_machine_create();
    if (!nes) {
        fprintf(stderr, "Failed to create NES machine\n");
        return 1;
    }

    /* Load cartridge */
    if (!nes_machine_load_cartridge(nes, rom_path)) {
        fprintf(stderr, "Failed to load cartridge\n");
        nes_machine_destroy(nes);
        return 1;
    }

    printf("\nStarting execution...\n");

    /* Run for a number of frames (60 fps, ~29780 cycles per frame) */
    const int num_frames = 10;
    const uint64_t cycles_per_frame = 29780;

    for (int frame = 0; frame < num_frames; frame++) {
        printf("Frame %d...\n", frame + 1);

        /* Run one frame */
        nes_machine_run(nes, cycles_per_frame);

        /* Check PPU state */
        emu_device_t *ppu_dev = nes_machine_get_ppu(nes);
        if (ppu_dev) {
            nes_ppu_state_t *ppu = nes_ppu_get_state(ppu_dev);
            if (ppu) {
                printf("  Scanline: %d, Cycles: %zu\n", ppu->scanline, ppu->cycles);
                printf("  VBLANK: %s\n",
                       nes_ppu_status_in_vblank(ppu->status.bits) ? "Yes" : "No");
            }
        }
    }

    printf("\nExecution completed\n");
    printf("Total cycles: %llu\n", (unsigned long long)nes->machine->total_cycles);

    /* Cleanup */
    nes_machine_destroy(nes);

    return 0;
}
