cmake_minimum_required(VERSION 3.13)

set(PICO_PLATFORM rp2350-arm-s CACHE STRING "Pico platform")
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_LIST_DIR}/cmake)
include(boards)

set(RGB2DVI_DVI_MODE 0 CACHE STRING "Test app DVI timing: 0 = 640x480@60, 1 = 640x480 804x523 (59.93 Hz), 2 = 720x576@50")
set(RGB2DVI_MAIN_DVI_MODE 1 CACHE STRING "Main app DVI timing, same values")

include(pico_sdk_import.cmake)

project(rgb2dvi C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_subdirectory(extern/dvi/libdvi)
add_subdirectory(src)
add_subdirectory(apps/test)
add_subdirectory(apps/rgb2dvi)
