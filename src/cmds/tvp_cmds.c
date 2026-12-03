#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pico/stdlib.h"
#include "tvp7002.h"
#include "tvp_cmds.h"

// Decimal, 0x1A or 1Ah.
static bool parse_num(const char *s, uint32_t *v)
{
    char *end;
    const size_t n = strlen(s);
    if (n > 1 && (s[n - 1] == 'h' || s[n - 1] == 'H')) {
        *v = strtoul(s, &end, 16);
        return end == s + n - 1;
    }
    *v = strtoul(s, &end, 0);
    return *s && !*end;
}

static const char *lower(const char *s)
{
    static char buf[32];
    uint i = 0;
    for (; s[i] && i < sizeof buf - 1; i++) buf[i] = (char)tolower((unsigned char)s[i]);
    buf[i] = '\0';
    return buf;
}

static bool check(int e)
{
    if (e) printf("error: %s\n", tvp_err_str(e));
    return !e;
}

// --- tvp ---

static void print_status(void)
{
    tvp_status_t s;
    if (!check(tvp_status(&s))) return;
    printf("  sync status 14h = %02Xh\n", s.raw);
    printf("    hsync  %s, from %s, polarity %s\n", s.hsd ? "active" : "none",
           s.ahs ? "SOG" : "HSYNC input", s.ihspd ? "+" : "-");
    printf("    vsync  %s, from %s, polarity %s\n", s.vsd ? "active" : "none",
           s.avs ? "sync separator (csync)" : "VSYNC input", s.vspd ? "+" : "-");
    printf("    sog    %s\n", s.sogd ? "active" : "none");
    printf("  lines/frame  %u, %s\n", s.lines_per_frame, s.progressive ? "progressive" : "interlaced");
    printf("  clocks/line  %u (%s ref)\n", s.clocks_per_line, s.ext_ref ? "27 MHz" : "internal");
    const uint32_t h = tvp_line_hz(&s);
    if (h && s.lines_per_frame) {
        const uint32_t v100 = (uint32_t)(TVP_REFCLK_HZ * 100ull / s.clocks_per_line / s.lines_per_frame);
        printf("  rates        H %lu.%02lu kHz, V %lu.%02lu Hz\n",
               (unsigned long)(h / 1000u), (unsigned long)(h % 1000u / 10u),
               (unsigned long)(v100 / 100u), (unsigned long)(v100 % 100u));
    }
    printf("  hsync width  %u clocks, vsync width %u lines\n", s.hsync_width, s.vsync_width);
}

static void print_pll(void)
{
    uint32_t div, r, cp, ph;
    if (!check(tvp_field_get(TVP_PLL_DIV, &div)) || !check(tvp_field_get(TVP_VCO_RANGE, &r))
        || !check(tvp_field_get(TVP_CP_CURRENT, &cp)) || !check(tvp_field_get(TVP_PHASE, &ph)))
        return;
    printf("pll_div %lu, vco_range %lu, cp_current %lu, phase %lu\n",
           (unsigned long)div, (unsigned long)r, (unsigned long)cp, (unsigned long)ph);
}

static void tvp_usage(void)
{
    printf("  tvp reset [0|1]         RESETB low/high, no argument pulses it\n"
           "  tvp rev                 chip revision\n"
           "  tvp status              decoded sync status, line and clock counts\n"
           "  tvp pll [htotal [hz]]   PLL divider, VCO, charge pump; hz = line rate,\n"
           "                          measured if omitted (needs the 27 MHz ref, preset init)\n"
           "  tvp src [name]          sync source, no argument lists them\n"
           "  tvp in [name]           R/G/B input: scart, idc, de15\n"
           "  tvp fmt [rgb|ypbpr]     input format (clamps, colour space converter)\n"
           "  tvp preset [name]       apply a named setup, no argument lists them\n");
}

