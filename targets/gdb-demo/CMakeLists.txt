add_executable(gdb_demo demo.c)
target_link_libraries(gdb_demo emu_core)
target_include_directories(gdb_demo PRIVATE ${CMAKE_SOURCE_DIR}/include)
