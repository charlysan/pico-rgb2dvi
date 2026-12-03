#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/pio.h"

#include "dvi.h"
#include "dvi_serialiser.h"
#include "tmds_encode.h"
#include "board.h"
#include "video.h"
#include "system.h"
#include "font_8x8.h"

#define LINES  VIDEO_LINES
#define Y0     ((LINES - 2u * VIDEO_ROWS) / 2u)   // first picture line

// Timing and formats in RAM: core1 reads them while flash is written.
#if RGB2DVI_DVI_MODE == 1
static struct dvi_timing g_timing = {
    .h_sync_polarity = false, .h_front_porch = 16, .h_sync_width = 96,
    .h_back_porch    = 52,    .h_active_pixels = 640,
    .v_sync_polarity = false, .v_front_porch = 10, .v_sync_width = 2,
    .v_back_porch    = 31,    .v_active_lines = 480,
    .bit_clk_khz     = 252000,
};
#elif RGB2DVI_DVI_MODE == 2
static struct dvi_timing g_timing = {
    .h_sync_polarity = false, .h_front_porch = 12, .h_sync_width = 64,
    .h_back_porch    = 68,    .h_active_pixels = 720,
    .v_sync_polarity = false, .v_front_porch = 5, .v_sync_width = 5,
    .v_back_porch    = 39,    .v_active_lines = 576,
    .bit_clk_khz     = 270000,
};
#else
#define g_timing dvi_timing_640x480p_60hz
#endif

// Framebuffer formats; bit fields per lane in encoder order: B, G, R.
typedef void (*enc_fn)(const uint32_t *, uint32_t *, size_t, uint, uint);
static struct {
    const char *name;
    uint px, bytes;             // pixels per row, bytes per pixel
    uint8_t msb[3], lsb[3];
    enc_fn enc;
} vfmts[VIDEO_NFMT] __not_in_flash("video") = {
    [VIDEO_RGB222]     = { "rgb222",     VIDEO_W,      1, { 1, 3, 5 },   { 0, 2, 4 },  tmds_encode_data_channel_8bpp_fullres },
    [VIDEO_RGB332]     = { "rgb332-640", VIDEO_W, 1, { 1, 4, 7 }, { 0, 2, 5 }, tmds_encode_data_channel_8bpp_fullres },
    [VIDEO_RGB565_320] = { "rgb565-320", VIDEO_W / 2u, 2, { 4, 10, 15 }, { 0, 5, 11 }, tmds_encode_data_channel_16bpp },
    [VIDEO_RGB565_640] = { "rgb565-640", VIDEO_W, 2, { 4, 10, 15 }, { 0, 5, 11 }, tmds_encode_data_channel_fullres_16bpp },
};

#define ROW_MAX_WORDS (VIDEO_W / 2u)          // 16bpp full res
static uint32_t framebuf[VIDEO_POOL / 4u];
static_assert(VIDEO_POOL >= VIDEO_ROWS * VIDEO_W * 2u, "pool smaller than a 16bpp framebuffer");
static uint32_t black[ROW_MAX_WORDS];         // RAM, not flash: core1 reads it every line
static uint32_t scan_row[ROW_MAX_WORDS];      // the dimmed row of a scanline
static uint32_t black_tmds[3u * VIDEO_W / 2u]; // a black line, encoded (100 % scanlines)
static volatile uint g_scan;                  // 0 off, 1-4: 25, 50, 75, 100 %
static volatile bool g_scan_top;
static volatile bool     g_paused;
static volatile uint32_t g_frames;
static struct dvi_inst dvi0;
static volatile bool g_stats_reset;
static video_stats_t g_stats;
static volatile video_fmt_t g_fmt = VIDEO_RGB222;
static volatile bool g_double;
static volatile uint g_show, g_show_seq;    // latest finished buffer, and how many so far
static volatile uint g_seen_seq;            // the last one core1 took

static inline uint row_bytes(video_fmt_t f) { return vfmts[f].px * vfmts[f].bytes; }
static inline uint buf_bytes(video_fmt_t f) { return VIDEO_ROWS * row_bytes(f); }

uint video_stride(void)              { return row_bytes(g_fmt); }
uint video_width(void)               { return vfmts[g_fmt].px; }
video_fmt_t video_format(void)       { return g_fmt; }
const char *video_fmt_name(video_fmt_t f) { return f < VIDEO_NFMT ? vfmts[f].name : ""; }
bool video_fmt_double_fits(video_fmt_t f) { return f < VIDEO_NFMT && 2u * buf_bytes(f) <= VIDEO_POOL; }

