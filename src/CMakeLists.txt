add_library(emu_core STATIC
    core/memory.c
    core/cpu.c
    core/device.c
    core/interrupt.c
    core/machine.c
    core/gdb_server.c
    cpu/riscv/riscv32i.c
    cpu/mcs51/mcs51.c
    cpu/mos6502/mos6502.c
    devices/uart.c
    devices/timer.c
    nes/cartridge.c
    nes/joypad.c
    nes/ppu.c
    nes/bus.c
    nes/palette.c
    nes/frame.c
    nes/render.c
    nes/memory_bus.c
)

target_include_directories(emu_core PUBLIC ${CMAKE_SOURCE_DIR}/include)
