# EMU - Multi-Architecture Emulator

A modular emulator framework supporting multiple CPU architectures with RTOS capability.

## Supported Architectures

- **RISC-V** (RV32I) - For FreeRTOS, RT-Thread
- **8051/MCS-51** - Classic 8-bit microcontroller
- **NES/6502** - Nintendo Entertainment System

## Features

- Clean abstraction layers (CPU, memory bus, devices)
- Cycle-accurate timing for RTOS support
- Pluggable CPU backends
- Memory-mapped I/O device framework
- GDB remote debugging support

## Building

```bash
mkdir build && cd build
cmake ..
make
```

## Testing

```bash
make test
```

## Architecture

- **Core abstractions**: Memory bus, CPU interface, device interface, interrupt controller
- **CPU backends**: Pluggable interpreters for each architecture
- **Devices**: UART, Timer, GPIO, NES PPU
- **Tools**: ELF loader, GDB stub

## Project Structure

```
emu/
├── include/emu/      # Core API headers
├── include/cpu/      # CPU-specific headers
├── src/core/         # Core implementation
├── src/cpu/          # CPU backends
├── src/devices/      # Device implementations
├── tests/            # Unit and integration tests
└── targets/          # Target system configurations
```

## License

MIT License
