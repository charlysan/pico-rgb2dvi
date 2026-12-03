#ifndef RGB2DVI_FRAMECAP_H
#define RGB2DVI_FRAMECAP_H

#include <stdint.h>
#include "pico/types.h"

typedef struct {
    uint x0, w, y0, h;      // w samples from x0 of lines y0 + 1 .. y0 + h after vsync
    uint row_bytes;         // set by framecap_grab
    const uint8_t *data;
} framecap_t;

typedef enum { FRAMECAP_OK, FRAMECAP_NO_SIGNAL, FRAMECAP_TOO_BIG, FRAMECAP_SHORT,
               FRAMECAP_OVERRUN } framecap_err_t;

// One frame, 18 bits per pixel packed, in the video pool (scanout paused):
// call video_resume() when done.
framecap_err_t framecap_grab(framecap_t *f);

const char *framecap_err_str(framecap_err_t e);

#endif
