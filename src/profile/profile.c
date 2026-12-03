#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pico/stdlib.h"
#include "profile.h"
#include "view.h"
#include "tables.h"
#include "lut.h"
#include "cap_cmds.h"
#include "sync.h"
#include "slot.h"
#include "store.h"
#include "osd.h"
#include "ini.h"

enum { T_U, T_I, T_S, T_F };
#define K(k, f, t) { k, offsetof(profile_t, f), t, sizeof(((profile_t *)0)->f) }
static const struct { const char *key; uint16_t off; uint8_t type, size; } keys[] = {
    K("name", name, T_S),
    K("match.lines", lines, T_U), K("match.cpl", cpl, T_U), K("match.hsw", hsw, T_U), K("match.vsw", vsw, T_U),
    K("pll", pll, T_U),
    K("phase.hv", phase[0], T_U), K("phase.cs", phase[1], T_U), K("phase.sog", phase[2], T_U),
    K("coarse.r", coarse[0], T_U), K("coarse.g", coarse[1], T_U), K("coarse.b", coarse[2], T_U),
    K("fine.r", fine[0], T_U), K("fine.g", fine[1], T_U), K("fine.b", fine[2], T_U),
    K("offset.r", offset[0], T_I), K("offset.g", offset[1], T_I), K("offset.b", offset[2], T_I),
    K("x0", x0, T_U), K("y0", y0, T_U), K("w", w, T_U),
    K("format", format, T_F), K("pick", pick, T_U), K("double", dbl, T_U),
    K("table332", t332, T_S), K("table565", t565, T_S),
};

static profile_t s_cur, s_draft;     // s_draft: `profile new`, until saved
#define LIST_MAX 16
static const char *s_list[LIST_MAX];    // built-in: the good sections, found at boot
static uint s_nlist;
static bool s_auto = true;
#define NUNKNOWN 4u
static fingerprint_t s_unknown[NUNKNOWN];
static uint s_nunknown;
static bool s_drafting, s_dirty;     // s_dirty: `profile set` since the last apply

profile_t *profile_active(void) { return &s_cur; }

bool profile_auto(void) { return s_auto; }
void profile_set_auto(bool on) { s_auto = on; sync_unlock(); }

void profile_unknown_add(const fingerprint_t *f)
{
    for (uint i = 0; i < s_nunknown && i < NUNKNOWN; i++) if (sync_same(&s_unknown[i], f)) return;
    s_unknown[s_nunknown++ % NUNKNOWN] = *f;
}

const fingerprint_t *profile_unknown(uint i) { return i < s_nunknown && i < NUNKNOWN ? &s_unknown[i] : NULL; }

static void defaults(profile_t *p, const char *name)
{
    *p = (profile_t){ .pll = 858, .phase = { 16, 16, 8 }, .coarse = { 8, 8, 8 }, .fine = { 26, 26, 26 }, .w = 640,
                      .format = VIDEO_RGB565_320, .dbl = 1 };
    snprintf(p->name, sizeof p->name, "%s", name);
    strcpy(p->t332, "truncation");
    strcpy(p->t565, "truncation");
}

static bool set(profile_t *p, const char *key, const char *val, uint from)
{
    // The first profiles' keys: all three channels.
    if (!strcmp(key, "coarse"))
        return set(p, "coarse.r", val, from) && set(p, "coarse.g", val, from) && set(p, "coarse.b", val, from);
    if (!strcmp(key, "fine"))
        return set(p, "fine.r", val, from) && set(p, "fine.g", val, from) && set(p, "fine.b", val, from);
    for (uint i = from; i < count_of(keys); i++) {
        if (strcmp(key, keys[i].key)) continue;
        void *f = (uint8_t *)p + keys[i].off;
        if (keys[i].type == T_U) {
            char *end;
            const unsigned long v = strtoul(val, &end, 0);
            if (!*val || *end) return false;
            *(uint *)f = (uint)v;
        } else if (keys[i].type == T_I) {
            char *end;
            const long v = strtol(val, &end, 0);
            if (!*val || *end) return false;
            *(int *)f = (int)v;
        } else if (keys[i].type == T_S) {
            if (!*val || strlen(val) >= keys[i].size) return false;
            strcpy(f, val);
        } else {
            video_fmt_t v = 0;
            while (v < VIDEO_NFMT && strcmp(val, video_fmt_name(v))) v++;
            if (v == VIDEO_NFMT || v == VIDEO_RGB222) return false;
            *(video_fmt_t *)f = v;
        }
        return true;
    }
    return false;
}

