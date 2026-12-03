#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/dma.h"
#include "hardware/sync.h"
#include "hardware/clocks.h"
#include "tmds_encode.h"
#include "board.h"
#include "system.h"
#include "linecap.h"
#include "tvp7002.h"
#include "bench.h"
#include "live.h"
#include "pack565.pio.h"

static_assert(PIN_HSOUT == pack565_HS && PIN_VSOUT == pack565_VS && PIN_DATACLK == pack565_CLK,
              "pack565.pio pins");

// ---- bench: TMDS encode cost on core0, while core1 runs DVI ----

#define REPS  100
#define WPC   320u          // TMDS words per lane for 640 output pixels, 2 symbols per word

static uint32_t pix[640];   // 640 px at 16bpp = 1280 bytes, also used as 8bpp
static uint32_t tmds[3 * WPC];

typedef void (*enc_fn)(const uint32_t *, uint32_t *, size_t, uint, uint);

static void run(const char *name, enc_fn fn, uint n_pix, const uint8_t msb[3], const uint8_t lsb[3])
{
    uint32_t lo = ~0u, hi = 0;
    uint64_t sum = 0;
    for (uint r = 0; r < REPS; r++) {
        const uint32_t save = save_and_disable_interrupts();
        const uint32_t t0 = cycles_now();
        for (uint k = 0; k < 3; k++) fn(pix, tmds + k * WPC, n_pix, msb[k], lsb[k]);
        const uint32_t c = cycles_now() - t0;
        restore_interrupts(save);
        if (c < lo) lo = c;
        if (c > hi) hi = c;
        sum += c;
    }
    printf("  %-26s min %5lu  mean %5lu  max %5lu cyc per line (3 lanes)\n", name,
           (unsigned long)lo, (unsigned long)(sum / REPS), (unsigned long)hi);
}

void cmd_bench(int argc, char **argv)
{
    (void)argc; (void)argv;
    cycles_init();
    for (uint i = 0; i < count_of(pix); i++) pix[i] = i * 2654435761u;

    static const uint8_t m332[3] = { 1, 4, 7 }, l332[3] = { 0, 2, 5 };
    static const uint8_t m565[3] = { 4, 10, 15 }, l565[3] = { 0, 5, 11 };
    printf("TMDS encode, 640 output pixels, sysclk %lu MHz:\n",
           (unsigned long)(clock_get_hz(clk_sys) / 1000000u));
    run("8bpp full res 640", tmds_encode_data_channel_8bpp_fullres, 640, m332, l332);
    run("16bpp doubled 320 (x2)", tmds_encode_data_channel_16bpp, 320, m565, l565);
    run("16bpp full res 640", tmds_encode_data_channel_fullres_16bpp, 640, m565, l565);
}

// ---- cap565: path B experiment ----

#define MAXPIX 1024u
#define CAP_MS 100

static uint32_t b_buf[MAXPIX], a_buf[MAXPIX];

// pio0's instruction memory is full: linecap makes room for the experiment.
static bool grab565(uint line, uint n)
{
    linecap_deinit();
    PIO pio = pio0;
    const uint off = pio_add_program(pio, &pack565_program);
    const uint sm = pio_claim_unused_sm(pio, true);
    const uint dma = dma_claim_unused_channel(true);

    pio_sm_config c = pack565_program_get_default_config(off);
    sm_config_set_in_pins(&c, PIN_DATA_BASE);
    sm_config_set_in_shift(&c, false, true, 16);
    sm_config_set_out_shift(&c, true, false, 32);
    pio_sm_init(pio, sm, off, &c);
    const uint32_t stall = 1u << (PIO_FDEBUG_RXSTALL_LSB + sm);
    pio->fdebug = stall;

    dma_channel_config d = dma_channel_get_default_config(dma);
    channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
    channel_config_set_read_increment(&d, false);
    channel_config_set_write_increment(&d, true);
    channel_config_set_dreq(&d, pio_get_dreq(pio, sm, false));
    channel_config_set_high_priority(&d, true);
    dma_channel_configure(dma, &d, b_buf, &pio->rxf[sm], n, true);

    pio_sm_put(pio, sm, line - 1u);
    pio_sm_put(pio, sm, n - 1u);
    pio_sm_set_enabled(pio, sm, true);
    const absolute_time_t end = make_timeout_time_ms(CAP_MS);
    while (dma_channel_is_busy(dma) && !time_reached(end)) tight_loop_contents();

    const bool ok = !dma_channel_is_busy(dma) && !(pio->fdebug & stall);
    if (dma_channel_is_busy(dma)) printf("error: timeout\n");
    else if (!ok)                 printf("error: RX FIFO stalled, samples lost\n");
    dma_channel_abort(dma);
    pio_sm_set_enabled(pio, sm, false);
    pio_remove_program(pio, &pack565_program, off);
    pio_sm_unclaim(pio, sm);
    dma_channel_unclaim(dma);
    linecap_init();
    return ok;
}

static uint32_t shift565(uint32_t s)
{
    return (s >> 13 & 0x1fu) << 11 | (s >> 6 & 0x3fu) << 5 | (s >> 1 & 0x1fu);
}

void cmd_cap565(int argc, char **argv)
{
    if (argc < 2) {
        printf("  cap565 <line> [n]  path B experiment: n pixels packed to RGB565 by the PIO,\n"
               "                     then the same line through linecap and path A's shifts,\n"
               "                     compared (static screens: differences are noise)\n");
        return;
    }
    const uint line = (uint)strtoul(argv[1], NULL, 0);
    uint32_t n = 0;
    if (argc >= 3) n = strtoul(argv[2], NULL, 0);
    else if (tvp_field_get(TVP_PLL_DIV, &n)) n = 0;
    if (!line || !n || n > MAXPIX) n = MAXPIX;

    live_off();
    if (!grab565(line, n)) return;
    const linecap_err_t e = linecap_grab(line, n, a_buf, CAP_MS);
    if (e) {
        printf("error: linecap: %s\n", linecap_err_str(e));
        return;
    }
    uint diff = 0, maxd = 0;
    for (uint i = 0; i < n; i++) {
        const uint32_t b = b_buf[i] & 0xffffu, a = shift565(a_buf[i]);
        if (a == b) continue;
        diff++;
        const int dr = (int)(a >> 11) - (int)(b >> 11), dg = (int)(a >> 5 & 63) - (int)(b >> 5 & 63);
        const int db = (int)(a & 31) - (int)(b & 31);
        const uint d = (uint)abs(dr) > (uint)abs(dg) ? (uint)abs(dr) : (uint)abs(dg);
        if (d > maxd) maxd = d;
        if ((uint)abs(db) > maxd) maxd = (uint)abs(db);
        if (diff <= 8) printf("  px %4u  B %04lX  A %04lX\n", i, (unsigned long)b, (unsigned long)a);
    }
    printf("cap565 line %u, %lu px: %u differ from path A (%lu.%lu %%), max %u code(s)\n", line,
           (unsigned long)n, diff, (unsigned long)(diff * 100u / n),
           (unsigned long)(diff * 1000u / n % 10u), maxd);
}
