#include <string.h>
#include "pico/stdlib.h"
#include "livecap.h"
#include "cap_cmds.h"
#include "lut.h"
#include "view.h"

static view_cfg_t s_cfg;
static uint s_off, s_buf;
static uint8_t *s_fb;           // row 0 of the buffer being written; video_row() is in flash
static bool s_on;

// One line of raw samples for view_measure_px(), copied in the interrupt.
static volatile uint s_grab_line;       // line to copy, 0: none
static volatile bool s_grab_done;
static uint32_t s_grab[VIDEO_W];
static int s_px = -1;                   // last measurement: pixels in the window, 0 unknown, -1 none

static inline void __attribute__((always_inline)) grab(const uint32_t *s)
{
    memcpy(s_grab, s, s_cfg.w * 4u);
    s_grab_line = 0;
    s_grab_done = true;
}

// Horizontal blend (plain or dither), in place of a line's conversion.
static uint s_blend, s_bd;              // 0 off, 1 plain, 2 dither; distance in samples
static uint16_t *s_q;                   // the end of video_spare() (the screenshot uses its start)

static inline uint32_t avg(uint32_t a, uint32_t b) { return (a & b) + (((a ^ b) & 0x3EFBEu) >> 1); }

// rgb565-320 only: too slow for 640 samples.
static void __noinline __attribute__((noclone)) __not_in_flash_func(blend_row)(const uint32_t *s, uint32_t *row, uint i0, uint step, uint npx, bool b8)
{
    uint16_t *q = s_q;
    s += i0;
    for (uint k = 0; k < npx; k++) q[k] = (uint16_t)(b8 ? C332(s[k * step]) : C565(s[k * step]));
    const uint dp = s_bd / step ? s_bd / step : 1u, ds = dp * step;
    uint16_t *o16 = (uint16_t *)row;
    uint8_t *o8 = (uint8_t *)row;
    for (uint k = 0; k < npx; k++) {
        uint v = q[k];
        if (k >= dp && k + dp < npx) {
            const uint32_t *x = s + k * step;
            if (s_blend == 1u) {
                const uint32_t a = avg(avg(x[-(int)ds], x[ds]), x[0]);
                v = b8 ? C332(a) : C565(a);
            } else if (q[k - dp] == q[k + dp] && v != q[k - dp]) {
                const uint32_t a = avg(x[0], x[-(int)ds]);
                v = b8 ? C332(a) : C565(a);
            }
        }
        if (b8) o8[k] = (uint8_t)v; else o16[k] = (uint16_t)v;
    }
}

void view_set_blend(uint mode) { s_blend = mode <= 2u ? mode : 0u; }

// After the last row the buffer is finished: shown from the next display
// frame on.
static inline void __attribute__((always_inline)) frame_end(uint line)
{
    if (line == s_cfg.y0 + VIDEO_ROWS && video_double()) {
        video_show(s_buf);
        s_buf ^= 1u;
        s_fb = video_buffer(s_buf);
    }
}

// Row address: VIDEO_W * row_bytes per row (RGB565 half width: VIDEO_W too).
#define ROW(line, row_bytes) (uint32_t *)(s_fb + ((line) - s_cfg.y0 - 1u) * VIDEO_W * (row_bytes) + s_off)
#define IN_WINDOW(line) ((line) > s_cfg.y0 && (line) <= s_cfg.y0 + VIDEO_ROWS)

// RGB332, one sample per pixel: four per pass, one 32-bit store.
static void __not_in_flash_func(line332)(uint line, const uint32_t *s)
{
    if (!IN_WINDOW(line)) return;
    if (line == s_grab_line) grab(s);
    uint32_t *d = ROW(line, 1u);
    for (uint x = 0; x < s_cfg.w; x += 4, s += 4)
        *d++ = C332(s[0]) | C332(s[1]) << 8 | C332(s[2]) << 16 | C332(s[3]) << 24;
    frame_end(line);
}

// RGB565 full width: four samples per pass, two stores.
static void __not_in_flash_func(line565)(uint line, const uint32_t *s)
{
    if (!IN_WINDOW(line)) return;
    if (line == s_grab_line) grab(s);
    uint32_t *d = ROW(line, 2u);
    for (uint x = 0; x < s_cfg.w; x += 4, s += 4) {
        *d++ = C565(s[0]) | C565(s[1]) << 16;
        *d++ = C565(s[2]) | C565(s[3]) << 16;
    }
    frame_end(line);
}

