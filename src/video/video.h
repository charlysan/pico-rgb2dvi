#ifndef RGB2DVI_VIDEO_H
#define RGB2DVI_VIDEO_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/types.h"

// DVI timing at build time: 0 = 640x480@60, 1 = 640x480 totals 804 x 523
// (59.93 Hz), 2 = 720x576@50.
#ifndef RGB2DVI_DVI_MODE
#define RGB2DVI_DVI_MODE 0
#endif

#if RGB2DVI_DVI_MODE == 2
#define VIDEO_SYSCLK_KHZ 270000
#define VIDEO_W    720u
#define VIDEO_LINES 576u
#else
#define VIDEO_SYSCLK_KHZ 252000
#define VIDEO_W    640u
#define VIDEO_LINES 480u
#endif

#define VIDEO_ROWS 240u     // each row shows on 2 display lines, centred

// Framebuffer format at runtime (default RGB222). video_set_format() waits two
// frames, clears, and drops double buffering if two buffers don't fit.
typedef enum { VIDEO_RGB222, VIDEO_RGB332, VIDEO_RGB565_320, VIDEO_RGB565_640, VIDEO_NFMT } video_fmt_t;
void video_set_format(video_fmt_t f);
video_fmt_t video_format(void);
const char *video_fmt_name(video_fmt_t f);
bool video_fmt_double_fits(video_fmt_t f);
uint video_width(void);             // pixels per row
uint video_stride(void);            // bytes per row

// After the overclock.
void video_init(void);

uint8_t *video_row(uint y);         // buffer 0

// Double buffering: capture writes one buffer and video_show()s it at frame end;
// core1 takes the latest shown. Single: buffer 0 only.
void video_set_double(bool on);
bool video_double(void);
uint8_t *video_buffer(uint i);
void video_show(uint i);           // from RAM, safe in the capture interrupt

// A capture sample (R << 12 | G << 6 | B, 6 bits each) to RGB222: top 2 bits.
static inline uint8_t video_rgb222(uint32_t s)
{
    return (uint8_t)((s >> 12 & 0x30u) | (s >> 8 & 0x0cu) | (s >> 4 & 0x03u));
}
void video_clear(void);

// Scanlines: one line of each pair dimmed 25/50/75 % (1-3) or black (4); 0 off.
void video_set_scanlines(uint level, bool top);

// Frame memory: the framebuffer, lent to frame capture while scanout is
// paused (black output, link stays up). Resume leaves the framebuffer dirty.
#define VIDEO_POOL (384u * 1024u)
// The pool past the largest framebuffer (VIDEO_ROWS x VIDEO_W x 2): never
// shown or captured into, free for core0's scratch (the screenshot rows).
uint8_t *video_spare(uint *bytes);
uint8_t *video_pause(void);
void video_resume(void);
void video_test_bars(void);

// core1, per display line: cycles from taking a TMDS buffer to handing it
// back (encode + OSD), since video_stats_reset(). budget = cycles per line.
typedef struct {
    uint32_t cyc_max, budget;
    uint32_t repeats;       // double: display frames that showed a buffer again
    uint32_t drops;         // double: source frames finished before core1 took the last
    uint32_t late;          // lines libdvi sent as solid red: core1 missed the deadline
    uint64_t cyc_sum, lines;
} video_stats_t;
void video_stats(video_stats_t *s);
void video_stats_reset(void);

// One line of text near the bottom, for ms (0 = until hidden).
void video_osd_show(const char *s, uint ms);
void video_osd_hide(void);
void video_osd_enable(bool on);
bool video_osd_enabled(void);
void video_osd_set_hold(bool on);
bool video_osd_hold(void);

#endif
