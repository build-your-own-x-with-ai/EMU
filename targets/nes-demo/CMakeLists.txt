add_executable(nes_demo main.c)
target_link_libraries(nes_demo emu_core)
target_include_directories(nes_demo PRIVATE ${CMAKE_SOURCE_DIR}/include)