// `key = value` lines; blank lines and # comments skipped. False at the
// first bad line (printed).
bool profile_parse(profile_t *p, const char *text, uint from)
{
    while (*text) {
        char line[160];
        const size_t n = strcspn(text, "\n");
        snprintf(line, sizeof line, "%.*s", (int)n, text);
        text += n + (text[n] == '\n');
        char *k = line + strspn(line, " \t");
        if (*k == '[') break;                       // the next INI section
        if (!*k || *k == '#') continue;
        char *eq = strchr(k, '=');
        if (!eq) { printf("error: no '=' in '%s'\n", k); return false; }
        char *v = eq + 1 + strspn(eq + 1, " \t"), *e = eq;
        while (e > k && (e[-1] == ' ' || e[-1] == '\t')) e--;
        *e = 0;
        for (e = v + strlen(v); e > v && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r'); e--) e[-1] = 0;
        if (!set(p, k, v, from)) { printf("error: bad line '%s = %s'\n", k, v); return false; }
    }
    return true;
}

void profile_text(const profile_t *p, char *buf, size_t size, uint from)
{
    size_t n = 0;
    for (uint i = from; i < count_of(keys) && n < size; i++) {
        const void *f = (const uint8_t *)p + keys[i].off;
        const char *k = keys[i].key;
        n += keys[i].type == T_U ? (size_t)snprintf(buf + n, size - n, "%s = %u\n", k, *(const uint *)f)
           : keys[i].type == T_I ? (size_t)snprintf(buf + n, size - n, "%s = %d\n", k, *(const int *)f)
           : keys[i].type == T_S ? (size_t)snprintf(buf + n, size - n, "%s = %s\n", k, (const char *)f)
           : (size_t)snprintf(buf + n, size - n, "%s = %s\n", k, video_fmt_name(*(const video_fmt_t *)f));
    }
}

static bool load(const char *t, profile_t *out)
{
    defaults(out, "");
    return profile_parse(out, t, 0) && out->name[0];
}

// The section at s: `[name]` and the keys after name.
static bool section(const char *s, profile_t *out)
{
    char name[sizeof out->name];
    const char *body;
    if (!ini_next(&s, name, sizeof name, &body)) return false;
    defaults(out, name);
    return profile_parse(out, body, 1);
}

// Each section is checked once; a bad one is skipped (printed).
void profile_init(const char *text)
{
    profile_t p;
    char name[sizeof p.name];
    const char *body;
    for (const char *pos = text, *at = text; ini_next(&pos, name, sizeof name, &body); at = pos) {
        if (s_nlist == LIST_MAX) { printf("error: profiles: %u at most\n", LIST_MAX); return; }
        if (section(at, &p)) s_list[s_nlist++] = at;
        else printf("error: profile [%s] skipped\n", name);
    }
}

bool profile_check(const char *name, const char *body)
{
    profile_t p;
    defaults(&p, name);
    return profile_parse(&p, body, 1);
}

// By name: saved on the board (P), then from the SD card (F), then built-in.
static const char kinds[] = { 'P', 'F' };

static bool shadowed(const char *name, uint upto)
{
    for (uint k = 0; k < upto; k++) if (store_get(kinds[k], name)) return true;
    return false;
}

// Built-in i, unless a record has its name.
static bool builtin(uint i, profile_t *out) { return section(s_list[i], out) && !shadowed(out->name, 2); }

bool profile_find(const char *name, profile_t *out)
{
    for (uint k = 0; k < 2; k++) {
        const char *t = store_get(kinds[k], name);
        if (t) return load(t, out);
    }
    for (uint i = 0; i < s_nlist; i++)
        if (section(s_list[i], out) && !strcmp(out->name, name)) return true;
    return false;
}

const char *profile_source(const char *name)
{
    return store_get('P', name) ? "stored" : store_get('F', name) ? "sd" : "";
}

static int near(uint a, uint b, uint tol) { return !a || (a > b ? a - b : b - a) <= tol; }

static bool fits(const profile_t *p, const fingerprint_t *f)
{
    return p->lines && near(p->lines, f->lines, 1) && near(p->cpl, f->cpl, 3)
        && near(p->hsw, f->hsw, 1) && near(p->vsw, f->vsw, 0);
}

bool profile_match(const fingerprint_t *f, profile_t *out)
{
    const char *name;
    for (uint k = 0; k < 2; k++) {
        int i = 0;
        for (const char *t; (t = store_next(kinds[k], &i, &name)); )
            if (!shadowed(name, k) && load(t, out) && fits(out, f)) return true;
    }
    for (uint i = 0; i < s_nlist; i++)
        if (builtin(i, out) && fits(out, f)) return true;
    return false;
}

static uint sync_index(void)
{
    const tvp_sync_t s = sync_source();
    return s == TVP_SYNC_CS_A || s == TVP_SYNC_CS_B ? 1u : s == TVP_SYNC_SOG1 || s == TVP_SYNC_SOG3 ? 2u : 0u;
}

int profile_reapply(void)
{
    const profile_t *p = &s_cur;
    s_dirty = false;
    tvp_reset();
    int e = tvp_preset("init");
    if (!e) e = tvp_select_input(sync_input());
    if (!e) e = tvp_set_sync_source(sync_source());
    if (!e) e = tvp_set_pll(p->pll, sync_line_hz());
    const tvp_setting_t s[] = {
        { TVP_R_COARSE_GAIN, p->coarse[0] }, { TVP_G_COARSE_GAIN, p->coarse[1] }, { TVP_B_COARSE_GAIN, p->coarse[2] },
        { TVP_R_FINE_GAIN, p->fine[0] },  { TVP_G_FINE_GAIN, p->fine[1] },  { TVP_B_FINE_GAIN, p->fine[2] },
        { TVP_R_FINE_OFFSET, 0x200u + (uint)p->offset[0] }, { TVP_G_FINE_OFFSET, 0x200u + (uint)p->offset[1] },
        { TVP_B_FINE_OFFSET, 0x200u + (uint)p->offset[2] },
        { TVP_PHASE, p->phase[sync_index()] },
    };
    if (!e) e = tvp_apply(s, count_of(s));
    return e;
}

int profile_activate(const profile_t *base)
{
    s_cur = *base;
    slot_apply_default(&s_cur);
    tables_select(s_cur.t332, s_cur.t565);
    return profile_reapply();
}

void profile_boot(void)
{
    profile_t p;
    profile_find("generic", &p);
    profile_activate(&p);
    profile_start();
}

static const tvp_field_t coarse_field[3] = { TVP_R_COARSE_GAIN, TVP_G_COARSE_GAIN, TVP_B_COARSE_GAIN };
static const tvp_field_t fine_field[3]   = { TVP_R_FINE_GAIN, TVP_G_FINE_GAIN, TVP_B_FINE_GAIN };
static const tvp_field_t offset_field[3] = { TVP_R_FINE_OFFSET, TVP_G_FINE_OFFSET, TVP_B_FINE_OFFSET };

// The TVP's live values (`fld set phase`, `tvp pll`, `reg`) and the table
// sets into the active profile, unless `profile set` changed it since the last apply.
void profile_snapshot(void)
{
    uint32_t v;
    if (s_dirty) return;
    snprintf(s_cur.t332, sizeof s_cur.t332, "%s", tables_current(LUT_332));
    snprintf(s_cur.t565, sizeof s_cur.t565, "%s", tables_current(LUT_565));
    if (!tvp_field_get(TVP_PHASE, &v))         s_cur.phase[sync_index()] = v;
    for (uint c = 0; c < 3; c++) {
        if (!tvp_field_get(coarse_field[c], &v)) s_cur.coarse[c] = v;
        if (!tvp_field_get(fine_field[c], &v))   s_cur.fine[c] = v;
        if (!tvp_field_get(offset_field[c], &v)) s_cur.offset[c] = (int)v - 0x200;
    }
    if (!tvp_field_get(TVP_PLL_DIV, &v))       s_cur.pll = v;
}

// p NULL: the active profile as it is (its table sets too).
static void use(const profile_t *p)
{
    view_stop();
    int e;
    if (p) e = profile_activate(p);
    else { tables_select(s_cur.t332, s_cur.t565); e = profile_reapply(); }
    profile_start();
    if (e) printf("TVP error %d\n", e);
    osd_message("%s%s%s", s_cur.name, slot_active()[0] ? " / " : "", slot_active());
}

void profile_use_active(void) { use(NULL); }

// After the sources changed: the active profile again by name, from where it is
// now (its slot and tables too); detection looks again.
void profile_reload(void)
{
    profile_t p;
    if (profile_find(s_cur.name, &p)) use(&p);
    sync_unlock();
}

uint profile_count(void)
{
    char n[sizeof s_cur.name];
    uint i = 0;
    while (profile_name(i, n, sizeof n)) i++;
    return i;
}

// Stored ones, the SD card's, then the built-in ones, each name once.
bool profile_name(uint i, char *out, size_t size)
{
    const char *name;
    for (uint s = 0; s < 2; s++) {
        int k = 0;
        for (const char *r; (r = store_next(kinds[s], &k, &name)); )
            if (!shadowed(name, s) && !i--) { snprintf(out, size, "%s", name); return true; }
    }
    profile_t p;
    for (uint b = 0; b < s_nlist; b++)
        if (builtin(b, &p) && !i--) { snprintf(out, size, "%s", p.name); return true; }
    return false;
}

bool profile_use(const char *name)
{
    profile_t p;
    if (!profile_find(name, &p)) return false;
    profile_set_auto(false);
    use(&p);
    return true;
}

bool profile_save(void)
{
    static char t[STORE_TEXT];
    profile_snapshot();
    profile_text(&s_cur, t, sizeof t, 0);
    return store_put('P', s_cur.name, t);
}

bool profile_fits_source(void) { return !s_cur.lines || fits(&s_cur, sync_fingerprint()); }

// The active profile with the live TVP values and the source's fingerprint,
// stored as name, which becomes the active one.
static bool save_as(const char *name)
{
    static char t[STORE_TEXT];
    const fingerprint_t *f = sync_fingerprint();
    if (!f->lines || strlen(name) >= sizeof s_cur.name) return false;
    profile_snapshot();
    profile_t p = s_cur;
    strcpy(p.name, name);
    p.lines = f->lines; p.cpl = f->cpl; p.hsw = f->hsw; p.vsw = f->vsw;
    profile_text(&p, t, sizeof t, 0);
    if (!store_put('P', p.name, t)) return false;
    s_cur = p;
    slot_clear();
    return true;
}

bool profile_save_new(char *name, size_t size)
{
    profile_t p;
    for (uint i = 1; i < 100; i++) {
        snprintf(name, size, "user%u", i);
        if (!profile_find(name, &p)) return save_as(name);
    }
    return false;
}

// A stored profile, its slots and its default slot.
static bool rename_profile(const char *from, const char *to)
{
    static char t[STORE_TEXT];
    profile_t p;
    const char *r = store_get('P', from);
    if (!r || !load(r, &p) || store_get('P', to) || strlen(to) >= sizeof p.name) return false;
    strcpy(p.name, to);
    profile_text(&p, t, sizeof t, 0);
    if (!store_put('P', to, t) || !store_del('P', from) || !slot_rename(from, to)) return false;
    if (!strcmp(s_cur.name, from)) strcpy(s_cur.name, to);
    return true;
}

uint profile_phase(void) { return s_cur.phase[sync_index()]; }

void profile_set_phase(uint v)
{
    s_cur.phase[sync_index()] = v & 31u;
    tvp_field_set(TVP_PHASE, v & 31u);
}

void profile_set_pll(uint v)
{
    s_cur.pll = v;
    tvp_set_pll(v, sync_line_hz());
}

void profile_set_coarse(uint ch, uint v)
{
    s_cur.coarse[ch] = v;
    tvp_field_set(coarse_field[ch], v);
}

void profile_set_fine(uint ch, uint v)
{
    s_cur.fine[ch] = v;
    tvp_field_set(fine_field[ch], v);
}

void profile_set_offset(uint ch, int v)
{
    s_cur.offset[ch] = v;
    tvp_field_set(offset_field[ch], 0x200u + (uint)v);
}

static void show(void)
{
    static char t[STORE_TEXT];
    profile_text(&s_cur, t, sizeof t, 1);
    printf("[%s]\n%s# slot %s, auto %s, sync %s\n", s_cur.name, t, slot_active()[0] ? slot_active() : "none",
           s_auto ? "on" : "off", tvp_sync_name(sync_source()));
}

void cmd_profile(int argc, char **argv)
{
    const char *a = argc >= 2 ? argv[1] : "";
    profile_t p;
    static char t[STORE_TEXT];
    if (!a[0]) {
        show();
    } else if (!strcmp(a, "list")) {
        char n[sizeof s_cur.name];
        for (uint i = 0; profile_name(i, n, sizeof n); i++)
            printf("  %s%s%s%s%s\n", n, profile_source(n)[0] ? " (" : "", profile_source(n), profile_source(n)[0] ? ")" : "",
                   !strcmp(n, s_cur.name) ? " (active)" : "");
    } else if (!strcmp(a, "auto") && argc == 3) {
        profile_set_auto(!strcmp(argv[2], "on"));
    } else if (!strcmp(a, "set") && argc >= 4) {
        char v[64] = "";
        for (int i = 3; i < argc; i++) snprintf(v + strlen(v), sizeof v - strlen(v), "%s%s", i > 3 ? " " : "", argv[i]);
        if (!set(s_drafting ? &s_draft : &s_cur, argv[2], v, 0)) { printf("error: unknown key or bad value\n"); return; }
        s_dirty |= !s_drafting;
    } else if (!strcmp(a, "apply")) {
        use(NULL);
    } else if (!strcmp(a, "new") && argc == 3) {
        defaults(&s_draft, argv[2]);
        s_drafting = true;
    } else if (!strcmp(a, "save") && argc == 3 && !s_drafting && strcmp(argv[2], s_cur.name)) {
        printf(save_as(argv[2]) ? "saved %s, with the source's fingerprint\n"
                                : "error: no signal, name too long or flash full (%s)\n", argv[2]);
    } else if (!strcmp(a, "rename") && argc == 4) {
        printf(rename_profile(argv[2], argv[3]) ? "renamed\n" : "error: no stored '%s', or '%s' taken or too long\n", argv[2], argv[3]);
    } else if (!strcmp(a, "save")) {
        profile_t *q = s_drafting ? &s_draft : &s_cur;
        if (!s_drafting) profile_snapshot();
        if (argc == 3 && !set(q, "name", argv[2], 0)) { printf("error: name too long\n"); return; }
        profile_text(q, t, sizeof t, 0);
        printf(store_put('P', q->name, t) ? "saved %s\n" : "error: flash full or write failed (%s)\n", q->name);
        if (s_drafting) sync_unlock();     // detection looks again
        s_drafting = false;
    } else if (!strcmp(a, "delete") && argc == 3) {
        printf(store_del('P', argv[2]) ? "deleted\n" : "error: no stored profile '%s'\n", argv[2]);
    } else if (!strcmp(a, "measure")) {
        const fingerprint_t *f = sync_fingerprint();
        printf("match.lines = %u\nmatch.cpl = %u\nmatch.hsw = %u\nmatch.vsw = %u\n", f->lines, f->cpl, f->hsw, f->vsw);
    } else if (!strcmp(a, "unknown")) {
        for (uint i = 0; profile_unknown(i); i++)
            printf("  lines %u, clocks/line %u, hsync %u, vsync %u\n", s_unknown[i].lines, s_unknown[i].cpl,
                   s_unknown[i].hsw, s_unknown[i].vsw);
        if (!s_nunknown) printf("none\n");
    } else if (argc == 2 && strcmp(a, "help") && profile_use(a)) {
    } else {
        printf("  profile                  the active profile, with the live changes\n"
               "  profile list             stored and built-in profiles\n"
               "  profile <name>           use it (turns auto off)\n"
               "  profile auto on|off      choose by the source's fingerprint\n"
               "  profile set <key> <val>  change a key of the active profile (or the new one)\n"
               "  profile apply            set the TVP and capture up from the active profile\n"
               "  profile new <name>       a new profile from the defaults, `set` keys, `save`\n"
               "                           (tools/push.py); the active one is not touched\n"
               "  profile save [name]      store the new profile, or the active one with the\n"
               "                           live TVP values (phase, gains, pll); another name:\n"
               "                           a new profile with the source's fingerprint\n"
               "  profile rename <a> <b>   a stored profile, with its slots\n"
               "  profile delete <name>    a stored profile (a built-in one comes back)\n"
               "  profile measure          the source's fingerprint as match lines\n"
               "  profile unknown          fingerprints no profile matched\n");
        return;
    }
    if (!strcmp(a, "set") && !s_drafting) printf("(not applied: `profile apply`)\n");
}

// The active profile's window and format into the view.
bool profile_start(void)
{
    const view_cfg_t c = { s_cur.x0, s_cur.y0, s_cur.w, s_cur.format, s_cur.pick, s_cur.dbl };
    view_stop();
    return view_start(&c);
}


static void restart(void)
{
    if (!profile_start()) printf("error: window or format not usable\n");
}

// Changes go to the active profile (`profile save` or `slot save` keeps them).
void cmd_capture(int argc, char **argv)
{
    const char *a = argc >= 2 ? argv[1] : "";
    profile_t *p = &s_cur;
    if (!strcmp(a, "on")) {
        restart();
    } else if (!strcmp(a, "off")) {
        view_stop();
    } else if (!strcmp(a, "single") || !strcmp(a, "double")) {
        p->dbl = a[0] == 'd';
        restart();
    } else if (!strcmp(a, "format") && argc == 3) {
        video_fmt_t f = VIDEO_RGB332;
        while (f < VIDEO_NFMT && strcmp(argv[2], video_fmt_name(f))) f++;
        if (f == VIDEO_NFMT) { printf("error: rgb332-640, rgb565-320 or rgb565-640\n"); return; }
        p->format = f;
        restart();
    } else if (!strcmp(a, "window") && (argc == 4 || argc == 5)) {
        p->x0 = (uint)strtoul(argv[2], NULL, 0);
        p->y0 = (uint)strtoul(argv[3], NULL, 0);
        if (argc == 5) p->w = (uint)strtoul(argv[4], NULL, 0);
        restart();
    } else if (!strcmp(a, "pick") && argc == 3) {
        p->pick = argv[2][0] == '1';
        restart();
    } else if (!strcmp(a, "reset")) {
        cap_stats_reset();
        printf("counters cleared\n");
        return;
    } else if (a[0]) {
        printf("  capture                 counters since the last reset\n"
               "  capture on|off          start or stop (on at boot)\n"
               "  capture format <name>   rgb332-640, rgb565-320, rgb565-640 (ENTER steps)\n"
               "  capture single|double   one framebuffer, or two where they fit (UP)\n"
               "  capture pick 0|1        rgb565-320: which sample of each pair\n"
               "  capture window <x0> <y0> [w]  samples from HSOUT, lines from VSOUT; w a\n"
               "                          multiple of 8\n"
               "  capture reset           clear the counters\n");
        return;
    }
    const view_cfg_t *c = view_cfg();
    const uint64_t us = cap_stats_us();
    printf("capture %s, %s %s, pick %u, window x0 %u y0 %u w %u, %lu.%lu s\n", view_running() ? "on" : "off",
           video_fmt_name(p->format), video_double() ? "double" : "single", c->pick, c->x0, c->y0, c->w,
           (unsigned long)(us / 1000000u), (unsigned long)(us / 100000u % 10u));
    cap_stats_print();
}
