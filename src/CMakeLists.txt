set(RGB2DVI_SRC ${CMAKE_CURRENT_LIST_DIR} CACHE INTERNAL "core library sources")

# The core library, built once per app: the DVI mode is compile-time
# (video.h).
function(rgb2dvi_core name dvi_mode)
    add_library(${name} STATIC
        ${RGB2DVI_SRC}/console/console.c
        ${RGB2DVI_SRC}/buttons/buttons.c
        ${RGB2DVI_SRC}/ir/ir.c
        ${RGB2DVI_SRC}/video/video.c
        ${RGB2DVI_SRC}/view/view.c
        ${RGB2DVI_SRC}/crt/crt.c
        ${RGB2DVI_SRC}/quantization/lut.c
        ${RGB2DVI_SRC}/quantization/tables.c
        ${RGB2DVI_SRC}/profile/profile.c
        ${RGB2DVI_SRC}/profile/slot.c
        ${RGB2DVI_SRC}/profile/card.c
        ${RGB2DVI_SRC}/osd/osd.c
        ${RGB2DVI_SRC}/system/system.c
        ${RGB2DVI_SRC}/tvp7002/tvp7002_i2c.c
        ${RGB2DVI_SRC}/tvp7002/tvp7002_regs.c
        ${RGB2DVI_SRC}/tvp7002/tvp7002.c
        ${RGB2DVI_SRC}/capture/linecap.c
        ${RGB2DVI_SRC}/capture/livecap.c
        ${RGB2DVI_SRC}/capture/framecap.c
        ${RGB2DVI_SRC}/capture/sync.c
        ${RGB2DVI_SRC}/cmds/tvp_cmds.c
        ${RGB2DVI_SRC}/cmds/cap_cmds.c
        ${RGB2DVI_SRC}/cmds/inputs.c
        ${RGB2DVI_SRC}/sd/sd.c
        ${RGB2DVI_SRC}/storage/store.c
        ${RGB2DVI_SRC}/storage/shot.c
        ${RGB2DVI_SRC}/storage/report.c
        ${RGB2DVI_SRC}/storage/ini.c
        ${RGB2DVI_SRC}/remote/remote.c
        ${RGB2DVI_SRC}/remote/learn.c
        ${CMAKE_SOURCE_DIR}/extern/fatfs/ff.c
        ${CMAKE_SOURCE_DIR}/extern/fatfs/ffunicode.c
    )

    pico_generate_pio_header(${name} ${RGB2DVI_SRC}/ir/ir_nec.pio)
    pico_generate_pio_header(${name} ${RGB2DVI_SRC}/capture/linecap.pio)
    pico_generate_pio_header(${name} ${RGB2DVI_SRC}/capture/livecap.pio)

    target_include_directories(${name} PUBLIC
        ${RGB2DVI_SRC}/config
        ${RGB2DVI_SRC}/console
        ${RGB2DVI_SRC}/buttons
        ${RGB2DVI_SRC}/ir
        ${RGB2DVI_SRC}/video
        ${RGB2DVI_SRC}/view
        ${RGB2DVI_SRC}/crt
        ${RGB2DVI_SRC}/quantization
        ${RGB2DVI_SRC}/profile
        ${RGB2DVI_SRC}/osd
        ${RGB2DVI_SRC}/system
        ${RGB2DVI_SRC}/tvp7002
        ${RGB2DVI_SRC}/capture
        ${RGB2DVI_SRC}/cmds
        ${RGB2DVI_SRC}/sd
        ${RGB2DVI_SRC}/storage
        ${RGB2DVI_SRC}/remote
        ${CMAKE_SOURCE_DIR}/extern/dvi
        ${CMAKE_SOURCE_DIR}/extern/fatfs
    )

    # libdvi is INTERFACE: it compiles with this target's defines.
    target_compile_definitions(${name} PUBLIC
        DVI_VERTICAL_REPEAT=1
        DVI_MONOCHROME_TMDS=0
        DVI_DEFAULT_PIO_INST=pio1
        PICO_PIO_USE_GPIO_BASE=1
        RGB2DVI_DVI_MODE=${dvi_mode}
    )

    target_link_libraries(${name} PUBLIC
        pico_stdlib
        pico_multicore
        pico_stdio_usb
        libdvi
        hardware_pio
        hardware_i2c
        hardware_spi
        hardware_flash
        hardware_dma
        hardware_watchdog
    )
endfunction()
