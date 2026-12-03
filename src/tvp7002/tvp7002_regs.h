#ifndef RGB2DVI_TVP7002_REGS_H
#define RGB2DVI_TVP7002_REGS_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/types.h"

// Console names are these in lower case.

// X(name, subaddress, access, reset)
#define TVP_REGS(X) \
    X(CHIP_REV,          0x00, RO, 0x02) \
    X(HPLL_DIV_MSB,      0x01, RW, 0x67) \
    X(HPLL_DIV_LSB,      0x02, RW, 0x20) \
    X(HPLL_CTRL,         0x03, RW, 0xA8) \
    X(HPLL_PHASE,        0x04, RW, 0x80) \
    X(CLAMP_START,       0x05, RW, 0x32) \
    X(CLAMP_WIDTH,       0x06, RW, 0x20) \
    X(HSOUT_WIDTH,       0x07, RW, 0x20) \
    X(B_FINE_GAIN,       0x08, RW, 0x00) \
    X(G_FINE_GAIN,       0x09, RW, 0x00) \
    X(R_FINE_GAIN,       0x0A, RW, 0x00) \
    X(B_FINE_OFFSET_MSB, 0x0B, RW, 0x80) \
    X(G_FINE_OFFSET_MSB, 0x0C, RW, 0x80) \
    X(R_FINE_OFFSET_MSB, 0x0D, RW, 0x80) \
    X(SYNC_CTRL1,        0x0E, RW, 0x5B) \
    X(HPLL_CLAMP_CTRL,   0x0F, RW, 0x2E) \
    X(SOG_THOLD,         0x10, RW, 0x5D) \
    X(SYNC_SEP_THOLD,    0x11, RW, 0x20) \
    X(HPLL_PRE_COAST,    0x12, RW, 0x00) \
    X(HPLL_POST_COAST,   0x13, RW, 0x00) \
    X(SYNC_STATUS,       0x14, RO, 0x00) \
    X(OUTPUT_FMT,        0x15, RW, 0x04) \
    X(MISC_CTRL1,        0x16, RW, 0x11) \
    X(MISC_CTRL2,        0x17, RW, 0x03) \
    X(MISC_CTRL3,        0x18, RW, 0x00) \
    X(INPUT_MUX1,        0x19, RW, 0x00) \
    X(INPUT_MUX2,        0x1A, RW, 0xC2) \
    X(BG_COARSE_GAIN,    0x1B, RW, 0x77) \
    X(R_COARSE_GAIN,     0x1C, RW, 0x07) \
    X(FINE_OFFSET_LSB,   0x1D, RW, 0x00) \
    X(B_COARSE_OFFSET,   0x1E, RW, 0x10) \
    X(G_COARSE_OFFSET,   0x1F, RW, 0x10) \
    X(R_COARSE_OFFSET,   0x20, RW, 0x10) \
    X(HSOUT_START,       0x21, RW, 0x0D) \
    X(MISC_CTRL4,        0x22, RW, 0x08) \
    X(B_ALC_OUT_LSB,     0x23, RO, 0x00) \
    X(G_ALC_OUT_LSB,     0x24, RO, 0x00) \
    X(R_ALC_OUT_LSB,     0x25, RO, 0x00) \
    X(ALC_EN,            0x26, RW, 0x80) \
    X(ALC_OUT_MSB,       0x27, RO, 0x00) \
    X(ALC_FILTER,        0x28, RW, 0x53) \
    X(RSVD_29,           0x29, RW, 0x08) \
    X(FINE_CLAMP_CTRL,   0x2A, RW, 0x07) \
    X(POWER_CTRL,        0x2B, RW, 0x00) \
    X(ADC_SETUP,         0x2C, RW, 0x50) \
    X(COARSE_CLAMP_CTRL, 0x2D, RW, 0x00) \
    X(SOG_CLAMP,         0x2E, RW, 0x80) \
    X(RGB_COARSE_CLAMP,  0x2F, RW, 0x8C) \
    X(SOG_COARSE_CLAMP,  0x30, RW, 0x04) \
    X(ALC_PLACEMENT,     0x31, RW, 0x5A) \
    X(RSVD_32,           0x32, RW, 0x18) \
    X(RSVD_33,           0x33, RW, 0x60) \
    X(MV_STRIP_WIDTH,    0x34, RW, 0x03) \
    X(VSYNC_ALIGN,       0x35, RW, 0x10) \
    X(SYNC_BYPASS,       0x36, RW, 0x00) \
    X(LINES_FRAME_LSB,   0x37, RO, 0x00) \
    X(LINES_FRAME_MSB,   0x38, RO, 0x00) \
    X(CLOCKS_LINE_LSB,   0x39, RO, 0x00) \
    X(CLOCKS_LINE_MSB,   0x3A, RO, 0x00) \
    X(HSYNC_WIDTH,       0x3B, RO, 0x00) \
    X(VSYNC_WIDTH,       0x3C, RO, 0x00) \
    X(LINE_LEN_TOL,      0x3D, RW, 0x03) \
    X(RSVD_3E,           0x3E, RW, 0x04) \
    X(VIDEO_BW,          0x3F, RW, 0x00) \
    X(AVID_START_LSB,    0x40, RW, 0x2C) \
    X(AVID_START_MSB,    0x41, RW, 0x01) \
    X(AVID_STOP_LSB,     0x42, RW, 0x2C) \
    X(AVID_STOP_MSB,     0x43, RW, 0x06) \
    X(VBLK_START0,       0x44, RW, 0x05) \
    X(VBLK_START1,       0x45, RW, 0x05) \
    X(VBLK_DUR0,         0x46, RW, 0x1E) \
    X(VBLK_DUR1,         0x47, RW, 0x1E) \
    X(FBIT_START0,       0x48, RW, 0x00) \
    X(FBIT_START1,       0x49, RW, 0x00) \
    X(CSC1_LSB,          0x4A, RW, 0xE3) \
    X(CSC1_MSB,          0x4B, RW, 0x16) \
    X(CSC2_LSB,          0x4C, RW, 0x4F) \
    X(CSC2_MSB,          0x4D, RW, 0x02) \
    X(CSC3_LSB,          0x4E, RW, 0xCE) \
    X(CSC3_MSB,          0x4F, RW, 0x06) \
    X(CSC4_LSB,          0x50, RW, 0xAB) \
    X(CSC4_MSB,          0x51, RW, 0xF3) \
    X(CSC5_LSB,          0x52, RW, 0x00) \
    X(CSC5_MSB,          0x53, RW, 0x10) \
    X(CSC6_LSB,          0x54, RW, 0x55) \
    X(CSC6_MSB,          0x55, RW, 0xFC) \
    X(CSC7_LSB,          0x56, RW, 0x78) \
    X(CSC7_MSB,          0x57, RW, 0xF1) \
    X(CSC8_LSB,          0x58, RW, 0x88) \
    X(CSC8_MSB,          0x59, RW, 0xFE) \
    X(CSC9_LSB,          0x5A, RW, 0x00) \
    X(CSC9_MSB,          0x5B, RW, 0x10) \
    X(RSVD_5C,           0x5C, RW, 0x00) \
    X(RSVD_5D,           0x5D, RW, 0x00)

