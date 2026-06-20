# RISC-V Emulator Demo

This demo showcases the EMU emulator running a simple RISC-V program that outputs text via UART.

## What it does

The demo program:
1. Initializes the stack pointer
2. Sets up the UART device at memory address 0x10000000
3. Enables UART transmission
4. Sends three characters: 'H', 'i', '\n' via UART
5. Enters an infinite loop

## Building

```bash
cd EMU/build
cmake ..
make riscv_demo
```

## Running

```bash
./targets/freertos-riscv/riscv_demo
```

Expected output:
```
=== RISC-V Emulator Demo ===
Simple program: Print 'Hi' via UART

Starting execution at 0x80000000
Output from UART:
----------------------------------------
Hi

----------------------------------------
Execution completed
```

## How it works

The demo demonstrates:
- **CPU emulation**: Full RV32I instruction set execution
- **Memory-mapped I/O**: UART device accessed via memory writes
- **Device simulation**: UART with TX FIFO and control registers
- **Callback mechanism**: UART output routed to host stdout

## Memory Map

| Base Address | Size | Device |
|--------------|------|--------|
| 0x80000000   | 64KB | RAM    |
| 0x10000000   | 4KB  | UART   |
| 0x10001000   | 4KB  | Timer  |

## UART Register Map

| Offset | Register | Description |
|--------|----------|-------------|
| 0x00   | DATA     | TX/RX data register |
| 0x04   | STATUS   | Status flags |
| 0x08   | CONTROL  | Control register (bit 0: TX enable) |
| 0x0C   | DIVISOR  | Baud rate divisor |

## Program Assembly

```asm
# Initialize stack pointer
lui  x2, 0x80010
addi x2, x2, 0

# Load UART base address
lui  x5, 0x10000
addi x5, x5, 0

# Enable UART TX
addi x6, x0, 1
sw   x6, 8(x5)

# Send 'H'
addi x6, x0, 72
sw   x6, 0(x5)

# Send 'i'
addi x6, x0, 105
sw   x6, 0(x5)

# Send '\n'
addi x6, x0, 10
sw   x6, 0(x5)

# Infinite loop
jal  x0, 0
```

## Next Steps

This demo can be extended to:
- Run actual FreeRTOS with task scheduling
- Implement interrupt handling
- Add more devices (GPIO, SPI, I2C)
- Support ELF binary loading
- Add GDB remote debugging
