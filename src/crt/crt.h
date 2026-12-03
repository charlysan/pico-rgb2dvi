#ifndef RGB2DVI_CRT_H
#define RGB2DVI_CRT_H

#include <stdbool.h>
#include "pico/types.h"

// CRT filters, global (not per profile), stored as `V crt`.
void crt_init(void);
uint crt_scan(void);                // 0 off, 1-4: 25, 50, 75, 100 %
bool crt_top(void);                 // the first line of each pair dimmed
const char *crt_scan_name(uint v);
void crt_set_scan(uint v);          // live; crt_save() stores
void crt_set_top(bool on);
uint crt_boost(void);               // 0 off, 1-3
void crt_set_boost(uint v);
uint crt_blend(void);               // 0 off, 1 plain, 2 dither
const char *crt_blend_name(uint v);
void crt_set_blend(uint v);
bool crt_save(void);                // if changed
void cmd_crt(int argc, char **argv);

#endif
