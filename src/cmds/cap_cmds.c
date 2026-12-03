#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include "pico/stdio/driver.h"
#include "hardware/clocks.h"
#include "system.h"
#include "linecap.h"
#include "livecap.h"
#include "framecap.h"
#include "video.h"
#include "tvp7002.h"
#include "cap_cmds.h"

#define TIMEOUT_MS 100
#define DUMP_X0    160
#define DUMP_W     656
#define DUMP_Y0    0
#define DUMP_H     259
#define PER_ROW    16

static uint32_t buf[LINECAP_MAX];
static uint64_t s_t0;

void cap_stats_reset(void)
{
    livecap_stats_reset();
    video_stats_reset();
    sys_loop_reset();
    s_t0 = time_us_64();
}

uint64_t cap_stats_us(void) { return time_us_64() - s_t0; }

void cap_stats_print(void)
{
    livecap_stats_t l;
    video_stats_t v;
    livecap_stats(&l);
    video_stats(&v);
    const uint64_t us = cap_stats_us();
    const uint32_t mhz = clock_get_hz(clk_sys) / 1000000u;
    const uint32_t f100 = us ? (uint32_t)(l.frames * 100000000ull / us) : 0;
    const uint32_t load = us ? (uint32_t)(l.cyc_sum * 1000u / (us * mhz)) : 0;
    printf("  frames       %lu (%lu.%02lu/s), lines %lu, late %lu, stalls %lu\n",
           (unsigned long)l.frames, (unsigned long)(f100 / 100u), (unsigned long)(f100 % 100u),
           (unsigned long)l.lines, (unsigned long)l.late, (unsigned long)l.stalls);
    printf("  line handler max %lu cyc (%lu us), mean %lu cyc, core0 load %lu.%lu %%\n",
           (unsigned long)l.cyc_max, (unsigned long)(l.cyc_max / mhz),
           (unsigned long)(l.lines ? l.cyc_sum / l.lines : 0),
           (unsigned long)(load / 10u), (unsigned long)(load % 10u));
    printf("  main loop    max %lu us\n", (unsigned long)sys_loop_max_us());
    printf("  core1 line   max %lu cyc, mean %lu cyc, budget %lu, late %lu\n", (unsigned long)v.cyc_max,
           (unsigned long)(v.lines ? v.cyc_sum / v.lines : 0), (unsigned long)v.budget, (unsigned long)v.late);
    printf("  buffers      %s, repeats %lu, drops %lu\n", video_double() ? "double" : "single",
           (unsigned long)v.repeats, (unsigned long)v.drops);
    printf("  last fields  ");
    for (uint k = 8; k; k--) {
        const uint i = (l.nfield - k) & 7u;
        printf(" %u/%u%s", l.flen[i], l.vsw[i], l.vmid[i] ? "m" : "");
    }
    printf("  (lines/vsync width, m: vsync starts after the line start)\n");
}

// First and last sample with the sync bit low.
static void print_low(uint n, uint bit)
{
    int first = -1, last = -1;
    for (uint i = 0; i < n; i++)
        if (!(buf[i] >> bit & 1u)) { if (first < 0) first = (int)i; last = (int)i; }
    if (first < 0) printf(" --");
    else           printf(" %d-%d", first, last);
}

static void summary(uint n)
{
    uint32_t all = ~0u, any = 0;
    uint lo[3] = { 63, 63, 63 }, hi[3] = { 0 };
    for (uint i = 0; i < n; i++) {
        const uint32_t w = buf[i];
        const uint c[3] = { LINECAP_R(w), LINECAP_G(w), LINECAP_B(w) };
        all &= w;
        any |= w;
        for (uint k = 0; k < 3; k++) {
            if (c[k] < lo[k]) lo[k] = c[k];
            if (c[k] > hi[k]) hi[k] = c[k];
        }
    }
    printf("range       R %02X-%02X  G %02X-%02X  B %02X-%02X\n", lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]);
    printf("low         HSOUT");
    print_low(n, 18);
    printf("  VSOUT");
    print_low(n, 19);
    printf("\n");
    printf("always 1    R %02lX  G %02lX  B %02lX\n", (unsigned long)LINECAP_R(all),
           (unsigned long)LINECAP_G(all), (unsigned long)LINECAP_B(all));
    printf("always 0    R %02lX  G %02lX  B %02lX\n", (unsigned long)LINECAP_R(~any),
           (unsigned long)LINECAP_G(~any), (unsigned long)LINECAP_B(~any));
}

void cmd_cap(int argc, char **argv)
{
    if (argc < 2) {
        printf("  cap <line> [n]   n pixels (default the PLL divider) of line, counted from\n"
               "                   VSOUT (1 = the next line), from the HSOUT leading edge.\n"
               "                   Prints RRGGBB, 6 bits per channel (00-3F)\n");
        return;
    }
    const uint line = (uint)strtoul(argv[1], NULL, 0);
    uint32_t n = 0;
    if (argc >= 3) n = strtoul(argv[2], NULL, 0);
    else if (tvp_field_get(TVP_PLL_DIV, &n)) n = 0;
    if (!n || n > LINECAP_MAX) n = LINECAP_MAX;

    const bool held = livecap_pack565();
    if (held) capture_suspend();
    const linecap_err_t e = linecap_grab(line, n, buf, TIMEOUT_MS);
    if (held) capture_resume();
    if (e) {
        printf("error: %s\n", linecap_err_str(e));
        return;
    }
    printf("cap line %u, %lu px from HSOUT, RRGGBB\n", line, (unsigned long)n);
    for (uint i = 0; i < n; i++) {
        if (i % PER_ROW == 0) printf("%s%4u:", i ? "\n" : "", i);
        printf(" %02lX%02lX%02lX", (unsigned long)LINECAP_R(buf[i]),
               (unsigned long)LINECAP_G(buf[i]), (unsigned long)LINECAP_B(buf[i]));
    }
    printf("\n");
    summary(n);
}

static uint32_t crc32(const uint8_t *p, size_t n)
{
    uint32_t c = ~0u;
    while (n--) {
        c ^= *p++;
        for (uint k = 0; k < 8; k++) c = c >> 1 ^ (0xedb88320u & -(c & 1u));
    }
    return ~c;
}

void cmd_dump(int argc, char **argv)
{
    framecap_t f = { DUMP_X0, DUMP_W, DUMP_Y0, DUMP_H, 0, NULL };
    if (argc >= 2) f.x0 = (uint)strtoul(argv[1], NULL, 0);
    if (argc >= 3) f.w  = (uint)strtoul(argv[2], NULL, 0);
    if (argc >= 4) f.y0 = (uint)strtoul(argv[3], NULL, 0);
    if (argc >= 5) f.h  = (uint)strtoul(argv[4], NULL, 0);

    if (livecap_running()) {
        capture_suspend();
        printf("capture off\n");
    }
    const framecap_err_t e = framecap_grab(&f);
    if (e) {
        video_resume();
        video_test_bars();
        capture_resume();
        printf("error: %s\n", framecap_err_str(e));
        return;
    }
    const size_t n = (size_t)f.row_bytes * f.h;
    printf("dump x0 %u w %u y0 %u h %u bpp 18 bytes %u crc %08lX\n",
           f.x0, f.w, f.y0, f.h, (uint)n, (unsigned long)crc32(f.data, n));
    stdio_flush();
    stdio_usb.out_chars((const char *)f.data, (int)n);
    printf("\n");
    video_resume();
    video_test_bars();
    capture_resume();
}
