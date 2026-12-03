#include <string.h>
#include <strings.h>
#include "pico/stdlib.h"
#include "board.h"
#include "tvp7002.h"

#define POWER_UP_US  5000u      // reset at least 5 ms after power-up
#define RESET_LOW_US 10u        // min 1 us
#define RELEASE_US   1000u

void tvp_init(void)
{
    gpio_init(PIN_RESETB);
    gpio_put(PIN_RESETB, 0);
    gpio_set_dir(PIN_RESETB, GPIO_OUT);
    tvp_i2c_init(100);
}

bool tvp_in_reset(void) { return !gpio_get(PIN_RESETB); }

void tvp_reset_hold(bool low)
{
    if (low) {
        gpio_put(PIN_RESETB, 0);
        return;
    }
    sleep_until(from_us_since_boot(POWER_UP_US));
    gpio_put(PIN_RESETB, 1);
    sleep_us(RELEASE_US);
}

void tvp_reset(void)
{
    tvp_reset_hold(true);
    sleep_us(RESET_LOW_US);
    tvp_reset_hold(false);
}

int tvp_reg_get(uint8_t sub, uint8_t *v) { return tvp_i2c_read(sub, v, 1); }
int tvp_reg_set(uint8_t sub, uint8_t v)  { return tvp_i2c_write(sub, &v, 1); }

static uint32_t part_mask(const tvp_part_t *p) { return (1u << (p->msb - p->lsb + 1u)) - 1u; }

static uint32_t part_get(const tvp_part_t *p, uint8_t r)
{
    return ((uint32_t)r >> p->lsb & part_mask(p)) << p->shift;
}

// A field from a buffer of consecutive registers starting at base.
static uint32_t extract(tvp_field_t f, const uint8_t *buf, uint8_t base)
{
    uint32_t v = 0;
    for (uint i = 0; i < tvp_fields[f].nparts; i++) {
        const tvp_part_t *p = &tvp_fields[f].part[i];
        v |= part_get(p, buf[p->sub - base]);
    }
    return v;
}

int tvp_field_get(tvp_field_t f, uint32_t *v)
{
    *v = 0;
    for (uint i = 0; i < tvp_fields[f].nparts; i++) {
        const tvp_part_t *p = &tvp_fields[f].part[i];
        uint8_t r;
        const int e = tvp_reg_get(p->sub, &r);
        if (e) return e;
        *v |= part_get(p, r);
    }
    return TVP_OK;
}

int tvp_field_set(tvp_field_t f, uint32_t v)
{
    if (tvp_field_bits(f) < 32 && v >> tvp_field_bits(f)) return TVP_ERR_ARG;
    for (uint i = 0; i < tvp_fields[f].nparts; i++) {
        const tvp_part_t *p = &tvp_fields[f].part[i];
        if (tvp_reg_at(p->sub)->ro) return TVP_ERR_ARG;
        const uint32_t m = part_mask(p) << p->lsb;
        uint8_t r = 0;
        if (m != 0xffu) {
            const int e = tvp_reg_get(p->sub, &r);
            if (e) return e;
        }
        r = (uint8_t)((r & ~m) | ((v >> p->shift) << p->lsb & m));
        const int e = tvp_reg_set(p->sub, r);
        if (e) return e;
    }
    return TVP_OK;
}

int tvp_apply(const tvp_setting_t *s, uint n)
{
    for (uint i = 0; i < n; i++) {
        const int e = tvp_field_set(s[i].f, s[i].v);
        if (e) return e;
    }
    return TVP_OK;
}

static const struct { uint32_t max_hz; uint kvco; } vco[] = {
    { 36000000u, 75 }, { 70000000u, 85 }, { 135000000u, 150 }, { ~0u, 200 },
};

int tvp_set_pll(uint htotal, uint32_t hfreq_hz)
{
    if (!htotal || htotal > 4095) return TVP_ERR_ARG;
    if (!hfreq_hz) {
        tvp_status_t s;
        const int e = tvp_status(&s);
        if (e) return e;
        hfreq_hz = tvp_line_hz(&s);
        if (!hfreq_hz) return TVP_ERR_ARG;
    }
    const uint64_t pclk = (uint64_t)htotal * hfreq_hz;
    uint r = 0;
    while (r < count_of(vco) - 1 && pclk >= vco[r].max_hz) r++;
    uint cp = (40u * vco[r].kvco + htotal / 2u) / htotal;
    if (cp < 1) cp = 1;
    if (cp > 7) cp = 7;

    const tvp_setting_t s[] = {
        { TVP_VCO_RANGE, r }, { TVP_CP_CURRENT, cp }, { TVP_PLL_DIV, htotal },
    };
    return tvp_apply(s, count_of(s));
}

