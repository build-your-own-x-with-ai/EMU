add_executable(mos6502_demo demo.c)
target_link_libraries(mos6502_demo emu_core)
target_include_directories(mos6502_demo PRIVATE ${CMAKE_SOURCE_DIR}/include)
