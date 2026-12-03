rgb2dvi_core(rgb2dvi_main_core ${RGB2DVI_MAIN_DVI_MODE})

# data/*.ini as C arrays (tools/embed.cmake), rebuilt when a file changes.
set(DATA_SRC)
foreach(f profiles tables)
    set(in ${CMAKE_SOURCE_DIR}/data/${f}.ini)
    set(out ${CMAKE_CURRENT_BINARY_DIR}/data_${f}_ini.c)
    add_custom_command(OUTPUT ${out}
        COMMAND ${CMAKE_COMMAND} -DIN=${in} -DOUT=${out} -DNAME=data_${f}_ini -P ${CMAKE_SOURCE_DIR}/tools/embed.cmake
        DEPENDS ${in} ${CMAKE_SOURCE_DIR}/tools/embed.cmake VERBATIM)
    list(APPEND DATA_SRC ${out})
endforeach()

add_executable(rgb2dvi main.c detect.c menu.c ${DATA_SRC})
target_link_libraries(rgb2dvi rgb2dvi_main_core)
pico_enable_stdio_usb(rgb2dvi 1)
pico_enable_stdio_uart(rgb2dvi 0)
pico_add_extra_outputs(rgb2dvi)

# Per-line code must run from RAM (tools/check_ram.sh), and what core1 reads
# too: flash writes don't stop it (store.c).
add_custom_command(TARGET rgb2dvi POST_BUILD
    COMMAND sh ${CMAKE_SOURCE_DIR}/tools/check_ram.sh ${CMAKE_NM} $<TARGET_FILE:rgb2dvi>
            dma_irq line332 line565 line565h blend_row core1_scanout dvi_dma_irq_handler video_show vfmts g_timing
    VERBATIM)
