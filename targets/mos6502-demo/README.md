# MOS 6502 Demo

This demo program showcases the complete MOS 6502 CPU implementation.

## Features Demonstrated

- Character output to I/O device
- Memory-mapped I/O
- Program execution flow
- Jump instructions

## Running

```bash
cd build
make mos6502_demo
./targets/mos6502-demo/mos6502_demo
```

## Expected Output

```
=== MOS 6502 CPU Demo ===
Demonstrating all CPU capabilities

Reset complete. PC = 0x8000

Program output:
----------------------------------------
Hi!

Executed 9 instructions
----------------------------------------

Final CPU state shows successful execution.
```

## Memory Map

- `0x0000-0x5FFF`: RAM
- `0x6000-0x60FF`: I/O devices
  - `0x6000`: Character output
  - `0x6001`: Number output
- `0x6100-0xFFFF`: RAM
- `0x8000-0x8FFF`: Program ROM
- `0xFFFC-0xFFFD`: Reset vector

## Program Structure

The demo program:
1. Loads characters into accumulator
2. Writes to memory-mapped I/O at 0x6000
3. Outputs "Hi!" followed by newline
4. Enters infinite loop

This proves the 6502 CPU can execute real programs!
