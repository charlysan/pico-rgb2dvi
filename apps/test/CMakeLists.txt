rgb2dvi_core(rgb2dvi_test_core ${RGB2DVI_DVI_MODE})

add_executable(rgb2dvi_test main.c live.c bench.c)
pico_generate_pio_header(rgb2dvi_test ${CMAKE_CURRENT_LIST_DIR}/pack565.pio)
target_link_libraries(rgb2dvi_test rgb2dvi_test_core)
pico_enable_stdio_usb(rgb2dvi_test 1)
pico_enable_stdio_uart(rgb2dvi_test 0)
pico_add_extra_outputs(rgb2dvi_test)

add_custom_command(TARGET rgb2dvi_test POST_BUILD
    COMMAND sh ${CMAKE_SOURCE_DIR}/tools/check_ram.sh ${CMAKE_NM} $<TARGET_FILE:rgb2dvi_test>
            dma_irq live_line core1_scanout dvi_dma_irq_handler
    VERBATIM)
