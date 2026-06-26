# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

EMU_GitHub is a multi-architecture emulator framework supporting:
- **MOS 6502** - 8-bit CPU (Apple II, NES, Commodore 64)
- **MCS-51/8051** - Microcontroller
- **NES** - Complete Nintendo Entertainment System emulator with graphics

## Build System

### Quick Build
```bash
cd build
cmake ..
make -j4
```

### Build Specific Targets
```bash
make mos6502_demo     # MOS 6502 demonstration
make mcs51_demo       # 8051 demonstration
make nes_sdl          # NES emulator with SDL2 graphics
make gdb_demo         # GDB stub example
```

### Dependencies
- CMake 3.10+
- C11 compiler
- SDL2 (for NES graphics)
- Optional: GDB (for debugging features)

## Architecture

### Core Framework (`src/core/`)
- `cpu.c` - Generic CPU interface
- `device.c` - Device abstraction (PPU, memory, I/O)
- `machine.c` - Machine orchestration
- `memory.c` - Memory bus and regions

### CPU Implementations
- `src/cpu/mos6502/` - MOS 6502 with 202 opcodes
- `src/cpu/mcs51/` - MCS-51/8051 with full instruction set

### NES Emulation (`src/nes/`)
- `bus.c` - NES-specific memory mapping and machine
- `ppu.c` - Picture Processing Unit (graphics)
- `render.c` - Background and sprite rendering
- `cartridge.c` - ROM loader (iNES format)
- `joypad.c` - Controller input
- **Key**: PPU runs at 3× CPU speed (every CPU instruction triggers `cpu_cycles * 3` PPU ticks)

## NES Emulator

### Running Games
```bash
./targets/nes-sdl/nes_sdl /path/to/game.nes
```

### Controls
- Arrow Keys / WASD - D-Pad
- Z / J - B button
- X / K - A button
- Enter - Start
- Space - Select
- ESC - Quit

### Supported
- **Mapper 0 (NROM)** - Super Mario Bros, Donkey Kong, Pac-Man
- **Graphics**: Full background and sprite rendering
- **Input**: Complete controller support
- **Performance**: 60 FPS with batch PPU ticking

### Not Yet Implemented
- Audio (APU)
- Mappers 1+ (MMC1, etc.)
- Save states

## Key Implementation Details

### PPU Timing (NES)
The PPU must tick 3× faster than the CPU. Current implementation:
- After each CPU instruction, call `nes_ppu_tick_batch(ppu, cpu_cycles * 3)`
- Batch processing accumulates cycles and processes complete scanlines
- 341 PPU cycles = 1 scanline
- 262 scanlines = 1 frame (~60 FPS)

### Memory Bus (NES)
Custom memory routing in `src/nes/memory_bus.c`:
- 0x0000-0x1FFF: CPU RAM (2KB, mirrored)
- 0x2000-0x3FFF: PPU registers (8 bytes, mirrored)
- 0x4016-0x4017: Joypad
- 0x8000-0xFFFF: PRG ROM

### Code Style
- C11 with `stdint.h` types
- Function pointer interfaces for CPU operations
- Device-based architecture for peripherals
- Minimal external dependencies

## Testing

### NES Test ROMs
- `nestest.nes` - Comprehensive CPU tests (all passing)
- Real games work (Super Mario Bros tested)

### Running Tests
```bash
cd build
ctest
```

## Common Tasks

### Adding a New CPU
1. Create `src/cpu/newcpu/` directory
2. Implement `emu_cpu_ops` interface
3. Register with `emu_register_cpu_type()`
4. Add to CMakeLists.txt

### Debugging NES Graphics
- Check PPU registers: CTRL (0x2000), MASK (0x2001), STATUS (0x2002)
- Verify scanline progression (should reach 0-261)
- Ensure batch tick is called with correct cycle count
- Check VBLANK flag at scanline 241

### Performance Issues
- PPU tick is the hot path - use batch operations
- Avoid per-cycle function calls
- Current implementation processes ~29,780 CPU cycles/frame efficiently

## Documentation

- `NES_COMPLETE.md` - Comprehensive NES implementation guide
- `NES_GRAPHICS.md` - Graphics system details
- `README.md` - Project overview
- `CODE_WIKI.md` - Detailed code documentation

## Git Workflow

Standard branch workflow:
- `main` - stable releases
- Feature branches for development
- Commit messages: `type: description` (feat/fix/docs/perf/refactor)

## Notes

- NES emulator is **production ready** - fully functional and tested
- PPU batch ticking is critical for performance (1000× speedup vs per-cycle)
- Memory bus requires custom device wrappers for correct routing
- SDL2 provides window, input, and rendering (no audio yet)
