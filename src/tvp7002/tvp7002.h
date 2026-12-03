#ifndef RGB2DVI_TVP7002_H
#define RGB2DVI_TVP7002_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/types.h"
#include "tvp7002_regs.h"
#include "tvp7002_i2c.h"

#define TVP_REFCLK_HZ 27000000u     // X1 on EXT_CLK

// Holds the chip in reset (RESETB low), I2C at 100 kHz.
void tvp_init(void);

// RESETB: low holds the chip in reset. Release waits out the datasheet timing.
void tvp_reset_hold(bool low);
bool tvp_in_reset(void);
void tvp_reset(void);

// All return TVP_OK or a tvp_err_t.
int tvp_reg_get(uint8_t sub, uint8_t *v);
int tvp_reg_set(uint8_t sub, uint8_t v);
int tvp_field_get(tvp_field_t f, uint32_t *v);
int tvp_field_set(tvp_field_t f, uint32_t v);

typedef struct { tvp_field_t f; uint32_t v; } tvp_setting_t;
int tvp_apply(const tvp_setting_t *s, uint n);

// Divider, VCO range and charge pump for htotal pixels per line at the
// line rate hfreq_hz (0: measured, needs clk_sel = 1).
int tvp_set_pll(uint htotal, uint32_t hfreq_hz);

typedef enum { TVP_SYNC_HV_A, TVP_SYNC_HV_B, TVP_SYNC_CS_A, TVP_SYNC_CS_B,
               TVP_SYNC_SOG1, TVP_SYNC_SOG3, TVP_NSYNC } tvp_sync_t;
const char *tvp_sync_name(tvp_sync_t s);
int tvp_set_sync_source(tvp_sync_t s);

// R/G/B input channel: SCART 1, IDC 2, DE-15 3. SOG is the sync source's.
typedef enum { TVP_IN_SCART, TVP_IN_IDC, TVP_IN_DE15, TVP_NIN } tvp_input_t;
const char *tvp_input_name(tvp_input_t in);
int tvp_select_input(tvp_input_t in);

// Input format: clamp levels and the colour space converter.
typedef enum { TVP_FMT_RGB, TVP_FMT_YPBPR, TVP_NFMT } tvp_fmt_t;
const char *tvp_fmt_name(tvp_fmt_t f);
int tvp_set_format(tvp_fmt_t f);
int tvp_get_format(tvp_fmt_t *f);

typedef struct {
    uint8_t  raw;               // 14h, decoded below
    bool     hsd, ahs, ihspd, vsd, avs, vspd, sogd;
    uint     lines_per_frame;
    uint     clocks_per_line;
    uint     hsync_width;
    uint     vsync_width;
    bool     progressive;
    bool     ext_ref;           // clk_sel: counts are in 27 MHz clocks
} tvp_status_t;
int tvp_status(tvp_status_t *s);

// Line rate from clocks per line (27 MHz reference), 0 if unknown.
uint32_t tvp_line_hz(const tvp_status_t *s);

typedef struct {
    const char          *name;
    const char          *help;
    const tvp_setting_t *settings;
    uint                 n;
} tvp_preset_t;
extern const tvp_preset_t tvp_presets[];
extern const uint         tvp_npresets;
int tvp_preset(const char *name);

#endif
