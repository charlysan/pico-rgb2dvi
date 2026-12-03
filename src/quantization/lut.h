#ifndef RGB2DVI_LUT_H
#define RGB2DVI_LUT_H

#include <stdint.h>
#include "video.h"

// Quantization lookups, built from the tables: R and G together on 12 bits, B on 6.
enum { LUT_332, LUT_565, LUT_NKIND };
extern const uint8_t lut_out_max[LUT_NKIND][3];
extern uint8_t  lut_rg332[4096], lut_b332[64];
extern uint16_t lut_rg565[4096], lut_b565[64];

#define C332(v) (uint32_t)(lut_rg332[(v) >> 6 & 0xfffu] | lut_b332[(v) & 0x3fu])
#define C565(v) (uint32_t)(lut_rg565[(v) >> 6 & 0xfffu] | lut_b565[(v) & 0x3fu])

uint lut_kind(video_fmt_t f);
void lut_set_tables(uint kind, const uint8_t tab[3][64]);  // 6-bit sample to output step, per channel
void lut_set_boost(uint level);                            // 0 off, 1-3: brighter mid-tones

#endif
