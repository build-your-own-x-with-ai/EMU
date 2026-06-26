#include "nes/bus.h"
#include "nes/cartridge.h"
#include "nes/ppu.h"
#include "nes/joypad.h"
#include "nes/frame.h"
#include "nes/render.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

#define WINDOW_SCALE 3
#define WINDOW_WIDTH (256 * WINDOW_SCALE)
#define WINDOW_HEIGHT (240 * WINDOW_SCALE)

/* Map SDL keyboard to NES joypad */
static void handle_input(SDL_Event *event, emu_device_t *joypad) {
    bool pressed = (event->type == SDL_KEYDOWN);
    static int debug_count = 0;

    switch (event->key.keysym.sym) {
        case SDLK_w:
        case SDLK_UP:
            if (debug_count < 10) printf("Key UP: %d\n", pressed);
            nes_joypad_set_button(joypad, JOYPAD_BUTTON_UP, pressed);
            break;
        case SDLK_s:
        case SDLK_DOWN:
            if (debug_count < 10) printf("Key DOWN: %d\n", pressed);
            nes_joypad_set_button(joypad, JOYPAD_BUTTON_DOWN, pressed);
            break;
        case SDLK_a:
        case SDLK_LEFT:
            if (debug_count < 10) printf("Key LEFT: %d\n", pressed);
            nes_joypad_set_button(joypad, JOYPAD_BUTTON_LEFT, pressed);
            break;
        case SDLK_d:
        case SDLK_RIGHT:
            if (debug_count < 10) printf("Key RIGHT: %d\n", pressed);
            nes_joypad_set_button(joypad, JOYPAD_BUTTON_RIGHT, pressed);
            break;
        case SDLK_RETURN:
            if (debug_count < 10) printf("Key START: %d\n", pressed);
            nes_joypad_set_button(joypad, JOYPAD_BUTTON_START, pressed);
            debug_count++;
            break;
        case SDLK_SPACE:
            if (debug_count < 10) printf("Key SELECT: %d\n", pressed);
            nes_joypad_set_button(joypad, JOYPAD_BUTTON_SELECT, pressed);
            debug_count++;
            break;
        case SDLK_j:
        case SDLK_z:
            nes_joypad_set_button(joypad, JOYPAD_BUTTON_B, pressed);
            break;
        case SDLK_k:
        case SDLK_x:
            nes_joypad_set_button(joypad, JOYPAD_BUTTON_A, pressed);
            break;
    }
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <rom_file.nes>\n", argv[0]);
        return 1;
    }

    const char *rom_path = argv[1];

    printf("=== NES Emulator with SDL2 ===\n");
    printf("Loading ROM: %s\n\n", rom_path);

    /* Initialize SDL */
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL initialization failed: %s\n", SDL_GetError());
        return 1;
    }

    /* Create window */
    SDL_Window *window = SDL_CreateWindow(
        "NES Emulator",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        WINDOW_WIDTH,
        WINDOW_HEIGHT,
        SDL_WINDOW_SHOWN
    );

    if (!window) {
        fprintf(stderr, "Window creation failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    /* Create renderer */
    SDL_Renderer *renderer = SDL_CreateRenderer(window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    if (!renderer) {
        fprintf(stderr, "Renderer creation failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    /* Create texture for NES screen */
    SDL_Texture *texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_RGB24,
        SDL_TEXTUREACCESS_STREAMING,
        256, 240
    );

    if (!texture) {
        fprintf(stderr, "Texture creation failed: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    /* Create NES machine */
    nes_machine_t *nes = nes_machine_create();
    if (!nes) {
        fprintf(stderr, "Failed to create NES machine\n");
        SDL_DestroyTexture(texture);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    /* Load cartridge */
    if (!nes_machine_load_cartridge(nes, rom_path)) {
        fprintf(stderr, "Failed to load cartridge\n");
        nes_machine_destroy(nes);
        SDL_DestroyTexture(texture);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    /* Create frame buffer */
    nes_frame_t *frame = nes_frame_create();
    if (!frame) {
        fprintf(stderr, "Failed to create frame buffer\n");
        nes_machine_destroy(nes);
        SDL_DestroyTexture(texture);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    printf("\nControls:\n");
    printf("  Arrow Keys / WASD - D-Pad\n");
    printf("  Z / J - B Button\n");
    printf("  X / K - A Button\n");
    printf("  Enter - Start\n");
    printf("  Space - Select\n");
    printf("  ESC - Quit\n\n");

    printf("Starting emulation...\n");

    /* Main loop */
    bool running = true;
    nes->machine->running = true;
    const uint64_t cycles_per_frame = 29780;  /* ~60 fps */

    uint32_t last_frame_time = SDL_GetTicks();
    uint32_t fps_start_time = SDL_GetTicks();
    int frame_count = 0;

    while (running) {
        /* Handle events */
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_QUIT:
                    running = false;
                    break;

                case SDL_KEYDOWN:
                case SDL_KEYUP:
                    if (event.key.keysym.sym == SDLK_ESCAPE) {
                        running = false;
                    } else {
                        handle_input(&event, nes_machine_get_joypad(nes));
                    }
                    break;
            }
        }

        /* Run one frame worth of cycles */
        nes_machine_run(nes, cycles_per_frame);

        /* Render frame */
        emu_device_t *ppu_dev = nes_machine_get_ppu(nes);
        if (ppu_dev) {
            nes_ppu_state_t *ppu = nes_ppu_get_state(ppu_dev);
            if (ppu) {
                nes_render_frame(ppu, frame);

                /* Update SDL texture */
                SDL_UpdateTexture(texture, NULL, nes_frame_get_data(frame), 256 * 3);

                /* Render to screen */
                SDL_RenderClear(renderer);
                SDL_RenderCopy(renderer, texture, NULL, NULL);
                SDL_RenderPresent(renderer);
            }
        }

        /* Throttle to ~60 FPS */
        frame_count++;

        uint32_t frame_time = SDL_GetTicks() - last_frame_time;
        if (frame_time < 16) {
            SDL_Delay(16 - frame_time);
        }
        last_frame_time = SDL_GetTicks();

        /* Print FPS every second */
        if (frame_count % 60 == 0) {
            uint32_t elapsed = SDL_GetTicks() - fps_start_time;
            if (elapsed > 0) {
                float fps = (60 * 1000.0f) / elapsed;
                printf("FPS: %.1f\n", fps);
            }
            fps_start_time = SDL_GetTicks();
        }
    }

    /* Cleanup */
    printf("\nShutting down...\n");
    nes_frame_destroy(frame);
    nes_machine_destroy(nes);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
