# MCS-51/8051 Program Loader

A universal loader for running real 8051 programs in .bin or .hex format.

## Features

- **Intel HEX support**: Load standard .hex files from assemblers/compilers
- **Binary support**: Load raw .bin files at any address
- **Automatic reset vector**: Sets up proper program start
- **UART simulation**: Character output at 0x9000
- **Memory mapped I/O**: Full external memory support

## Usage

### Load Intel HEX file
```bash
./mcs51_loader program.hex
```

### Load binary file (default at 0x8000)
```bash
./mcs51_loader program.bin
```

### Load binary at custom address
```bash
./mcs51_loader program.bin 0x0000
```

## File Formats

### Intel HEX (.hex)
Standard Intel HEX format from tools like:
- Keil C51
- SDCC (Small Device C Compiler)
- ASM51 assemblers
- MCU 8051 IDE

Example HEX record:
```
:10000000020800758107744674307435743174207450
```

### Binary (.bin)
Raw machine code binary. Specify load address as second argument.

## Memory Map

- `0x0000-0x8FFF`: Program/data memory
- `0x9000`: UART output (putchar)
- `0x9100-0xFFFF`: Extended memory

## I/O Interface

### UART Output (0x9000)
```assembly
MOV DPTR, #9000h
MOV A, #'H'
MOVX @DPTR, A    ; Outputs 'H' to terminal
```

## Examples

### Create a simple program
```assembly
; hello.asm
ORG 8000h
    MOV DPTR, #9000h
    MOV A, #'H'
    MOVX @DPTR, A
    MOV A, #'i'
    MOVX @DPTR, A
    MOV A, #0Ah
    MOVX @DPTR, A
loop:
    SJMP loop
END
```

Assemble and run:
```bash
# Using your assembler
asm51 hello.asm
./mcs51_loader hello.hex
```

## Compiler Support

Works with programs from:
- **SDCC**: `sdcc -mmcs51 program.c`
- **Keil C51**: Generate .hex output
- **ASM51**: Assembly programs
- **MCU 8051 IDE**: Export as .hex

## Exit Conditions

The loader stops when:
- Infinite loop detected (SJMP $)
- PC goes out of bounds
- 100,000 instructions executed

## Technical Details

- Supports full 64KB address space
- Proper reset vector handling
- MOVX instruction support for I/O
- Internal RAM accessible to programs
- All 202 8051 opcodes supported

## Use Cases

✅ Test 8051 assembly programs  
✅ Run compiled C programs (SDCC/Keil)  
✅ Debug embedded firmware  
✅ Educational demonstrations  
✅ Algorithm verification

This is a production-ready 8051 program loader!
