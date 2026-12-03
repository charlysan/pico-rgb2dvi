#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "ff.h"
#include "sd.h"
#include "video.h"
#include "osd.h"
#include "view.h"
#include "cap_cmds.h"
#include "shot.h"

#define DIR_NAME "shots"
#define ROWS     8u          // divides VIDEO_ROWS

static void put16(uint8_t *p, uint v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, v & 0xffff); put16(p + 2, v >> 16); }

// The highest <profile>_NNNN.bmp in shots/, plus one.
static uint next_number(const char *prefix)
{
    DIR d;
    FILINFO fi;
    uint n = 0;
    const size_t k = strlen(prefix);
    if (f_opendir(&d, DIR_NAME) != FR_OK) return 1;
    while (f_readdir(&d, &fi) == FR_OK && fi.fname[0]) {
        if (strncmp(fi.fname, prefix, k) || fi.fname[k] != '_') continue;
        const uint v = (uint)strtoul(fi.fname + k + 1, NULL, 10);
        if (v > n) n = v;
    }
    f_closedir(&d);
    return n + 1;
}

// 24-bit BMP, bottom-up, of the buffer on screen, as stored (320 or 640 x 240).
static FRESULT write_bmp(const char *path, const uint8_t *fb)
{
    uint spare;
    uint8_t *buf = video_spare(&spare);         // ROWS rows per write: multi-sector writes
    if (spare < VIDEO_W * 3u * ROWS + VIDEO_W * 2u) return FR_NOT_ENOUGH_CORE;    // the end: the view's blend line
    const uint w = video_width(), h = VIDEO_ROWS, stride = video_stride();
    const bool b8 = video_format() == VIDEO_RGB332;
    const uint32_t bytes = w * 3u * h;
    uint8_t hd[54] = { 'B', 'M' };
    put32(hd + 2, 54 + bytes);
    put32(hd + 10, 54);
    put32(hd + 14, 40);
    put32(hd + 18, w);
    put32(hd + 22, h);
    put16(hd + 26, 1);
    put16(hd + 28, 24);
    put32(hd + 34, bytes);

    FIL f;
    UINT n;
    FRESULT e = f_open(&f, path, FA_WRITE | FA_CREATE_NEW);
    if (e) return e;
    e = f_write(&f, hd, sizeof hd, &n);
    for (uint y = h; !e && y--; ) {
        const uint8_t *s = fb + y * stride;
        uint8_t *row = buf + (h - 1u - y) % ROWS * w * 3u;
        for (uint x = 0; x < w; x++) {
            uint r, g, b;
            if (b8) {
                const uint v = s[x];
                r = (v >> 5) * 255u / 7u; g = (v >> 2 & 7u) * 255u / 7u; b = (v & 3u) * 85u;
            } else {
                const uint v = s[2 * x] | (uint)s[2 * x + 1] << 8;
                r = (v >> 11) * 255u / 31u; g = (v >> 5 & 63u) * 255u / 63u; b = (v & 31u) * 255u / 31u;
            }
            row[3 * x] = (uint8_t)b; row[3 * x + 1] = (uint8_t)g; row[3 * x + 2] = (uint8_t)r;
        }
        if (y % ROWS) continue;
        e = f_write(&f, buf, ROWS * w * 3u, &n);
        if (!e && n != ROWS * w * 3u) e = FR_DENIED;   // card full
    }
    const FRESULT c = f_close(&f);
    if (e) f_unlink(path);
    return e ? e : c;
}

// Capture stops while the file is written (the picture freezes), then
// starts again.
int shot_save(const char *path)
{
    capture_suspend();
    const FRESULT e = write_bmp(path, view_shown());
    capture_resume();
    return e;
}

bool shot_take(const char *prefix, char *path, size_t size)
{
    if (!sd_mount()) { sd_unmount(); osd_message("No SD card"); return false; }
    const FRESULT d = f_mkdir(DIR_NAME);
    if (d != FR_OK && d != FR_EXIST) { sd_unmount(); osd_message("SD error %d", d); return false; }
    snprintf(path, size, DIR_NAME "/%s_%04u.bmp", prefix, next_number(prefix));
    const uint64_t t0 = time_us_64();
    const FRESULT e = shot_save(path);
    const uint ms = (uint)((time_us_64() - t0) / 1000u);
    if (e) {
        sd_unmount();
        osd_message(e == FR_DENIED ? "SD card full" : "SD error %d", e);
        return false;
    }
    sd_unmount();
    osd_message("Saved %s", path);
    printf("saved %s (%u ms)\n", path, ms);
    return true;
}
