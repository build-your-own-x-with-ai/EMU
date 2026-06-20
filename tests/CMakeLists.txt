enable_testing()

add_executable(test_memory unit/test_memory.c)
target_link_libraries(test_memory emu_core)
add_test(NAME test_memory COMMAND test_memory)

add_executable(test_cpu unit/test_cpu.c)
target_link_libraries(test_cpu emu_core)
add_test(NAME test_cpu COMMAND test_cpu)

add_executable(test_device unit/test_device.c)
target_link_libraries(test_device emu_core)
add_test(NAME test_device COMMAND test_device)

add_executable(test_interrupt unit/test_interrupt.c)
target_link_libraries(test_interrupt emu_core)
add_test(NAME test_interrupt COMMAND test_interrupt)

add_executable(test_machine unit/test_machine.c)
target_link_libraries(test_machine emu_core)
add_test(NAME test_machine COMMAND test_machine)

add_executable(test_riscv unit/test_riscv.c)
target_link_libraries(test_riscv emu_core)
add_test(NAME test_riscv COMMAND test_riscv)

add_executable(test_uart unit/test_uart.c)
target_link_libraries(test_uart emu_core)
add_test(NAME test_uart COMMAND test_uart)

add_executable(test_timer unit/test_timer.c)
target_link_libraries(test_timer emu_core)
add_test(NAME test_timer COMMAND test_timer)

add_executable(test_mcs51 unit/test_mcs51.c)
target_link_libraries(test_mcs51 emu_core)
add_test(NAME test_mcs51 COMMAND test_mcs51)

add_executable(test_mos6502 unit/test_mos6502.c)
target_link_libraries(test_mos6502 emu_core)
add_test(NAME test_mos6502 COMMAND test_mos6502)
