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
