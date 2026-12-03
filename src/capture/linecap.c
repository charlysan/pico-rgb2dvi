#include <assert.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/dma.h"
#include "board.h"
#include "linecap.h"
#include "linecap.pio.h"

static_assert(PIN_DATA_BASE == 0 && PIN_HSOUT == linecap_HS && PIN_VSOUT == linecap_VS
              && PIN_DATACLK == linecap_CLK, "linecap.pio pins");

#define PINS 20

static PIO  pio = pio0;
static uint sm, offset, dma;

void linecap_init(void)
{
    for (uint p = PIN_DATA_BASE; p <= PIN_DATACLK; p++) {
        gpio_init(p);
        gpio_disable_pulls(p);
    }
    offset = pio_add_program(pio, &linecap_program);
    sm  = pio_claim_unused_sm(pio, true);
    dma = dma_claim_unused_channel(true);

    pio_sm_config c = linecap_program_get_default_config(offset);
    sm_config_set_in_pins(&c, PIN_DATA_BASE);
    sm_config_set_in_shift(&c, false, true, PINS);
    pio_sm_init(pio, sm, offset, &c);
}

void linecap_deinit(void)
{
    pio_sm_set_enabled(pio, sm, false);
    pio_remove_program(pio, &linecap_program, offset);
    pio_sm_unclaim(pio, sm);
    dma_channel_unclaim(dma);
}

static linecap_err_t stage(uint pc)
{
    pc -= offset;
    if (pc < linecap_offset_hsync)  return LINECAP_NO_VSYNC;
    if (pc < linecap_offset_pixels) return LINECAP_NO_HSYNC;
    return LINECAP_NO_DATACLK;
}

linecap_err_t linecap_grab(uint line, uint n, uint32_t *buf, uint timeout_ms)
{
    if (!line || !n || n > LINECAP_MAX) return LINECAP_ARG;

    pio_sm_set_enabled(pio, sm, false);
    pio_sm_clear_fifos(pio, sm);
    pio_sm_restart(pio, sm);
    pio_sm_exec(pio, sm, pio_encode_jmp(offset));
    pio->fdebug = 1u << (PIO_FDEBUG_RXSTALL_LSB + sm);

    dma_channel_config d = dma_channel_get_default_config(dma);
    channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
    channel_config_set_read_increment(&d, false);
    channel_config_set_write_increment(&d, true);
    channel_config_set_dreq(&d, pio_get_dreq(pio, sm, false));
    channel_config_set_high_priority(&d, true);
    dma_channel_configure(dma, &d, buf, &pio->rxf[sm], n, true);

    pio_sm_put(pio, sm, line - 1u);
    pio_sm_put(pio, sm, n - 1u);
    pio_sm_set_enabled(pio, sm, true);

    const absolute_time_t end = make_timeout_time_ms(timeout_ms);
    while (dma_channel_is_busy(dma) && !time_reached(end)) tight_loop_contents();

    linecap_err_t e = LINECAP_OK;
    if (dma_channel_is_busy(dma)) {
        e = stage(pio_sm_get_pc(pio, sm));
        dma_channel_abort(dma);
    } else if (pio->fdebug & (1u << (PIO_FDEBUG_RXSTALL_LSB + sm))) {
        e = LINECAP_OVERRUN;
    }
    pio_sm_set_enabled(pio, sm, false);
    return e;
}

const char *linecap_err_str(linecap_err_t e)
{
    switch (e) {
    case LINECAP_OK:         return "ok";
    case LINECAP_NO_VSYNC:   return "timeout waiting for VSOUT";
    case LINECAP_NO_HSYNC:   return "timeout waiting for HSOUT";
    case LINECAP_NO_DATACLK: return "timeout waiting for DATACLK";
    case LINECAP_OVERRUN:    return "overrun, samples lost";
    default:                 return "bad argument";
    }
}