uint8_t *video_spare(uint *bytes)
{
    *bytes = VIDEO_POOL - VIDEO_ROWS * VIDEO_W * 2u;
    return (uint8_t *)framebuf + VIDEO_ROWS * VIDEO_W * 2u;
}

uint8_t *video_row(uint y) { return (uint8_t *)framebuf + y * row_bytes(g_fmt); }

void video_clear(void) { memset(framebuf, 0, VIDEO_POOL); }

uint8_t *video_buffer(uint i) { return (uint8_t *)framebuf + (i & 1u) * buf_bytes(g_fmt); }

void video_set_double(bool on)
{
    g_double = on && video_fmt_double_fits(g_fmt);
    g_show = 0;
}

bool video_double(void) { return g_double; }

void __not_in_flash_func(video_show)(uint i)
{
    if (g_show_seq != g_seen_seq) g_stats.drops++;
    g_show = i & 1u;
    __dmb();
    g_show_seq = g_show_seq + 1u;
}

uint8_t *video_pause(void)
{
    g_paused = true;
    const uint32_t f = g_frames;
    while (g_frames - f < 2u) tight_loop_contents();     // core1 is past any frame that read the pool
    return (uint8_t *)framebuf;
}

void video_resume(void) { g_paused = false; }

void video_stats(video_stats_t *st)
{
    *st = g_stats;
    st->budget = (g_timing.h_front_porch + g_timing.h_sync_width + g_timing.h_back_porch
                  + g_timing.h_active_pixels) * 10u;
}

void video_stats_reset(void) { g_stats_reset = true; }

// An 8bpp colour from r, g, b in 0-3, scaled to the format's fields.
static uint8_t rgb8(uint r, uint g, uint b)
{
    const uint v[3] = { b, g, r };
    uint x = 0;
    for (uint k = 0; k < 3; k++) {
        const uint w = vfmts[g_fmt].msb[k] - vfmts[g_fmt].lsb[k] + 1u;
        x |= v[k] * ((1u << w) - 1u) / 3u << vfmts[g_fmt].lsb[k];
    }
    return (uint8_t)x;
}

// Top 3/4: 8 bars at full level. Bottom: 4-step grey ramp, then R, G, B
// ramps. 8bpp formats only; 16bpp: black.
void video_test_bars(void)
{
    if (vfmts[g_fmt].bytes != 1u) {
        video_clear();
        return;
    }
    const uint8_t bars[8] = {
        rgb8(3, 3, 3), rgb8(3, 3, 0), rgb8(0, 3, 3), rgb8(0, 3, 0),
        rgb8(3, 0, 3), rgb8(3, 0, 0), rgb8(0, 0, 3), rgb8(0, 0, 0),
    };
    const uint split = VIDEO_ROWS * 3u / 4u;
    const uint band  = (VIDEO_ROWS - split) / 4u;
    for (uint y = 0; y < VIDEO_ROWS; y++) {
        uint8_t *p = video_row(y);
        for (uint x = 0; x < VIDEO_W; x++) {
            if (y < split) {
                p[x] = bars[x * 8u / VIDEO_W];
            } else {
                const uint v = x * 4u / VIDEO_W;
                const uint k = (y - split) / band;
                p[x] = k == 0 ? rgb8(v, v, v) : k == 1 ? rgb8(v, 0, 0)
                     : k == 2 ? rgb8(0, v, 0) : rgb8(0, 0, v);
            }
        }
    }
}

// OSD: one line of 8x8 text in a black box. core1 copies the box's TMDS words
// from osd_rows (built by core0) and encodes only the picture beside it.
#define OSD_COLS_MAX (VIDEO_W / 8u)
#define OSD_H      10u
#define OSD_MARGIN 16u
#define OSD_Y      (LINES - OSD_H - OSD_MARGIN)

// TMDS words for 2 pixels (bit 0: first white, bit 1: second), DC-balanced pairs.
static uint32_t osd_tmds[4];
static uint32_t osd_rows[OSD_H][OSD_COLS_MAX * 4u];     // 4 words per glyph, every column
static char     osd_text[OSD_COLS_MAX + 1u];
static uint8_t  osd_glyph[OSD_COLS_MAX];
static volatile uint     g_osd_g0, g_osd_g1;
static volatile bool     g_osd_on;
static bool              g_osd_enabled = true;
static bool              g_osd_hold;
static volatile uint32_t g_osd_until;

