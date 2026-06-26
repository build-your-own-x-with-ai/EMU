# NES Emulator Demo

This demo loads a NES ROM file (iNES format) and executes it for a few frames.

## Building

From the project root:

```bash
mkdir -p build && cd build
cmake ..
make nes_demo
```

## Running

```bash
./targets/nes-demo/nes_demo path/to/rom.nes
```

## What it does

1. Loads the NES ROM (iNES format)
2. Initializes the NES machine with:
   - MOS 6502 CPU
   - PPU (Picture Processing Unit)
   - Cartridge (PRG ROM and CHR ROM)
   - Joypad input
3. Runs the emulator for 10 frames (about 1/6 second)
4. Displays PPU state information

## Supported Features

- iNES format ROM loading
- MOS 6502 CPU emulation
- PPU register access
- NMI interrupt handling
- Joypad input (device ready, not connected to keyboard yet)
- Vertical/Horizontal/Four-screen mirroring

## Not Yet Implemented

- Graphics rendering (no display output)
- Audio (APU)
- Keyboard/controller input
- Mappers (only Mapper 0 works)
- Save states

## Example ROMs

Test with simple NES ROMs like:
- Nestest (CPU test ROM)
- Simple homebrew games

## Notes

This is a headless demo - it runs the emulator but doesn't display graphics.
For full rendering, you would need to:
1. Read PPU state (VRAM, palette, sprites)
2. Render tiles and sprites to a framebuffer
3. Display with SDL2 or similar
