# NES Emulator with SDL2 Graphics

This is a fully playable NES emulator with graphics output!

## Features

- ✅ Full graphics rendering (256×240)
- ✅ Background rendering with scrolling
- ✅ Sprite rendering with flipping
- ✅ Keyboard input mapped to NES controller
- ✅ 60 FPS with VSync
- ✅ Window scaling (3×)

## Building

**Requirements**: SDL2 development libraries

### macOS
```bash
brew install sdl2
```

### Linux (Ubuntu/Debian)
```bash
sudo apt-get install libsdl2-dev
```

### Build
```bash
cd build
cmake ..
make nes_sdl
```

## Running

```bash
./targets/nes-sdl/nes_sdl path/to/game.nes
```

## Controls

| Keyboard | NES Controller |
|----------|----------------|
| Arrow Keys / WASD | D-Pad |
| Z / J | B Button |
| X / K | A Button |
| Enter | Start |
| Space | Select |
| ESC | Quit |

## Supported Games

Works with:
- ✅ **Mapper 0 (NROM)** games
- ✅ Simple homebrew games
- ✅ nestest.nes
- ✅ Donkey Kong
- ✅ Pac-Man
- ✅ Balloon Fight

**Not yet supported**:
- ❌ Mapper 1+ games (Super Mario Bros, Zelda, etc.)

## Tips

- The emulator runs at ~60 FPS with VSync
- Press ESC to quit
- Window is scaled 3× for better visibility

## Troubleshooting

**Black screen**: Make sure the ROM is Mapper 0 (NROM)

**SDL2 not found**: Install SDL2 development libraries

**Flickering**: Normal for some games due to sprite limitations

## Notes

This is a cycle-accurate NES emulator with:
- MOS 6502 CPU emulation
- PPU with accurate scanline timing
- VBLANK/NMI interrupts
- OAM sprite system
- Full background and sprite rendering

Enjoy playing classic NES games!