static void osd_layout(void)
{
    const uint cols = VIDEO_W / 8u;
    uint len = (uint)strlen(osd_text);
    if (len > cols) len = cols;
    const uint x0 = (cols - len) / 2u;
    for (uint i = 0; i < cols; i++) {
        const uint c = i >= x0 && i < x0 + len ? (uint8_t)osd_text[i - x0] : ' ';
        osd_glyph[i] = (uint8_t)(c >= 32 && c < 127 ? c - 32 : 0);
    }
    for (uint r = 0; r < OSD_H; r++) {
        const uint8_t *f = r && r < OSD_H - 1u ? (const uint8_t *)font_8x8 + (r - 1u) * 95u : NULL;
        uint32_t *t = osd_rows[r];
        for (uint g = 0; g < cols; g++, t += 4) {
            const uint b = f ? f[osd_glyph[g]] : 0u;
            for (uint k = 0; k < 4; k++) t[k] = osd_tmds[b >> (2 * k) & 3u];
        }
    }
    const uint g1 = x0 + len + 1u;
    g_osd_g0 = x0 ? x0 - 1u : 0u;
    g_osd_g1 = g1 < cols ? g1 : cols;
}

void video_osd_show(const char *s, uint ms)
{
    if (!g_osd_enabled) return;
    if (g_osd_hold) ms = 0;
    snprintf(osd_text, sizeof osd_text, "%s", s);
    osd_layout();
    g_osd_until = ms ? (time_us_32() + ms * 1000u) | 1u : 0;
    g_osd_on = true;
}

void video_osd_hide(void) { g_osd_on = false; }

void video_osd_enable(bool on)
{
    g_osd_enabled = on;
    if (!on) g_osd_on = false;
}

bool video_osd_enabled(void)     { return g_osd_enabled; }
void video_osd_set_hold(bool on) { g_osd_hold = on; }
bool video_osd_hold(void)        { return g_osd_hold; }

static void osd_luts(void)
{
    for (uint n = 0; n < 4; n++)
        osd_tmds[n] = (n & 2u ? 0x2ffu : 0x1ffu) << 10 | (n & 1u ? 0x200u : 0x100u);
}

// Waits out the frames that may use the old format, then switches; the
// buffers are cleared and buffer 0 is shown.
void video_set_format(video_fmt_t f)
{
    if (f >= VIDEO_NFMT) return;
    const bool was = g_paused;
    video_pause();
    g_fmt = f;
    g_double = g_double && video_fmt_double_fits(f);
    g_show = 0;
    osd_luts();
    osd_layout();
    video_clear();
    g_paused = was;
}

static bool __not_in_flash_func(osd_visible)(void)
{
    if (!g_osd_on) return false;
    const uint32_t until = g_osd_until;
    if (!until || (int32_t)(until - time_us_32()) > 0) return true;
    if (g_osd_until == until) g_osd_on = false;   // else it comes back when time_us_32 wraps
    return false;
}

// An OSD line: the row left and right of the box through the format's
// encoder, the box copied from osd_rows.
static inline void osd_line(uint r, const uint32_t *row, uint32_t *tb, uint wpc, video_fmt_t ft)
{
    const uint g0 = g_osd_g0, g1 = g_osd_g1, px = vfmts[ft].px;
    const uint ppg = px * 8u / VIDEO_W, wpg = ppg * vfmts[ft].bytes / 4u;  // pixels, words per glyph
    for (uint k = 0; k < 3; k++) {
        uint32_t *t = tb + k * wpc;
        const uint msb = vfmts[ft].msb[k], lsb = vfmts[ft].lsb[k];
        vfmts[ft].enc(row, t, ppg * g0, msb, lsb);
        memcpy(t + 4u * g0, &osd_rows[r][4u * g0], 16u * (g1 - g0));
        vfmts[ft].enc(row + wpg * g1, t + 4u * g1, px - ppg * g1, msb, lsb);
    }
}

void video_set_scanlines(uint level, bool top) { g_scan = level <= 4u ? level : 0u; g_scan_top = top; }

// Each channel field dimmed by shift and mask, 8 words a pass.
#define DIM8(expr) do { \
        uint32_t a = s[0], b = s[1], c = s[2], e = s[3], f = s[4], g = s[5], h = s[6], k = s[7]; \
        d[0] = expr(a); d[1] = expr(b); d[2] = expr(c); d[3] = expr(e); \
        d[4] = expr(f); d[5] = expr(g); d[6] = expr(h); d[7] = expr(k); \
        s += 8; d += 8; } while (0)
