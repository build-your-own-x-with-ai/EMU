add_library(emu_core STATIC
    core/memory.c
    core/cpu.c
    core/device.c
    core/interrupt.c
    core/machine.c
    cpu/riscv/riscv32i.c
    devices/uart.c
    devices/timer.c
)

target_include_directories(emu_core PUBLIC ${CMAKE_SOURCE_DIR}/include)
