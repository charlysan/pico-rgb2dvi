#ifndef RGB2DVI_REPORT_H
#define RGB2DVI_REPORT_H

#include <stdbool.h>
#include <stddef.h>
#include "pico/types.h"

typedef struct {
    const char *const *cmds;            // console lines; their output is report.txt
    uint ncmds;
    uint x0, w, y0, h;                  // raw frame window, as `dump`
    uint frames;                        // frameN.bin
    uint (*phase_get)(void);            // NULL: no sweep.bin
    void (*phase_set)(uint);
    uint sweep_h;                       // lines per sweep grab, mid window
} report_cfg_t;

// rgb2dvi/reports/<prefix>-NNN/ on the SD card: report.txt, shot.bmp, frames, sweep.
bool report_write(const char *prefix, const report_cfg_t *c, char *dir, size_t size);

#endif
