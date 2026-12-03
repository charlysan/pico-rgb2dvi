#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pico/stdlib.h"
#include "video.h"
#include "store.h"
#include "view.h"
#include "lut.h"
#include "crt.h"

// Global CRT settings, record `V crt`.
static uint s_scan, s_top, s_boost, s_blend;
static bool s_dirty;

static const char *const scan_name[5] = { "off", "25%", "50%", "75%", "100%" };
static const char *const blend_name[3] = { "off", "plain", "dither" };

static void apply(void) { video_set_scanlines(s_scan, s_top); lut_set_boost(s_boost); view_set_blend(s_blend); }

static void load(void)
{
    const char *t = store_get('V', "crt");
    for (const char *l = t; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : "") {
        if (!strncmp(l, "scanlines = ", 12)) s_scan = (uint)atoi(l + 12) <= 4u ? (uint)atoi(l + 12) : 0u;
        if (!strncmp(l, "align = ", 8))     s_top = !strncmp(l + 8, "top", 3);
        if (!strncmp(l, "boost = ", 8))     s_boost = (uint)atoi(l + 8) <= 3u ? (uint)atoi(l + 8) : 0u;
        for (uint v = 0; v < 3u; v++)
            if (!strncmp(l, "blend = ", 8) && !strncmp(l + 8, blend_name[v], strlen(blend_name[v]))) s_blend = v;
    }
}

void crt_init(void) { load(); apply(); }

uint crt_scan(void)                 { return s_scan; }
bool crt_top(void)                  { return s_top; }
const char *crt_scan_name(uint v)   { return v <= 4u ? scan_name[v] : ""; }
void crt_set_scan(uint v)           { if (v <= 4u && v != s_scan) { s_scan = v; s_dirty = true; apply(); } }
void crt_set_top(bool on)           { if (on != s_top) { s_top = on; s_dirty = true; apply(); } }
uint crt_boost(void)                { return s_boost; }
uint crt_blend(void)                { return s_blend; }
const char *crt_blend_name(uint v)  { return v <= 2u ? blend_name[v] : ""; }
void crt_set_blend(uint v)          { if (v <= 2u && v != s_blend) { s_blend = v; s_dirty = true; view_set_blend(v); } }
void crt_set_boost(uint v)          { if (v <= 3u && v != s_boost) { s_boost = v; s_dirty = true; lut_set_boost(v); } }

// One flash write for a run of changes (the menu calls it when it closes).
bool crt_save(void)
{
    if (!s_dirty) return true;
    char t[80];
    snprintf(t, sizeof t, "scanlines = %u\nalign = %s\nboost = %u\nblend = %s\n", s_scan, s_top ? "top" : "bottom",
             s_boost, blend_name[s_blend]);
    s_dirty = !store_put('V', "crt", t);
    return !s_dirty;
}

void cmd_crt(int argc, char **argv)
{
    const char *a = argc >= 2 ? argv[1] : "";
    if (!strcmp(a, "scanlines") && argc == 3) {
        uint v = 0;
        while (v <= 4u && strcmp(argv[2], scan_name[v]) && (uint)atoi(argv[2]) != v * 25u) v++;
        if (v > 4u) { printf("error: off|25|50|75|100\n"); return; }
        crt_set_scan(v);
    } else if (!strcmp(a, "align") && argc == 3 && (!strcmp(argv[2], "top") || !strcmp(argv[2], "bottom"))) {
        crt_set_top(!strcmp(argv[2], "top"));
    } else if (!strcmp(a, "boost") && argc == 3 && (uint)atoi(argv[2]) <= 3u) {
        crt_set_boost((uint)atoi(argv[2]));
    } else if (!strcmp(a, "blend") && argc == 3) {
        uint v = 0;
        while (v < 3u && strcmp(argv[2], blend_name[v])) v++;
        if (v == 3u) { printf("error: off|plain|dither\n"); return; }
        crt_set_blend(v);
    } else if (a[0]) {
        printf("  crt                          the settings\n"
               "  crt scanlines off|25|50|75|100\n"
               "  crt align top|bottom         which line of each pair is dimmed\n"
               "  crt boost 0-3                brighter mid-tones, on any table\n"
               "  crt blend off|plain|dither   horizontal blend (transparency by dithering)\n");
        return;
    }
    if (a[0] && !crt_save()) printf("error: flash write failed\n");
    printf("scanlines %s, align %s, boost %u, blend %s\n", scan_name[s_scan], s_top ? "top" : "bottom", s_boost,
           blend_name[s_blend]);
}
