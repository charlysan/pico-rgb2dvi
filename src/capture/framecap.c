#include <string.h>
#include "pico/stdlib.h"
#include "video.h"
#include "livecap.h"
#include "framecap.h"

static uint8_t *pool;
static uint y0, h, w, row_bytes, last;

static void __not_in_flash_func(pack)(uint line, const uint32_t *s)
{
    if (line <= y0 || line > y0 + h) return;
    uint8_t *d = pool + (line - y0 - 1u) * row_bytes;
    uint x = 0;
    for (; x + 4u <= w; x += 4u, d += 9) {      // 4 pixels = 72 bits = 9 bytes
        const uint32_t a = s[x] & 0x3ffffu, b = s[x + 1] & 0x3ffffu;
        const uint32_t c = s[x + 2] & 0x3ffffu, e = s[x + 3] & 0x3ffffu;
        const uint32_t lo = a | b << 18, hi = b >> 14 | c << 4 | e << 22;
        memcpy(d, &lo, 4);
        memcpy(d + 4, &hi, 4);
        d[8] = (uint8_t)(e >> 10);
    }
    uint64_t acc = 0;
    uint bits = 0;
    for (; x < w; x++) {
        acc |= (uint64_t)(s[x] & 0x3ffffu) << bits;
        bits += 18u;
        while (bits >= 8u) {
            *d++ = (uint8_t)acc;
            acc >>= 8;
            bits -= 8u;
        }
    }
    if (bits) *d = (uint8_t)acc;
    last = line;
}

#define TIMEOUT_MS 200u        // the first vsync, then one whole frame, at 50 Hz or more

framecap_err_t framecap_grab(framecap_t *f)
{
    f->row_bytes = (f->w * 18u + 7u) / 8u;
    if (!f->w || !f->h || f->x0 + f->w > LIVECAP_MAX || f->row_bytes * f->h > VIDEO_POOL)
        return FRAMECAP_TOO_BIG;

    pool = video_pause();
    y0 = f->y0, h = f->h, w = f->w, row_bytes = f->row_bytes, last = 0;
    f->data = pool;

    livecap_start(f->x0, f->w, pack, 1);
    const absolute_time_t end = make_timeout_time_ms(TIMEOUT_MS);
    while (livecap_running() && !time_reached(end)) tight_loop_contents();
    if (livecap_running()) {
        livecap_stop();
        return FRAMECAP_NO_SIGNAL;
    }
    if (livecap_overrun()) return FRAMECAP_OVERRUN;
    return last == y0 + h ? FRAMECAP_OK : FRAMECAP_SHORT;
}

const char *framecap_err_str(framecap_err_t e)
{
    switch (e) {
    case FRAMECAP_OK:        return "ok";
    case FRAMECAP_NO_SIGNAL: return "no signal";
    case FRAMECAP_TOO_BIG:   return "window too big or empty";
    case FRAMECAP_OVERRUN:   return "overrun, samples lost";
    default:                 return "frame has fewer lines than y0 + h";
    }
}
