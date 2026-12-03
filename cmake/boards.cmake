set(RGB2DVI_BOARD pizero CACHE STRING "Target hardware profile (pizero)")
set_property(CACHE RGB2DVI_BOARD PROPERTY STRINGS pizero)

if(RGB2DVI_BOARD STREQUAL "pizero")
    set(PICO_BOARD waveshare_rp2350_pizero CACHE STRING "Target board" FORCE)
else()
    message(FATAL_ERROR "Unknown RGB2DVI_BOARD='${RGB2DVI_BOARD}' (expected: pizero)")
endif()

add_compile_definitions(RGB2DVI_BOARD_${RGB2DVI_BOARD})

message(STATUS "RGB2DVI_BOARD=${RGB2DVI_BOARD}  ->  PICO_BOARD=${PICO_BOARD}")
