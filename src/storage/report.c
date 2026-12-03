#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "pico/stdio/driver.h"
#include "ff.h"
#include "sd.h"
#include "video.h"
#include "osd.h"
#include "console.h"
#include "framecap.h"
#include "cap_cmds.h"
#include "shot.h"
#include "report.h"

#define DIR_NAME "rgb2dvi/reports"

#define say(...) (osd_message(__VA_ARGS__), printf(__VA_ARGS__), printf("\n"))

static FIL s_txt;

static void txt_out(const char *buf, int len)
{
    UINT n;
    f_write(&s_txt, buf, (UINT)len, &n);
}

static stdio_driver_t s_drv = { .out_chars = txt_out };

static uint32_t crc32(uint32_t c, const uint8_t *p, size_t n)
{
    c = ~c;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & -(c & 1u));
    }
    return ~c;
}

// The highest <prefix>-NNN in reports/, plus one.
static uint next_number(const char *prefix)
{
    DIR d;
    FILINFO fi;
    uint n = 0;
    const size_t k = strlen(prefix);
    if (f_opendir(&d, DIR_NAME) != FR_OK) return 1;
    while (f_readdir(&d, &fi) == FR_OK && fi.fname[0]) {
        if (strncmp(fi.fname, prefix, k) || fi.fname[k] != '-') continue;
        const uint v = (uint)strtoul(fi.fname + k + 1, NULL, 10);
        if (v > n) n = v;
    }
    f_closedir(&d);
    return n + 1;
}

static FRESULT append(FIL *f, const void *p, size_t n)
{
    UINT w;
    const FRESULT e = f_write(f, p, (UINT)n, &w);
    return e ? e : w == n ? FR_OK : FR_DENIED;
}

// One frame of the window (scanout stays paused), appended to f; its line in report.txt.
static FRESULT grab(FIL *f, framecap_t *c, const char *what)
{
    const framecap_err_t g = framecap_grab(c);
    if (g) {
        f_printf(&s_txt, "%s: %s\n", what, framecap_err_str(g));
        return FR_OK;
    }
    const size_t n = (size_t)c->row_bytes * c->h;
    const uint32_t crc = crc32(0, c->data, n);
    const FRESULT e = append(f, c->data, n);
    f_printf(&s_txt, "%s: x0 %u w %u y0 %u h %u bpp 18 bytes %u crc %08lX\n", what, c->x0, c->w, c->y0, c->h,
             (uint)n, (unsigned long)crc);
    return e;
}

static FRESULT frames(const char *dir, const report_cfg_t *c)
{
    char path[80];
    FIL f;
    FRESULT e = FR_OK;
    framecap_t fc = { c->x0, c->w, c->y0, c->h, 0, NULL };
    const uint rb = (fc.w * 18u + 7u) / 8u;
    if (fc.h * rb > VIDEO_POOL) fc.h = VIDEO_POOL / rb;
    for (uint i = 0; !e && i < c->frames; i++) {
        snprintf(path, sizeof path, "%s/frame%u.bin", dir, i);
        if ((e = f_open(&f, path, FA_WRITE | FA_CREATE_ALWAYS))) break;
        e = grab(&f, &fc, path + strlen(dir) + 1);
        f_close(&f);
    }
    if (e || !c->phase_set) return e;

    // Phase sweep: two grabs of a band of lines per phase, one file.
    const uint was = c->phase_get();
    fc.y0 += fc.h / 2u - c->sweep_h / 2u;
    fc.h = c->sweep_h;
    snprintf(path, sizeof path, "%s/sweep.bin", dir);
    if ((e = f_open(&f, path, FA_WRITE | FA_CREATE_ALWAYS))) return e;
    f_printf(&s_txt, "sweep.bin: phases 0-31, 2 grabs each, in that order (was %u)\n", was);
    for (uint ph = 0; !e && ph < 32; ph++) {
        c->phase_set(ph);
        sleep_ms(40);
        char w[16];
        for (uint k = 0; !e && k < 2; k++) {
            snprintf(w, sizeof w, "phase %u.%u", ph, k);
            e = grab(&f, &fc, w);
        }
    }
    c->phase_set(was);
    f_close(&f);
    return e;
}

bool report_write(const char *prefix, const report_cfg_t *c, char *dir, size_t size)
{
    if (!sd_mount()) { sd_unmount(); say("No SD card"); return false; }
    f_mkdir("rgb2dvi");
    f_mkdir(DIR_NAME);
    snprintf(dir, size, DIR_NAME "/%s-%03u", prefix, next_number(prefix));
    char path[80];
    FRESULT e = f_mkdir(dir);
    if (!e) {
        snprintf(path, sizeof path, "%s/report.txt", dir);
        e = f_open(&s_txt, path, FA_WRITE | FA_CREATE_ALWAYS);
    }
    if (e) { sd_unmount(); say("SD error %d (%s)", e, dir); return false; }

    osd_message("Writing report...");
    stdio_set_driver_enabled(&s_drv, true);
    for (uint i = 0; i < c->ncmds; i++) {
        printf("\n> %s\n", c->cmds[i]);
        console_exec(c->cmds[i]);
    }
    stdio_flush();
    stdio_set_driver_enabled(&s_drv, false);
    f_printf(&s_txt, "\n> files\n");

    snprintf(path, sizeof path, "%s/shot.bmp", dir);
    if (shot_save(path)) f_printf(&s_txt, "shot.bmp: failed\n");
    capture_suspend();
    e = frames(dir, c);
    video_resume();
    capture_resume();
    const FRESULT t = f_close(&s_txt);
    sd_unmount();
    if (e || t) { say(e == FR_DENIED ? "SD card full" : "SD error %d", e ? e : t); return false; }
    say("Report: %s", dir + strlen("rgb2dvi/"));
    return true;
}
