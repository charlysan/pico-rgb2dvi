#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pico/stdlib.h"
#include "livecap.h"
#include "linecap.h"
#include "video.h"
#include "live.h"
#include "cap_cmds.h"

#define LIVE_X0 169
#define LIVE_Y0 18
#define LIVE_W  640u        // samples per line shown; centred when VIDEO_W is wider

// Conversion variants for the cost measurement. Only rgb222 reaches
// the screen; the others write a scratch row, their cost is what counts.
typedef enum { CONV_RGB222, CONV_S565, CONV_T565, CONV_T332, CONV_F565, CONV_B565, CONV_B565V, NCONV } conv_t;
static const char *const conv_names[NCONV] = { "rgb222", "s565", "t565", "t332", "f565", "b565", "b565v" };

static uint16_t rg565[4096], b565[64];
static uint8_t  rg332[4096], b332[64];
static uint16_t row16[LIVE_W] __attribute__((aligned(4)));
static uint8_t  row8[LIVE_W];

static conv_t   s_conv;
static uint     s_w, s_y0;

static void tables_init(void)
{
    for (uint i = 0; i < 4096; i++) {
        const uint r = i >> 6, g = i & 63u;
        rg565[i] = (uint16_t)((r >> 1) << 11 | g << 5);
        rg332[i] = (uint8_t)((r >> 3) << 5 | (g >> 3) << 2);
    }
    for (uint b = 0; b < 64; b++) {
        b565[b] = (uint16_t)(b >> 1);
        b332[b] = (uint8_t)(b >> 4);
    }
}

static void __not_in_flash_func(live_line)(uint line, const uint32_t *s)
{
    if (line <= s_y0 || line > s_y0 + VIDEO_ROWS) return;
    switch (s_conv) {
    case CONV_RGB222: {
        uint8_t *d = video_row(line - s_y0 - 1u) + (VIDEO_W - LIVE_W) / 2u;
        for (uint x = 0; x < s_w; x++) d[x] = video_rgb222(s[x]);
        break;
    }
    case CONV_S565:
        for (uint x = 0; x < s_w; x++) {
            const uint32_t v = s[x];
            row16[x] = (uint16_t)((v >> 13 & 0x1fu) << 11 | (v >> 6 & 0x3fu) << 5 | (v >> 1 & 0x1fu));
        }
        break;
    case CONV_T565:
        for (uint x = 0; x < s_w; x++) row16[x] = rg565[s[x] >> 6 & 0xfffu] | b565[s[x] & 0x3fu];
        break;
    case CONV_F565: {
        uint32_t *d = (uint32_t *)row16;
        for (uint x = 0; x < s_w; x += 4, s += 4) {
            const uint32_t a = s[0], b = s[1], c = s[2], e = s[3];
            *d++ = (rg565[a >> 6 & 0xfffu] | b565[a & 0x3fu]) | (uint32_t)(rg565[b >> 6 & 0xfffu] | b565[b & 0x3fu]) << 16;
            *d++ = (rg565[c >> 6 & 0xfffu] | b565[c & 0x3fu]) | (uint32_t)(rg565[e >> 6 & 0xfffu] | b565[e & 0x3fu]) << 16;
        }
        break;
    }
    case CONV_B565:
        break;
    case CONV_B565V: {
        uint8_t *d = video_row(line - s_y0 - 1u) + (VIDEO_W - LIVE_W) / 2u;
        for (uint x = 0; x < s_w / 2u; x++, d += 2) {
            const uint32_t v = s[x];
            d[0] = (uint8_t)((v >> 26 & 0x30u) | (v >> 23 & 0x0cu) | (v >> 19 & 0x03u));
            d[1] = (uint8_t)((v >> 10 & 0x30u) | (v >> 7 & 0x0cu) | (v >> 3 & 0x03u));
        }
        break;
    }
    default:
        for (uint x = 0; x < s_w; x++) row8[x] = rg332[s[x] >> 6 & 0xfffu] | b332[s[x] & 0x3fu];
        break;
    }
    __asm volatile("" : : "r"(row16), "r"(row8) : "memory");   // scratch rows are never read
}

// b565 (path B) needs linecap's instruction memory in pio0.
static void pack565(bool on)
{
    if (on == livecap_pack565()) return;
    if (on) linecap_deinit();
    livecap_set_pack565(on);
    if (!on) linecap_init();
}

void live_off(void)
{
    livecap_stop();
    pack565(false);
}

static void print_stats(void)
{
    const uint64_t us = cap_stats_us();
    printf("live %s, %s w %u, %lu.%lu s\n", livecap_running() ? "on" : "off", conv_names[s_conv],
           s_w, (unsigned long)(us / 1000000u), (unsigned long)(us / 100000u % 10u));
    cap_stats_print();
}

// cap_cmds hooks: `dump` turns live off; it stays off.
void capture_suspend(void) { live_off(); }
void capture_resume(void)  {}

static void usage(void)
{
    printf("  live on [x0] [y0] [conv] [w]  capture in the background; conv: rgb222 (to the\n"
           "                                screen), s565, t565, t332, f565 (scratch\n"
           "                                row, cost only; f565: 4 px per pass), b565\n"
           "                                (path B: the PIO packs, nothing drawn),\n"
           "                                b565v (b565, drawn as rgb222 to check it)\n"
           "  live off\n"
           "  live                          counters since the last reset\n"
           "  live reset                    clear the counters\n");
}

void cmd_live(int argc, char **argv)
{
    const char *a = argc >= 2 ? argv[1] : "";
    if (!strcmp(a, "on")) {
        const uint x0 = argc >= 3 ? (uint)strtoul(argv[2], NULL, 0) : LIVE_X0;
        s_y0 = argc >= 4 ? (uint)strtoul(argv[3], NULL, 0) : LIVE_Y0;
        conv_t c = CONV_RGB222;
        while (argc >= 5 && c < NCONV && strcmp(argv[4], conv_names[c])) c++;
        if (c == NCONV) { usage(); return; }
        s_w = argc >= 6 ? (uint)strtoul(argv[5], NULL, 0) : LIVE_W;
        if (!s_w || s_w > LIVE_W) s_w = LIVE_W;
        if (c != CONV_RGB222 && !rg565[4095]) tables_init();
        livecap_stop();
        pack565(c >= CONV_B565);
        s_conv = c;
        video_clear();
        if (!livecap_start(x0, s_w, live_line, 0)) {
            printf("error: x0 + w too large (b565: both even)\n");
            return;
        }
        cap_stats_reset();
        printf("live on, x0 %u y0 %u, %s w %u\n", x0, s_y0, conv_names[c], s_w);
    } else if (!strcmp(a, "off")) {
        live_off();
        printf("live off\n");
    } else if (!strcmp(a, "reset")) {
        cap_stats_reset();
        printf("counters cleared\n");
    } else if (!a[0]) {
        print_stats();
    } else {
        usage();
    }
}