// RGB565 half width: one sample of each pair (pick), four pixels per pass.
static void __not_in_flash_func(line565h)(uint line, const uint32_t *s)
{
    if (!IN_WINDOW(line)) return;
    if (line == s_grab_line) grab(s);
    uint32_t *d = ROW(line, 1u);
    if (s_blend) { blend_row(s, d, s_cfg.pick, 2, s_cfg.w / 2u, false); frame_end(line); return; }
    s += s_cfg.pick;
    for (uint x = 0; x < s_cfg.w; x += 8, s += 8) {
        *d++ = C565(s[0]) | C565(s[2]) << 16;
        *d++ = C565(s[4]) | C565(s[6]) << 16;
    }
    frame_end(line);
}

bool view_start(const view_cfg_t *c)
{
    const uint w = c->w;
    const video_fmt_t f = c->format;
    if (!w || w % 8u || w > VIDEO_W || f == VIDEO_RGB222 || f >= VIDEO_NFMT) return false;
    view_stop();
    s_cfg = *c;
    s_cfg.pick &= 1u;
    uint spare;
    s_q = (uint16_t *)(video_spare(&spare) + spare) - VIDEO_W;
    s_bd = f == VIDEO_RGB565_320 || (s_px > 0 && w / (uint)s_px >= 2u) ? 2u : 1u;
    if (video_format() != f) video_set_format(f);
    video_set_double(c->dbl);
    const uint px = f == VIDEO_RGB565_320 ? w / 2u : w;
    s_buf = video_double() ? 1u : 0u;      // buffer 0 is shown first
    s_fb = video_buffer(s_buf);
    s_off = (video_width() - px) / 2u * (video_stride() / video_width()) & ~3u;
    // Only when the picture's area changes: a moved window covers the same
    // area, and its next frame overwrites the old one (no blank).
    static uint last_w, last_off, last_dbl;
    if (w != last_w || s_off != last_off || video_double() != last_dbl) video_clear();
    last_w = w, last_off = s_off, last_dbl = video_double();
    const livecap_line_fn fn = f == VIDEO_RGB332 ? line332 : f == VIDEO_RGB565_640 ? line565 : line565h;
    s_on = livecap_start(c->x0, w, fn, 0);
    cap_stats_reset();
    return s_on;
}

void view_stop(void)
{
    livecap_stop();
    s_on = false;
}

bool view_running(void) { return s_on && livecap_running(); }
const view_cfg_t *view_cfg(void) { return &s_cfg; }
const uint8_t *view_shown(void) { return video_buffer(video_double() ? s_buf ^ 1u : 0u); }

// Samples differ: a channel (6 bits at 12, 6, 0) moved by more than noise.
static bool differs(uint32_t a, uint32_t b)
{
    for (uint sh = 0; sh < 18; sh += 6) {
        const int d = (int)(a >> sh & 63u) - (int)(b >> sh & 63u);
        if (d > 2 || d < -2) return true;
    }
    return false;
}

// b between a and c in every channel: a sample straddling an edge.
static bool between(uint32_t a, uint32_t b, uint32_t c)
{
    for (uint sh = 0; sh < 18; sh += 6) {
        const uint x = a >> sh & 63u, y = b >> sh & 63u, z = c >> sh & 63u;
        if (y < (x < z ? x : z) || y > (x > z ? x : z)) return false;
    }
    return true;
}

// Lengths of runs of equal samples (1-4, longer ones ignored), without
// single samples that straddle an edge.
static void runs(const uint32_t *s, uint n, uint *hist)
{
    uint start = 0;
    for (uint i = 1; i < n; i++) {
        if (!differs(s[i], s[i - 1])) continue;
        const uint len = i - start;
        if (start && len <= 4 && !(len == 1 && between(s[start - 1], s[start], s[i]))) hist[len]++;
        start = i;
    }
}

// From runs in 8 lines of raw samples.
int view_measure_px(void)
{
    if (!s_on) return s_px = 0;
    uint hist[5] = { 0 };
    const uint64_t end = time_us_64() + 600000u;
    for (uint i = 0; i < 8; i++) {
        s_grab_done = false;
        s_grab_line = s_cfg.y0 + 21u + i * 25u;
        while (!s_grab_done)
            if (time_us_64() > end) { s_grab_line = 0; return s_px = 0; }
        runs(s_grab, s_cfg.w, hist);
    }
    const uint total = hist[1] + hist[2] + hist[3] + hist[4];
    uint spp = 0;
    for (uint k = 1; k <= 4 && !spp && total >= 40u; k++)
        if (hist[k] * 20u >= total) spp = k;
    return s_px = spp ? (int)(s_cfg.w / spp) : 0;
}

int view_px(void) { return s_px; }
