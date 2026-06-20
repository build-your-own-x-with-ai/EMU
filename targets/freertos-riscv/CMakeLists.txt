add_executable(riscv_demo demo.c)
target_link_libraries(riscv_demo emu_core)
target_include_directories(riscv_demo PRIVATE ${CMAKE_SOURCE_DIR}/include)
