#include <string.h>
#include <math.h>
#include "pico/stdlib.h"
#include "lut.h"

const uint8_t lut_out_max[LUT_NKIND][3] = { { 7, 7, 3 }, { 31, 63, 31 } };
uint8_t  lut_rg332[4096], lut_b332[64];
uint16_t lut_rg565[4096], lut_b565[64];

static uint8_t tab[LUT_NKIND][3][64];   // as given, kept for boost changes
static uint s_boost;                    // 0 off, 1-3: gamma 1.15, 1.3, 1.45 on the outputs

uint lut_kind(video_fmt_t f) { return f == VIDEO_RGB332 ? LUT_332 : LUT_565; }

// Each output through the boost curve max * (v / max)^(1 / g).
static void build(uint k)
{
    uint8_t t[3][64];
    for (uint c = 0; c < 3; c++) {
        const uint m = lut_out_max[k][c];
        const float e = 1.0f / (1.0f + 0.15f * (float)s_boost);
        for (uint v = 0; v < 64; v++)
            t[c][v] = s_boost ? (uint8_t)lroundf((float)m * powf((float)tab[k][c][v] / (float)m, e)) : tab[k][c][v];
    }
    for (uint i = 0; i < 4096; i++) {
        const uint r = i >> 6, g = i & 63u;
        if (k == LUT_332) lut_rg332[i] = (uint8_t)(t[0][r] << 5 | t[1][g] << 2);
        else              lut_rg565[i] = (uint16_t)(t[0][r] << 11 | t[1][g] << 5);
    }
    for (uint b = 0; b < 64; b++) {
        if (k == LUT_332) lut_b332[b] = t[2][b];
        else              lut_b565[b] = t[2][b];
    }
}

void lut_set_tables(uint kind, const uint8_t t[3][64])
{
    if (kind >= LUT_NKIND) return;
    memcpy(tab[kind], t, sizeof tab[kind]);
    build(kind);
}

void lut_set_boost(uint level)
{
    s_boost = level <= 3u ? level : 0u;
    for (uint k = 0; k < LUT_NKIND; k++) build(k);
}