// F(name, sub, msb, lsb)
// F2(name, sub, msb, lsb, shift, sub, msb, lsb, shift): two registers, in order.
#define TVP_FIELDS(F, F2) \
    F (CHIP_REV,        0x00, 7, 0) \
    F2(PLL_DIV,         0x01, 7, 0, 4,  0x02, 7, 4, 0) \
    F (VCO_RANGE,       0x03, 7, 6) \
    F (CP_CURRENT,      0x03, 5, 3) \
    F (PHASE,           0x04, 7, 3) \
    F (DIV2,            0x04, 0, 0) \
    F (CLAMP_START,     0x05, 7, 0) \
    F (CLAMP_WIDTH,     0x06, 7, 0) \
    F (HSOUT_WIDTH,     0x07, 7, 0) \
    F (B_FINE_GAIN,     0x08, 7, 0) \
    F (G_FINE_GAIN,     0x09, 7, 0) \
    F (R_FINE_GAIN,     0x0A, 7, 0) \
    F2(B_FINE_OFFSET,   0x0B, 7, 0, 2,  0x1D, 1, 0, 0) \
    F2(G_FINE_OFFSET,   0x0C, 7, 0, 2,  0x1D, 3, 2, 0) \
    F2(R_FINE_OFFSET,   0x0D, 7, 0, 2,  0x1D, 5, 4, 0) \
    F (HSPO,            0x0E, 7, 7) \
    F (HSIP,            0x0E, 6, 6) \
    F (HSOP,            0x0E, 5, 5) \
    F (AHSO,            0x0E, 4, 4) \
    F (AHSS,            0x0E, 3, 3) \
    F (VSOP,            0x0E, 2, 2) \
    F (AVSO,            0x0E, 1, 1) \
    F (AVSS,            0x0E, 0, 0) \
    F (CF,              0x0F, 7, 7) \
    F (CP,              0x0F, 6, 6) \
    F (CS,              0x0F, 5, 5) \
    F (CPO,             0x0F, 4, 4) \
    F (CPC,             0x0F, 3, 3) \
    F (SMO,             0x0F, 2, 2) \
    F (FCPD,            0x0F, 1, 1) \
    F (ADC_TEST,        0x0F, 0, 0) \
    F (SOG_THOLD,       0x10, 7, 3) \
    F (B_CLAMP_SEL,     0x10, 2, 2) \
    F (G_CLAMP_SEL,     0x10, 1, 1) \
    F (R_CLAMP_SEL,     0x10, 0, 0) \
    F (SYNC_SEP_THOLD,  0x11, 7, 0) \
    F (PRE_COAST,       0x12, 7, 0) \
    F (POST_COAST,      0x13, 7, 0) \
    F (HSD,             0x14, 7, 7) \
    F (AHS,             0x14, 6, 6) \
    F (IHSPD,           0x14, 5, 5) \
    F (VSD,             0x14, 4, 4) \
    F (AVS,             0x14, 3, 3) \
    F (VSPD,            0x14, 2, 2) \
    F (SOGD,            0x14, 1, 1) \
    F (ICPD,            0x14, 0, 0) \
    F (CODE_RANGE,      0x15, 6, 5) \
    F (CLAMP_REF,       0x15, 3, 3) \
    F (CBCR_ORDER,      0x15, 2, 2) \
    F (OUT_422,         0x15, 1, 1) \
    F (SYNC_EN,         0x15, 0, 0) \
    F (CBCR_ALIGN,      0x16, 4, 4) \
    F (PLL_PD,          0x16, 1, 1) \
    F (STRTB,           0x16, 0, 0) \
    F (TEST_OUT,        0x17, 6, 4) \
    F (SOG_EN,          0x17, 1, 1) \
    F (OUTPUT_EN,       0x17, 0, 0) \
    F (BLANK_EN,        0x18, 5, 5) \
    F (CSC_EN,          0x18, 4, 4) \
    F (FID_POL,         0x18, 2, 2) \
    F (SOG_POL,         0x18, 1, 1) \
    F (CLK_POL,         0x18, 0, 0) \
    F (SOG_SEL,         0x19, 7, 6) \
    F (R_SEL,           0x19, 5, 4) \
    F (G_SEL,           0x19, 3, 2) \
    F (B_SEL,           0x19, 1, 0) \
    F (SOG_LPF,         0x1A, 7, 6) \
    F (CLP_LPF,         0x1A, 5, 4) \
    F (CLK_SEL,         0x1A, 3, 3) \
    F (VS_SEL,          0x1A, 2, 2) \
    F (PCLK_SEL,        0x1A, 1, 1) \
    F (HS_SEL,          0x1A, 0, 0) \
    F (G_COARSE_GAIN,   0x1B, 7, 4) \
    F (B_COARSE_GAIN,   0x1B, 3, 0) \
    F (R_COARSE_GAIN,   0x1C, 3, 0) \
    F (B_COARSE_OFFSET, 0x1E, 5, 0) \
    F (G_COARSE_OFFSET, 0x1F, 5, 0) \
    F (R_COARSE_OFFSET, 0x20, 5, 0) \
    F (HSOUT_START,     0x21, 7, 0) \
    F (SP_RESET,        0x22, 7, 7) \
    F (YADJ_DELAY,      0x22, 6, 4) \
    F (MAC_EN,          0x22, 3, 3) \
    F (COAST_DIS,       0x22, 2, 2) \
    F (VS_SELECT,       0x22, 1, 1) \
    F (VS_BYPASS,       0x22, 0, 0) \
    F2(B_ALC_OUT,       0x27, 1, 0, 8,  0x23, 7, 0, 0) \
    F2(G_ALC_OUT,       0x27, 3, 2, 8,  0x24, 7, 0, 0) \
    F2(R_ALC_OUT,       0x27, 5, 4, 8,  0x25, 7, 0, 0) \
    F (ALC_EN,          0x26, 7, 7) \
    F (NSV,             0x28, 6, 3) \
    F (NSH,             0x28, 2, 0) \
    F (CM_OFFSET,       0x2A, 7, 7) \
    F (FINE_SWSEL,      0x2A, 4, 3) \
    F (FINE_GB,         0x2A, 1, 1) \
    F (FINE_R,          0x2A, 0, 0) \
    F (PD_SOG,          0x2B, 6, 6) \
    F (PD_SLICER,       0x2B, 5, 5) \
    F (PD_REF,          0x2B, 4, 4) \
    F (PD_CURRENT,      0x2B, 3, 3) \
    F (PD_ADC_B,        0x2B, 2, 2) \
    F (PD_ADC_G,        0x2B, 1, 1) \
    F (PD_ADC_R,        0x2B, 0, 0) \
    F (ADC_BIAS,        0x2C, 7, 4) \
    F (TRIM_CLAMP,      0x2C, 3, 0) \
    F (CCCLP_CUR_CH1,   0x2D, 7, 6) \
    F (COARSE_B,        0x2D, 2, 2) \
    F (COARSE_G,        0x2D, 1, 1) \
    F (COARSE_R,        0x2D, 0, 0) \
    F (SOG_CE,          0x2E, 7, 7) \
    F (CCCLP_CUR_SOG,   0x2E, 6, 5) \
    F (RGB_LEAKAGE,     0x2F, 5, 0) \
    F (SOG_LEAKAGE,     0x30, 5, 0) \
    F (ALC_PLACEMENT,   0x31, 7, 0) \
    F (MV_STRIP_WIDTH,  0x34, 7, 0) \
    F (VSYNC_ALIGN,     0x35, 7, 0) \
    F (VS_INV,          0x36, 3, 3) \
    F (HS_INV,          0x36, 2, 2) \
    F (VS_BP,           0x36, 1, 1) \
    F (HS_BP,           0x36, 0, 0) \
    F2(LINES_PER_FRAME, 0x38, 3, 0, 8,  0x37, 7, 0, 0) \
    F (MAC_DETECT,      0x38, 6, 6) \
    F (PI_DETECT,       0x38, 5, 5) \
    F2(CLOCKS_PER_LINE, 0x3A, 3, 0, 8,  0x39, 7, 0, 0) \
    F (HSYNC_WIDTH,     0x3B, 7, 0) \
    F (VSYNC_WIDTH,     0x3C, 4, 0) \
    F (LINE_LEN_TOL,    0x3D, 6, 0) \
    F (BW_SELECT,       0x3F, 3, 0) \
    F2(AVID_START,      0x40, 7, 0, 0,  0x41, 4, 0, 8) \
    F (AVID_ACTIVE,     0x41, 5, 5) \
    F2(AVID_STOP,       0x42, 7, 0, 0,  0x43, 4, 0, 8) \
    F (VBLK_START0,     0x44, 7, 0) \
    F (VBLK_START1,     0x45, 7, 0) \
    F (VBLK_DUR0,       0x46, 7, 0) \
    F (VBLK_DUR1,       0x47, 7, 0) \
    F (FBIT_START0,     0x48, 7, 0) \
    F (FBIT_START1,     0x49, 7, 0) \
    F2(CSC1,            0x4A, 7, 0, 0,  0x4B, 7, 0, 8) \
    F2(CSC2,            0x4C, 7, 0, 0,  0x4D, 7, 0, 8) \
    F2(CSC3,            0x4E, 7, 0, 0,  0x4F, 7, 0, 8) \
    F2(CSC4,            0x50, 7, 0, 0,  0x51, 7, 0, 8) \
    F2(CSC5,            0x52, 7, 0, 0,  0x53, 7, 0, 8) \
    F2(CSC6,            0x54, 7, 0, 0,  0x55, 7, 0, 8) \
    F2(CSC7,            0x56, 7, 0, 0,  0x57, 7, 0, 8) \
    F2(CSC8,            0x58, 7, 0, 0,  0x59, 7, 0, 8) \
    F2(CSC9,            0x5A, 7, 0, 0,  0x5B, 7, 0, 8)

