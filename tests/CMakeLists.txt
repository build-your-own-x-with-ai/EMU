enable_testing()

add_executable(test_memory unit/test_memory.c)
target_link_libraries(test_memory emu_core)
add_test(NAME test_memory COMMAND test_memory)