void cmd_tvp(int argc, char **argv)
{
    const char *a = argc >= 2 ? argv[1] : "";
    if (!strcmp(a, "reset")) {
        if (argc >= 3) tvp_reset_hold(!strcmp(argv[2], "0"));
        else           tvp_reset();
        printf("RESETB %s\n", tvp_in_reset() ? "low (in reset)" : "high (running)");
    } else if (!strcmp(a, "rev")) {
        uint32_t v;
        if (check(tvp_field_get(TVP_CHIP_REV, &v))) printf("chip revision %02lXh\n", (unsigned long)v);
    } else if (!strcmp(a, "status")) {
        print_status();
    } else if (!strcmp(a, "pll")) {
        uint32_t ht, hz = 0;
        if (argc >= 3) {
            if (!parse_num(argv[2], &ht) || (argc >= 4 && !parse_num(argv[3], &hz))) {
                tvp_usage();
                return;
            }
            if (!check(tvp_set_pll(ht, hz))) return;
        }
        print_pll();
    } else if (!strcmp(a, "src")) {
        for (uint i = 0; argc >= 3 && i < TVP_NSYNC; i++) {
            if (strcmp(argv[2], tvp_sync_name(i))) continue;
            if (check(tvp_set_sync_source(i))) printf("sync source %s\n", tvp_sync_name(i));
            return;
        }
        printf("sources:");
        for (uint i = 0; i < TVP_NSYNC; i++) printf(" %s", tvp_sync_name(i));
        printf("\n");
    } else if (!strcmp(a, "in")) {
        for (uint i = 0; argc >= 3 && i < TVP_NIN; i++) {
            if (strcmp(argv[2], tvp_input_name(i))) continue;
            if (check(tvp_select_input(i))) printf("input %s (channel %u)\n", tvp_input_name(i), i + 1);
            return;
        }
        printf("inputs:");
        for (uint i = 0; i < TVP_NIN; i++) printf(" %s", tvp_input_name(i));
        printf("\n");
    } else if (!strcmp(a, "fmt")) {
        tvp_fmt_t f;
        for (f = 0; argc >= 3 && f < TVP_NFMT && strcmp(argv[2], tvp_fmt_name(f)); f++) {}
        if (argc >= 3 && f == TVP_NFMT) {
            printf("formats:");
            for (f = 0; f < TVP_NFMT; f++) printf(" %s", tvp_fmt_name(f));
            printf("\n");
            return;
        }
        if (argc >= 3 && !check(tvp_set_format(f))) return;
        if (check(tvp_get_format(&f))) printf("format %s\n", tvp_fmt_name(f));
    } else if (!strcmp(a, "preset")) {
        if (argc >= 3) {
            const int e = tvp_preset(argv[2]);
            if (e != TVP_ERR_ARG) {
                if (check(e)) printf("preset %s applied\n", argv[2]);
                return;
            }
        }
        for (uint i = 0; i < tvp_npresets; i++)
            printf("  %-8s %s\n", tvp_presets[i].name, tvp_presets[i].help);
    } else {
        tvp_usage();
    }
}

// --- i2c ---

static void i2c_usage(void)
{
    printf("  i2c scan                 scan the bus (TVP7002 at 5Ch)\n"
           "  i2c rd <sub> [n]         read n registers from sub\n"
           "  i2c wr <sub> <val...>    write registers from sub\n"
           "  i2c speed [khz]          bus clock\n"
           "  numbers: decimal, 0x1A or 1Ah\n");
}

static void dump(uint8_t sub, const uint8_t *b, uint n)
{
    for (uint i = 0; i < n; i++) {
        if (i % 16 == 0) printf("%s%02Xh:", i ? "\n" : "", sub + i);
        printf(" %02X", b[i]);
    }
    printf("\n");
}

void cmd_i2c(int argc, char **argv)
{
    const char *a = argc >= 2 ? argv[1] : "";
    uint32_t sub, n = 1;
    if (!strcmp(a, "scan")) {
        uint found = 0;
        for (uint8_t addr = 0x08; addr < 0x78; addr++) {
            const int e = tvp_i2c_probe(addr);
            if (e == TVP_ERR_RESET) { check(e); return; }
            if (!e) { printf("  %02Xh\n", addr); found++; }
        }
        printf("%u device%s\n", found, found == 1 ? "" : "s");
    } else if (!strcmp(a, "rd") && argc >= 3 && parse_num(argv[2], &sub)
               && (argc < 4 || parse_num(argv[3], &n))) {
        uint8_t b[TVP_I2C_BURST];
        if (sub > 0xff || !n || n > sizeof b) { check(TVP_ERR_ARG); return; }
        if (check(tvp_i2c_read((uint8_t)sub, b, n))) dump((uint8_t)sub, b, n);
    } else if (!strcmp(a, "wr") && argc >= 4 && parse_num(argv[2], &sub) && sub <= 0xff) {
        uint8_t b[16];
        n = 0;
        for (int i = 3; i < argc && n < sizeof b; i++) {
            uint32_t v;
            if (!parse_num(argv[i], &v) || v > 0xff) { i2c_usage(); return; }
            b[n++] = (uint8_t)v;
        }
        if (check(tvp_i2c_write((uint8_t)sub, b, n))) printf("wrote %lu at %02lXh\n",
                                                             (unsigned long)n, (unsigned long)sub);
    } else if (!strcmp(a, "speed")) {
        if (argc >= 3 && parse_num(argv[2], &n) && n >= 10 && n <= 1000) tvp_i2c_init(n);
        printf("i2c %u kHz\n", tvp_i2c_khz());
    } else {
        i2c_usage();
    }
}

