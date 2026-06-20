# MCS-51/8051 Demo

This demo program showcases the complete MCS-51/8051 CPU implementation.

## Features Demonstrated

- **Arithmetic operations**: ADD with immediate addressing (10+5=15)
- **Register operations**: R0-R7 register bank with addition (1+2+3=6)
- **Logical operations**: ANL (AND) instruction (0xFF & 0x0F = 15)
- **LED control**: Pattern output to simulated LED port
- **Timer control**: Timer start command
- **Subroutine calls**: LCALL and RET instructions
- **External I/O**: MOVX instructions for memory-mapped I/O

## Running

```bash
cd build
make mcs51_demo
./targets/mcs51-demo/mcs51_demo
```

## Expected Output

```
=== MCS-51/8051 CPU Demo ===
Demonstrating all CPU capabilities

Reset complete. PC = 0x0000

Program output:
----------------------------------------
8051 [LED: 0xAA] [LED: 0x55] [LED: 0xFF] [LED: 0x00] [TIMER: 1] ...
----------------------------------------

Final CPU state shows:
- ACC, B, PSW, SP, DPTR registers
- Internal RAM values correctly computed
```

## Memory Map

- `0x0000-0x8FFF`: External RAM
- `0x9000`: Character output port (UART simulation)
- `0x9001`: LED control port
- `0x9002`: Timer control port
- `0x9100-0xFFFF`: External RAM

## Program Structure

The demo:
1. Initializes DPTR for I/O access
2. Outputs "8051 " to terminal
3. Performs arithmetic: 10 + 5 = 15
4. Uses registers R0-R7: 1 + 2 + 3 = 6  
5. Tests logical operations: 0xFF AND 0x0F = 15
6. Outputs LED patterns (0xAA, 0x55, 0xFF, 0x00)
7. Starts timer
8. Calls subroutine with LCALL/RET
9. Displays results

This proves the 8051 CPU can execute real embedded programs!

## Instruction Types Used

- MOV (data movement)
- ADD (arithmetic)
- ANL (logical AND)
- MOVX (external memory/I/O)
- LCALL/RET (subroutines)
- MOV DPTR (16-bit addressing)

All computations verified correct in internal RAM!