#define TVP_REG_ENUM(n, s, a, r) TVP_REG_##n = s,
typedef enum { TVP_REGS(TVP_REG_ENUM) } tvp_reg_id_t;
#undef TVP_REG_ENUM

#define TVP_FIELD_ENUM(n, ...) TVP_##n,
typedef enum { TVP_FIELDS(TVP_FIELD_ENUM, TVP_FIELD_ENUM) TVP_NFIELDS } tvp_field_t;
#undef TVP_FIELD_ENUM

typedef struct {
    const char *name;
    uint8_t     sub;
    bool        ro;
    uint8_t     reset;
} tvp_reg_t;

typedef struct {
    uint8_t sub, msb, lsb, shift;
} tvp_part_t;

typedef struct {
    const char *name;
    uint8_t     nparts;
    tvp_part_t  part[2];
} tvp_field_info_t;

extern const tvp_reg_t        tvp_regs[];
extern const uint             tvp_nregs;
extern const tvp_field_info_t tvp_fields[TVP_NFIELDS];

// Names match case-insensitively. NULL / -1 when not found.
const tvp_reg_t *tvp_reg_find(const char *name);
const tvp_reg_t *tvp_reg_at(uint8_t sub);
int tvp_field_find(const char *name);

uint tvp_field_bits(tvp_field_t f);

#endif
