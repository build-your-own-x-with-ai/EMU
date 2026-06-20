add_executable(mcs51_loader loader.c)
target_link_libraries(mcs51_loader emu_core)
target_include_directories(mcs51_loader PRIVATE ${CMAKE_SOURCE_DIR}/include)