static void __not_in_flash_func(dim)(const uint32_t *s, uint32_t *d, uint n, uint level, bool b8)
{
    const uint32_t m1 = b8 ? 0x6D6D6D6Du : 0x7BEF7BEFu, m2 = b8 ? 0x24242424u : 0x39E739E7u;
    const uint32_t *end = s + n;
#define D25(x) ((x) - ((x) >> 2 & m2))
#define D50(x) ((x) >> 1 & m1)
#define D75(x) ((x) >> 2 & m2)
    if (level == 1u)      while (s < end) DIM8(D25);
    else if (level == 2u) while (s < end) DIM8(D50);
    else                  while (s < end) DIM8(D75);
}

// Core1 keeps phase only by pushing exactly LINES buffers per pass. The
// format is read once per frame.
static void __noinline __not_in_flash_func(core1_scanout)(void)   // inlined, it would run from flash
{
    const uint wpc = dvi0.timing_derived.tmds_words_per_channel;
    uint s_late = 0;
    video_fmt_t s_black_ft = VIDEO_NFMT;
    while (true) {
        if (g_stats_reset) {
            g_stats = (video_stats_t){ 0 };
            g_stats_reset = false;
        }
        const bool paused = g_paused;
        const bool osd = !paused && osd_visible();
        const video_fmt_t ft = g_fmt;
        const uint words = row_bytes(ft) / 4u, px = vfmts[ft].px;
        const enc_fn enc = vfmts[ft].enc;
        const uint scan = ft == VIDEO_RGB222 ? 0u : g_scan, dark_odd = g_scan_top ? 0u : 1u;
        if (scan == 4u && ft != s_black_ft) {
            for (uint k = 0; k < 3; k++) enc(black, black_tmds + k * wpc, px, vfmts[ft].msb[k], vfmts[ft].lsb[k]);
            s_black_ft = ft;
        }
        const uint seq = g_show_seq;
        __dmb();
        const uint32_t *fb = framebuf + g_show * (buf_bytes(ft) / 4u);
        if (g_double && seq == g_seen_seq) g_stats.repeats++;
        g_seen_seq = seq;
        for (uint y = 0; y < LINES; y++) {
            const bool in = !paused && y - Y0 < 2u * VIDEO_ROWS;
            const uint32_t *pix = in ? fb + ((y - Y0) / 2u) * words : black;
            const bool dark = in && scan && ((y - Y0) & 1u) == dark_odd, on_osd = osd && y - OSD_Y < OSD_H;
            const uint yn = y + 1u - Y0;            // the next line, in picture lines
            const bool dim_next = !paused && scan && scan < 4u && yn < 2u * VIDEO_ROWS && (yn & 1u) == dark_odd;
            const uint half = words / 2u;
            uint32_t *tb;
            queue_remove_blocking_u32(&dvi0.q_tmds_free, &tb);
            const uint32_t t0 = cycles_now();
            // A dark line's row is dimmed half on the line before, half on itself.
            if (dark && scan < 4u) { dim(pix + half, scan_row + half, half, scan, ft == VIDEO_RGB332); pix = scan_row; }
            else if (dark)         pix = black;
            if (on_osd) osd_line(y - OSD_Y, pix, tb, wpc, ft);
            else if (dark && scan == 4u) memcpy(tb, black_tmds, 12u * wpc);
            else for (uint k = 0; k < 3; k++) enc(pix, tb + k * wpc, px, vfmts[ft].msb[k], vfmts[ft].lsb[k]);
            if (dim_next) dim(fb + yn / 2u * words, scan_row, half, scan, ft == VIDEO_RGB332);
            const uint late = dvi0.late_scanline_ctr;
            if (late > s_late) g_stats.late += late - s_late;
            s_late = late;
            queue_add_blocking_u32(&dvi0.q_tmds_valid, &tb);
            const uint32_t c = cycles_now() - t0;
            if (c > g_stats.cyc_max) g_stats.cyc_max = c;
            g_stats.cyc_sum += c;
            g_stats.lines++;
        }
        g_frames++;
    }
}

static void core1_main(void)
{
    cycles_init();
    dvi_register_irqs_this_core(&dvi0, DMA_IRQ_0);
    dvi_start(&dvi0);
    core1_scanout();
}

void video_init(void)
{
    osd_luts();
    pio_set_gpio_base(DVI_SERIAL_CFG.pio, DVI_GPIO_BASE);
    dvi0.timing  = &g_timing;
    dvi0.ser_cfg = DVI_SERIAL_CFG;
    dvi_init(&dvi0, next_striped_spin_lock_num(), next_striped_spin_lock_num());

    video_clear();
    sys_launch_core1(core1_main);
}