#define SYNC_HV(sel) { TVP_AHSO, 1 }, { TVP_AHSS, 0 }, { TVP_AVSO, 1 }, { TVP_AVSS, 0 }, \
                     { TVP_HS_SEL, sel }, { TVP_VS_SEL, sel }
#define SYNC_CS(sel) { TVP_AHSO, 1 }, { TVP_AHSS, 0 }, { TVP_AVSO, 1 }, { TVP_AVSS, 1 }, \
                     { TVP_HS_SEL, sel }, { TVP_VS_SEL, sel }
#define SYNC_SOG(in) { TVP_AHSO, 1 }, { TVP_AHSS, 1 }, { TVP_AVSO, 1 }, { TVP_AVSS, 1 }, \
                     { TVP_SOG_SEL, in }

static const tvp_setting_t sync_hv_a[] = { SYNC_HV(0) };
static const tvp_setting_t sync_hv_b[] = { SYNC_HV(1) };
static const tvp_setting_t sync_cs_a[] = { SYNC_CS(0) };
static const tvp_setting_t sync_cs_b[] = { SYNC_CS(1) };
static const tvp_setting_t sync_sog1[] = { SYNC_SOG(0) };
static const tvp_setting_t sync_sog3[] = { SYNC_SOG(2) };

static const struct { const char *name; const tvp_setting_t *s; uint n; } syncs[TVP_NSYNC] = {
    [TVP_SYNC_HV_A] = { "hv_a", sync_hv_a, count_of(sync_hv_a) },
    [TVP_SYNC_HV_B] = { "hv_b", sync_hv_b, count_of(sync_hv_b) },
    [TVP_SYNC_CS_A] = { "cs_a", sync_cs_a, count_of(sync_cs_a) },
    [TVP_SYNC_CS_B] = { "cs_b", sync_cs_b, count_of(sync_cs_b) },
    [TVP_SYNC_SOG1] = { "sog1", sync_sog1, count_of(sync_sog1) },
    [TVP_SYNC_SOG3] = { "sog3", sync_sog3, count_of(sync_sog3) },
};

const char *tvp_sync_name(tvp_sync_t s) { return s < TVP_NSYNC ? syncs[s].name : ""; }

int tvp_set_sync_source(tvp_sync_t s)
{
    if (s >= TVP_NSYNC) return TVP_ERR_ARG;
    return tvp_apply(syncs[s].s, syncs[s].n);
}

static const char *const inputs[TVP_NIN] = { "scart", "idc", "de15" };

const char *tvp_input_name(tvp_input_t in) { return in < TVP_NIN ? inputs[in] : ""; }

int tvp_select_input(tvp_input_t in)
{
    if (in >= TVP_NIN) return TVP_ERR_ARG;
    const tvp_setting_t s[] = { { TVP_R_SEL, in }, { TVP_G_SEL, in }, { TVP_B_SEL, in } };
    return tvp_apply(s, count_of(s));
}

// Rows drive the G, R, B outputs; columns are the G, B, R inputs (Y, Pb, Pr).
// 16-bit two's complement, 2000h = 1.0.
#define CSC(g1, g2, g3, r1, r2, r3, b1, b2, b3) \
    { TVP_CSC1, g1 }, { TVP_CSC2, g2 }, { TVP_CSC3, g3 }, \
    { TVP_CSC4, r1 }, { TVP_CSC5, r2 }, { TVP_CSC6, r3 }, \
    { TVP_CSC7, b1 }, { TVP_CSC8, b2 }, { TVP_CSC9, b3 }

static const tvp_setting_t fmt_rgb[] = {
    { TVP_CSC_EN, 0 },
    { TVP_B_CLAMP_SEL, 0 }, { TVP_G_CLAMP_SEL, 0 }, { TVP_R_CLAMP_SEL, 0 },
};
static const tvp_setting_t fmt_ypbpr[] = {
    { TVP_B_CLAMP_SEL, 1 }, { TVP_G_CLAMP_SEL, 0 }, { TVP_R_CLAMP_SEL, 1 },
    CSC(0x2000, 0xF4FD, 0xE926,     // Rec. 601
        0x2000, 0x0000, 0x2CE5,
        0x2000, 0x38BC, 0x0000),
    { TVP_CSC_EN, 1 },
};

static const struct { const char *name; const tvp_setting_t *s; uint n; } fmts[TVP_NFMT] = {
    [TVP_FMT_RGB]   = { "rgb",   fmt_rgb,   count_of(fmt_rgb) },
    [TVP_FMT_YPBPR] = { "ypbpr", fmt_ypbpr, count_of(fmt_ypbpr) },
};

