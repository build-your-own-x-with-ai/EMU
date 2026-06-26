cmake_minimum_required(VERSION 3.12)

# Find SDL2
find_package(SDL2)

if(SDL2_FOUND)
    add_executable(nes_sdl main.c)
    target_link_libraries(nes_sdl emu_core ${SDL2_LIBRARIES})
    target_include_directories(nes_sdl PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${SDL2_INCLUDE_DIRS}
    )

    message(STATUS "Building NES SDL demo with graphics")
else()
    message(STATUS "SDL2 not found, skipping NES SDL demo")
endif()
