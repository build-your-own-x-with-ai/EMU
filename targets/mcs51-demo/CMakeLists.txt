add_executable(mcs51_demo demo.c)
target_link_libraries(mcs51_demo emu_core)
target_include_directories(mcs51_demo PRIVATE ${CMAKE_SOURCE_DIR}/include)
