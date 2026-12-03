#ifndef RGB2DVI_LIVECAP_H
#define RGB2DVI_LIVECAP_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/types.h"

#define LIVECAP_MAX 3072u  // samples (path A) or words (path B) per line

// Line 1 = the first after VSOUT. Samples R << 12 | G << 6 | B, HSOUT/VSOUT in
// bits 18/19. Runs in the DMA interrupt, from RAM, within a line.
typedef void (*livecap_line_fn)(uint line, const uint32_t *s);

void livecap_init(void);

// fn for every line from the first vsync on; frames = 0 runs until
// livecap_stop(). False when x0 + w is over LIVECAP_MAX.
bool livecap_start(uint x0, uint w, livecap_line_fn fn, uint frames);
void livecap_stop(void);
bool livecap_running(void);
uint livecap_frames(void);

// Samples were lost since the start: the RX FIFO filled, or the interrupt
// came a line late.
bool livecap_overrun(void);

// (Path B experiment): the PIO packs RGB565, two pixels per word (x0, w even).
// Needs linecap_deinit() first. Stops the capture.
void livecap_set_pack565(bool on);
bool livecap_pack565(void);

// Counters since livecap_stats_reset() (or the start).
typedef struct {
    uint32_t lines, frames;
    uint32_t late;          // interrupts that found both channels finished
    uint32_t stalls;        // interrupts that found the RX FIFO had stalled
    uint32_t cyc_max;       // line handler, callback included, in sysclk cycles
    uint64_t cyc_sum;
    // Last 8 fields (interlace probe): lines, vsync width, vsync after line start.
    uint32_t nfield;
    uint16_t flen[8];
    uint8_t  vsw[8];
    bool     vmid[8];
} livecap_stats_t;
void livecap_stats(livecap_stats_t *s);
void livecap_stats_reset(void);

#endif