const char *tvp_fmt_name(tvp_fmt_t f) { return f < TVP_NFMT ? fmts[f].name : ""; }

int tvp_set_format(tvp_fmt_t f)
{
    if (f >= TVP_NFMT) return TVP_ERR_ARG;
    return tvp_apply(fmts[f].s, fmts[f].n);
}

int tvp_get_format(tvp_fmt_t *f)
{
    uint32_t v;
    const int e = tvp_field_get(TVP_CSC_EN, &v);
    *f = v ? TVP_FMT_YPBPR : TVP_FMT_RGB;
    return e;
}

#define STATUS_FIRST TVP_REG_SYNC_STATUS
#define STATUS_LAST  TVP_REG_VSYNC_WIDTH

int tvp_status(tvp_status_t *s)
{
    uint8_t b[STATUS_LAST - STATUS_FIRST + 1];
    const int e = tvp_i2c_read(STATUS_FIRST, b, sizeof b);
    if (e) return e;
    s->raw             = b[0];
    s->hsd             = extract(TVP_HSD, b, STATUS_FIRST);
    s->ahs             = extract(TVP_AHS, b, STATUS_FIRST);
    s->ihspd           = extract(TVP_IHSPD, b, STATUS_FIRST);
    s->vsd             = extract(TVP_VSD, b, STATUS_FIRST);
    s->avs             = extract(TVP_AVS, b, STATUS_FIRST);
    s->vspd            = extract(TVP_VSPD, b, STATUS_FIRST);
    s->sogd            = extract(TVP_SOGD, b, STATUS_FIRST);
    s->lines_per_frame = extract(TVP_LINES_PER_FRAME, b, STATUS_FIRST);
    s->clocks_per_line = extract(TVP_CLOCKS_PER_LINE, b, STATUS_FIRST);
    s->hsync_width     = extract(TVP_HSYNC_WIDTH, b, STATUS_FIRST);
    s->vsync_width     = extract(TVP_VSYNC_WIDTH, b, STATUS_FIRST);
    s->progressive     = extract(TVP_PI_DETECT, b, STATUS_FIRST);
    s->ext_ref         = extract(TVP_CLK_SEL, b, STATUS_FIRST);
    return TVP_OK;
}

uint32_t tvp_line_hz(const tvp_status_t *s)
{
    return s->ext_ref && s->clocks_per_line ? TVP_REFCLK_HZ / s->clocks_per_line : 0;
}

// Datasheet recommendations for RGB from 15 kHz sources and PC graphics.
#define INIT \
    { TVP_CLK_SEL, 1 }, { TVP_PCLK_SEL, 1 }, \
    { TVP_B_CLAMP_SEL, 0 }, { TVP_G_CLAMP_SEL, 0 }, { TVP_R_CLAMP_SEL, 0 }, \
    { TVP_CLAMP_START, 0x06 }, { TVP_CLAMP_WIDTH, 0x10 }, { TVP_ALC_PLACEMENT, 0x18 }, \
    { TVP_MAC_EN, 0 }, { TVP_LINE_LEN_TOL, 6 }, { TVP_SYNC_SEP_THOLD, 0x40 }, \
    { TVP_PRE_COAST, 1 }, { TVP_POST_COAST, 0 }, \
    { TVP_OUTPUT_EN, 0 }

static const tvp_setting_t preset_init[] = { INIT };
static const tvp_setting_t preset_240p[] = {
    INIT, { TVP_VCO_RANGE, 0 }, { TVP_CP_CURRENT, 3 }, { TVP_PLL_DIV, 858 },
};
static const tvp_setting_t preset_md320[] = {
    INIT, { TVP_VCO_RANGE, 0 }, { TVP_CP_CURRENT, 4 }, { TVP_PLL_DIV, 855 },
};

const tvp_preset_t tvp_presets[] = {
    { "init", "27 MHz ref, RGB bottom clamp, PC/SDTV clamp and ALC, outputs on",
      preset_init, count_of(preset_init) },
    { "240p", "init + PLL 858 at 15.7 kHz (13.5 MHz)", preset_240p, count_of(preset_240p) },
    { "md320", "init + PLL 855: Genesis H40, 2 samples per pixel", preset_md320, count_of(preset_md320) },
};
const uint tvp_npresets = count_of(tvp_presets);

int tvp_preset(const char *name)
{
    for (uint i = 0; i < tvp_npresets; i++)
        if (!strcasecmp(name, tvp_presets[i].name))
            return tvp_apply(tvp_presets[i].settings, tvp_presets[i].n);
    return TVP_ERR_ARG;
}
