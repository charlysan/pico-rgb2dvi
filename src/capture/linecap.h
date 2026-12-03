#ifndef RGB2DVI_LINECAP_H
#define RGB2DVI_LINECAP_H

#include <stdint.h>
#include "pico/types.h"

#define LINECAP_MAX 2048

#define LINECAP_R(w) ((w) >> 12 & 0x3fu)
#define LINECAP_G(w) ((w) >> 6 & 0x3fu)
#define LINECAP_B(w) ((w) & 0x3fu)

typedef enum {
    LINECAP_OK,
    LINECAP_NO_VSYNC,       // stage where it timed out
    LINECAP_NO_HSYNC,
    LINECAP_NO_DATACLK,
    LINECAP_OVERRUN,        // RX FIFO was full: samples lost
    LINECAP_ARG,
} linecap_err_t;

void linecap_init(void);

// Frees the PIO program, state machine and DMA channel (for experiments that
// need pio0's instruction memory); linecap_init() takes them again.
void linecap_deinit(void);

// n pixels of line `line` (1 = the first line after VSOUT ends), from the
// HSOUT leading edge. Blocks for at most timeout_ms.
linecap_err_t linecap_grab(uint line, uint n, uint32_t *buf, uint timeout_ms);

const char *linecap_err_str(linecap_err_t e);

#endif