// --- reg ---

static const tvp_reg_t *find_reg(const char *s)
{
    uint32_t sub;
    if (parse_num(s, &sub)) return sub <= 0xff ? tvp_reg_at((uint8_t)sub) : NULL;
    return tvp_reg_find(s);
}

static void reg_dump(void)
{
    const uint8_t first = tvp_regs[0].sub, last = tvp_regs[tvp_nregs - 1].sub;
    uint8_t b[TVP_I2C_BURST];
    if (!check(tvp_i2c_read(first, b, last - first + 1u))) return;
    printf("  sub  name                value  reset\n");
    for (uint i = 0; i < tvp_nregs; i++) {
        const tvp_reg_t *r = &tvp_regs[i];
        const uint8_t v = b[r->sub - first];
        if (r->ro) printf("  %02Xh  %-18s  %02X     --\n", r->sub, lower(r->name), v);
        else       printf("  %02Xh  %-18s  %02X     %02X%s\n", r->sub, lower(r->name), v,
                          r->reset, v != r->reset ? "  *" : "");
    }
}

void cmd_reg(int argc, char **argv)
{
    const char *a = argc >= 2 ? argv[1] : "";
    if (!strcmp(a, "dump")) {
        reg_dump();
        return;
    }
    const tvp_reg_t *r = argc >= 3 ? find_reg(argv[2]) : NULL;
    uint32_t v;
    if (!strcmp(a, "get") && r) {
        uint8_t b;
        if (check(tvp_reg_get(r->sub, &b))) printf("%02Xh %s = %02Xh\n", r->sub, lower(r->name), b);
    } else if (!strcmp(a, "set") && r && argc >= 4 && parse_num(argv[3], &v) && v <= 0xff) {
        if (r->ro) { printf("%s is read only\n", lower(r->name)); return; }
        if (!strncmp(r->name, "RSVD", 4)) printf("warning: reserved, reset value %02Xh\n", r->reset);
        if (check(tvp_reg_set(r->sub, (uint8_t)v))) printf("%02Xh %s = %02lXh\n", r->sub,
                                                           lower(r->name), (unsigned long)v);
    } else {
        if (argc >= 3 && !r) printf("unknown register: %s\n", argv[2]);
        printf("  reg get <name|sub>, reg set <name|sub> <val>, reg dump\n");
    }
}

// --- fld ---

static void field_list(const tvp_reg_t *only)
{
    for (int f = 0; f < TVP_NFIELDS; f++) {
        const tvp_field_info_t *fi = &tvp_fields[f];
        bool match = !only;
        for (uint i = 0; i < fi->nparts; i++) match |= only && fi->part[i].sub == only->sub;
        if (!match) continue;
        printf("  %-16s", lower(fi->name));
        for (uint i = 0; i < fi->nparts; i++)
            printf(" %02Xh[%u:%u]", fi->part[i].sub, fi->part[i].msb, fi->part[i].lsb);
        printf("\n");
    }
}

void cmd_fld(int argc, char **argv)
{
    const char *a = argc >= 2 ? argv[1] : "";
    if (!strcmp(a, "list")) {
        const tvp_reg_t *r = argc >= 3 ? find_reg(argv[2]) : NULL;
        if (argc >= 3 && !r) printf("unknown register: %s\n", argv[2]);
        else                 field_list(r);
        return;
    }
    const int f = argc >= 3 ? tvp_field_find(argv[2]) : -1;
    uint32_t v;
    if (!strcmp(a, "get") && f >= 0) {
        if (check(tvp_field_get(f, &v)))
            printf("%s = %lu (%lXh)\n", lower(tvp_fields[f].name), (unsigned long)v, (unsigned long)v);
    } else if (!strcmp(a, "set") && f >= 0 && argc >= 4 && parse_num(argv[3], &v)) {
        if (check(tvp_field_set(f, v)))
            printf("%s = %lu (%lXh)\n", lower(tvp_fields[f].name), (unsigned long)v, (unsigned long)v);
    } else {
        if (argc >= 3 && f < 0) printf("unknown field: %s\n", argv[2]);
        printf("  fld get <name>, fld set <name> <val>, fld list [reg]\n");
    }
}
