# GDB Remote Debugging Demo

This demo showcases the EMU emulator's GDB remote debugging support, allowing you to debug RISC-V programs using standard GDB tools.

## Features

The GDB server implements the GDB Remote Serial Protocol (RSP) and supports:
- **Remote connection** via TCP socket
- **Read registers** - inspect CPU state
- **Read/Write memory** - examine and modify RAM
- **Single stepping** - execute one instruction at a time
- **Continue execution** - run program until breakpoint or stop
- **Query halt reason** - understand why execution stopped

## Test Program

The demo runs a simple countdown program:
```assembly
# Initialize stack pointer
lui  x2, 0x80010
addi x2, x2, 0

# Set loop counter to 10
addi a0, x0, 10

loop:
    # Decrement counter
    addi a0, a0, -1
    # Branch if not zero
    bne  a0, x0, loop

# Infinite loop
jal  x0, 0
```

## Building

```bash
cd build
make gdb_demo
```

## Running

### Start the emulator with GDB server:
```bash
./targets/gdb-demo/gdb_demo
```

Output:
```
=== RISC-V Emulator with GDB Debug Support ===
Simple countdown program with GDB stub

GDB server listening on port 1234
Connect with: gdb -ex 'target remote localhost:1234'

Program loaded at 0x80000000
Waiting for GDB connection (Ctrl+C to exit)...
```

### Connect with GDB (in another terminal):

```bash
# Install RISC-V GDB if needed (macOS with Homebrew):
brew install riscv-gnu-toolchain

# Connect to the emulator
riscv64-unknown-elf-gdb -ex 'target remote localhost:1234'
```

## GDB Commands

Once connected, you can use standard GDB commands:

### Examine registers:
```gdb
(gdb) info registers
(gdb) print $pc
(gdb) print $a0
```

### Read memory:
```gdb
(gdb) x/10i 0x80000000     # Disassemble 10 instructions
(gdb) x/16x 0x80000000     # Show 16 bytes in hex
```

### Single step:
```gdb
(gdb) stepi                # Execute one instruction
(gdb) stepi 5              # Execute 5 instructions
```

### Continue execution:
```gdb
(gdb) continue             # Run until breakpoint
(gdb) Ctrl+C               # Stop execution
```

### Set breakpoints (future support):
```gdb
(gdb) break *0x80000008    # Set breakpoint at address
(gdb) delete 1             # Remove breakpoint
```

## Example Session

```
Terminal 1:
$ ./targets/gdb-demo/gdb_demo
GDB server listening on port 1234
GDB client connected from 127.0.0.1

Terminal 2:
$ riscv64-unknown-elf-gdb -ex 'target remote localhost:1234'
(gdb) x/10i $pc
   0x80000000:  lui     sp,0x80010
   0x80000004:  addi    sp,sp,0
   0x80000008:  addi    a0,zero,10
   0x8000000c:  addi    a0,a0,-1
   0x80000010:  bne     a0,zero,0x8000000c

(gdb) stepi 3
(gdb) print $a0
$1 = 10

(gdb) stepi 5
(gdb) print $a0
$2 = 9

(gdb) continue
```

## Memory Map

| Base Address | Size | Device |
|--------------|------|--------|
| 0x80000000   | 64KB | RAM    |
| 0x10000000   | 4KB  | UART   |
| 0x10001000   | 4KB  | Timer  |

## Implementation Details

### Supported GDB Commands

| Command | Description | Status |
|---------|-------------|--------|
| `?`     | Query halt reason | ✅ Implemented |
| `g`     | Read all registers | ✅ Implemented |
| `G`     | Write all registers | ⏸️ Not yet |
| `m`     | Read memory | ✅ Implemented |
| `M`     | Write memory | ✅ Implemented |
| `c`     | Continue | ✅ Implemented |
| `s`     | Single step | ✅ Implemented |
| `Z`/`z` | Insert/remove breakpoint | ⏸️ Not yet |
| `qSupported` | Query features | ✅ Implemented |

### Protocol

The GDB server implements the standard RSP packet format:
```
$<data>#<checksum>
```

Examples:
- `$g#67` - Read registers
- `$m80000000,10#xx` - Read 16 bytes from 0x80000000
- `$s#73` - Single step
- `$c#63` - Continue

## Limitations

Current implementation is a proof-of-concept with:
- Basic register and memory access
- Single stepping and continue
- No software/hardware breakpoint support yet
- No watchpoint support
- Single client connection only

## Future Enhancements

- [ ] Software breakpoints (Z0/z0)
- [ ] Hardware breakpoints (Z1/z1)
- [ ] Watchpoints (Z2/z2/Z3/z3)
- [ ] Multi-threading support
- [ ] Memory map XML
- [ ] Register XML description
- [ ] Reverse execution

## Troubleshooting

### Cannot connect to GDB server
- Check that port 1234 is not in use: `lsof -i :1234`
- Try a different port by modifying `GDB_PORT` in demo.c

### GDB commands don't work
- Make sure you're using RISC-V GDB, not native GDB
- Some commands require breakpoint support (not yet implemented)

### Program executes too fast
- The demo includes a 1ms delay per instruction when debugging
- Use single stepping to control execution pace

## Architecture

```
┌─────────────┐         TCP/IP          ┌─────────────┐
│   GDB       │◄────────────────────────►│ GDB Server  │
│  Debugger   │     RSP Protocol         │  (Port 1234)│
└─────────────┘                          └──────┬──────┘
                                                │
                                                ▼
                                         ┌─────────────┐
                                         │  CPU Core   │
                                         │  (RISC-V)   │
                                         └──────┬──────┘
                                                │
                                         ┌──────▼──────┐
                                         │ Memory Bus  │
                                         └─────────────┘
```

## Related Files

- `include/emu/gdb_server.h` - GDB server interface
- `src/core/gdb_server.c` - GDB RSP implementation
- `targets/gdb-demo/demo.c` - Demo program with GDB support

## References

- [GDB Remote Serial Protocol](https://sourceware.org/gdb/current/onlinedocs/gdb/Remote-Protocol.html)
- [RISC-V GDB](https://github.com/riscv-collab/riscv-gnu-toolchain)
