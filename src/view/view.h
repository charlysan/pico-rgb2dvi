#ifndef RGB2DVI_VIEW_H
#define RGB2DVI_VIEW_H

#include <stdbool.h>
#include <stdint.h>
#include "video.h"

// Live render: every captured line through the quantization lookups into the framebuffer.
typedef struct {
    uint x0, y0, w;             // samples from HSOUT, lines from VSOUT, w a multiple of 8
    video_fmt_t format;         // rgb332-640, rgb565-320, rgb565-640
    uint pick;                  // rgb565-320: which sample of each pair
    bool dbl;                   // double buffering where two fit
} view_cfg_t;

bool view_start(const view_cfg_t *c);  // false if the window or format isn't usable
void view_stop(void);
bool view_running(void);
const view_cfg_t *view_cfg(void);
const uint8_t *view_shown(void);       // the buffer on screen

void view_set_blend(uint mode);        // 0 off, 1 plain, 2 dither

// Source pixels across the window (blocks 0.15 s), 0 if unknown.
// view_px(): the last result, -1 if none yet.
int view_measure_px(void);
int view_px(void);

#endif
