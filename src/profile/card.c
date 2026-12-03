#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "ff.h"
#include "sd.h"
#include "store.h"
#include "osd.h"
#include "tables.h"
#include "profile.h"
#include "card.h"

static const struct { const char *path; char kind; const char *what; } files[] = {
    { "rgb2dvi/profiles.ini", 'F', "profiles" },
    { "rgb2dvi/tables.ini",   'G', "tables" },
};

static char s_buf[STORE_TEXT];      // the file in chunks, then one section's record text

static uint32_t crc32(uint32_t c, const uint8_t *p, uint n)
{
    c = ~c;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & -(c & 1u));
    }
    return ~c;
}

static bool file_crc(const char *path, uint32_t *crc)
{
    FIL f;
    UINT n;
    if (f_open(&f, path, FA_READ) != FR_OK) return false;
    uint32_t c = 0;
    while (f_read(&f, s_buf, sizeof s_buf, &n) == FR_OK && n) c = crc32(c, (const uint8_t *)s_buf, n);
    f_close(&f);
    *crc = c;
    return true;
}

static uint count(char kind)
{
    const char *name;
    uint n = 0;
    for (int i = 0; store_next(kind, &i, &name); ) n++;
    return n;
}

static void drop(char kind)
{
    const char *name;
    for (int i = 0; store_next(kind, &i, &name); ) store_del(kind, name);
}

// One section into a record: a profile's text starts with its name line.
static bool put(char kind, const char *name, size_t at, bool over)
{
    const bool ok = !over && (kind != 'F' || profile_check(name, s_buf + at)) && store_put(kind, name, s_buf);
    if (!ok) printf("error: SD [%s] skipped%s\n", name, over ? " (over 1 KB)" : "");
    return ok;
}

// Each [section] of the file as a record of kind; comments and blank lines dropped.
static void copy(const char *path, char kind)
{
    FIL f;
    if (f_open(&f, path, FA_READ) != FR_OK) return;
    char line[160], name[STORE_NAME] = "";
    size_t n = 0, at = 0;
    bool over = false;
    for (bool more = true; more; ) {
        more = f_gets(line, sizeof line, &f) != NULL;
        const char *l = line + strspn(line, " \t");
        const bool head = more && *l == '[' && strchr(l, ']');
        if ((head || !more) && name[0]) put(kind, name, at, over);
        if (head) {
            snprintf(name, sizeof name, "%.*s", (int)strcspn(l + 1, "]"), l + 1);
            n = at = kind == 'F' ? (size_t)snprintf(s_buf, sizeof s_buf, "name = %s\n", name) : 0u;
            s_buf[n] = 0;
            over = false;
        } else if (more && name[0] && *l != '#' && *l != '\n' && *l != '\r' && *l) {
            const size_t k = strlen(line);
            if (n + k < sizeof s_buf) { memcpy(s_buf + n, line, k + 1); n += k; }
            else over = true;
        }
    }
    f_close(&f);
}

// The OSD and the console.
static void say(const char *m) { osd_message("%s", m); printf("%s\n", m); }

static void reload(void)
{
    tables_reload();
    profile_reload();
}

bool card_load(bool boot)
{
    if (!sd_mount()) {
        sd_unmount();
        if (!boot) say("No SD card");
        return false;
    }
    bool changed = false, found = false;
    for (uint i = 0; i < count_of(files); i++) {
        uint32_t crc;
        if (!file_crc(files[i].path, &crc)) continue;       // no file: the copy stays
        found = true;
        char hex[12];
        snprintf(hex, sizeof hex, "%08lx", (unsigned long)crc);
        const char *old = store_get('K', files[i].path);
        if (old && !strcmp(old, hex)) continue;
        drop(files[i].kind);
        copy(files[i].path, files[i].kind);
        store_put('K', files[i].path, hex);
        changed = true;
    }
    sd_unmount();
    if (changed && !boot) reload();
    char m[48];
    if (!found)        snprintf(m, sizeof m, "SD: no rgb2dvi/*.ini");
    else if (!changed) snprintf(m, sizeof m, "SD: no change");
    else               snprintf(m, sizeof m, "SD: %u profiles, %u tables", count('F'), count('G'));
    if (changed || !boot) say(m);
    return changed;
}

void card_clear(void)
{
    for (const char *k = "FGK"; *k; k++) drop(*k);
    reload();
    say("SD copy cleared");
}

void cmd_sd(int argc, char **argv)
{
    const char *a = argc >= 2 ? argv[1] : "";
    if (!strcmp(a, "load")) {
        card_load(false);
        return;
    } else if (!strcmp(a, "clear")) {
        card_clear();
        return;
    } else if (a[0]) {
        printf("  sd          the copy of the card's files in flash\n"
               "  sd load     read rgb2dvi/profiles.ini and tables.ini (copied when changed)\n"
               "  sd clear    delete the copy\n");
        return;
    }
    const char *name, *t;
    for (uint f = 0; f < count_of(files); f++) {
        const char *crc = store_get('K', files[f].path);
        printf("%s: %s\n", files[f].path, crc ? crc : "not copied");
        for (int i = 0; (t = store_next(files[f].kind, &i, &name)); )
            printf("  [%s] %u bytes%s\n", name, (uint)strlen(t),
                   files[f].kind == 'F' && store_get('P', name) ? " (a stored profile replaces it)" : "");
    }
}
