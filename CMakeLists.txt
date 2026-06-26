cmake_minimum_required(VERSION 3.12)
project(emu C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra -Werror")

enable_testing()

include_directories(include)

add_subdirectory(src)
add_subdirectory(tests)
add_subdirectory(targets/freertos-riscv)
add_subdirectory(targets/gdb-demo)
add_subdirectory(targets/mos6502-demo)
add_subdirectory(targets/mcs51-demo)
add_subdirectory(targets/mcs51-loader)
add_subdirectory(targets/nes-demo)
add_subdirectory(targets/nes-sdl)
