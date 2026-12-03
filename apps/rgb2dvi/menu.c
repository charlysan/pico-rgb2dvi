#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "version.h"
#include "video.h"
#include "osd.h"
#include "buttons.h"
#include "profile.h"
#include "view.h"
#include "tables.h"
#include "slot.h"
#include "learn.h"
#include "menu.h"
#include "crt.h"
#include "card.h"

#define IDLE_US 10000000    // closes after this long without input
#define DEPTH   4
#define SLOTS   8           // numbered positions under Slots > Save

typedef enum { ITEM_SUB, ITEM_KNOB, ITEM_TOGGLE, ITEM_LIST, ITEM_ACTION } item_kind_t;

typedef struct item {
    const char         *name;
    item_kind_t         kind;
    bool              (*shown)(void);       // NULL: always
    bool                confirm;            // ask before acting
    const struct item  *sub;                // SUB
    uint                nsub;
    int               (*get)(void);         // KNOB; TOGGLE as 0/1
    void              (*set)(int);
    void              (*fmt)(char *s, size_t n, int v);    // KNOB, NULL: %d
    uint              (*count)(void);       // LIST
    void              (*label)(uint i, char *s, size_t n);
    bool              (*ok)(uint i);        // LIST, NULL: every entry
    void              (*pick)(uint i);      // LIST, after the menu closes (the next press reopens it here)
    void              (*run)(void);         // ACTION, after the menu closes
} item_t;

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// ---- Picture: the active profile's window and format, capture restarted ----

static profile_t *P(void) { return profile_active(); }
static void restart(void) { profile_start(); }

static int  get_x0(void)  { return (int)P()->x0; }
static void set_x0(int v) { P()->x0 = (uint)clamp(v, 0, (int)(P()->pll - P()->w)); restart(); }
static int  get_y0(void)  { return (int)P()->y0; }
static void set_y0(int v) { P()->y0 = (uint)clamp(v, 0, 60); restart(); }
static int  get_w(void)   { return (int)P()->w / 8; }
static void set_w(int v)  { P()->w = (uint)clamp(v, 1, VIDEO_W / 8) * 8u; restart(); }
static void fmt_w(char *s, size_t n, int v) { snprintf(s, n, "%d", v * 8); }

static const video_fmt_t formats[] = { VIDEO_RGB332, VIDEO_RGB565_320, VIDEO_RGB565_640 };
static uint nformats(void) { return count_of(formats); }
static void format_label(uint i, char *s, size_t n)
{
    snprintf(s, n, "%s%s", video_fmt_name(formats[i]), formats[i] == P()->format ? " *" : "");
}
static void format_pick(uint i) { P()->format = formats[i]; restart(); }

static bool fits2(void)      { return video_fmt_double_fits(P()->format); }
static int  get_dbl(void)    { return video_double(); }
static void set_dbl(int v)   { P()->dbl = (uint)v; restart(); }
static bool is320(void)      { return P()->format == VIDEO_RGB565_320; }
static int  get_pick(void)   { return (int)P()->pick; }
static void set_pick(int v)  { P()->pick = (uint)v; restart(); }

static void table_label(uint i, char *s, size_t n)
{
    const char *t = tables_name(i);
    snprintf(s, n, "%s%s", t, !strcmp(t, tables_active()) ? " *" : "");
}

static const item_t picture[] = {
    { "H position", ITEM_KNOB, .get = get_x0, .set = set_x0 },
    { "V position", ITEM_KNOB, .get = get_y0, .set = set_y0 },
    { "Width",      ITEM_KNOB, .get = get_w,  .set = set_w, .fmt = fmt_w },
    { "Format",     ITEM_LIST, .count = nformats, .label = format_label, .pick = format_pick },
    { "Double buf", ITEM_TOGGLE, .shown = fits2, .get = get_dbl, .set = set_dbl },
    { "Pick",       ITEM_TOGGLE, .shown = is320, .get = get_pick, .set = set_pick },
    { "Tables",     ITEM_LIST, .count = tables_count, .label = table_label, .pick = tables_load },
};

// ---- Sampling: written to the TVP and the active profile ----

static int  get_phase(void)  { return (int)profile_phase(); }
static void set_phase(int v) { profile_set_phase((uint)(v & 31)); }
static int  get_pll(void)    { return (int)P()->pll; }
static void set_pll(int v)   { profile_set_pll((uint)clamp(v, 200, 4095)); }
// Coarse gain 0-15 (0.5 + 0.1 n), fine gain 0-255; offset in steps of 4 (a
// quarter of a 6-bit code), -512..508.
#define FINE(c) \
    static int  get_coarse_##c(void)  { return (int)P()->coarse[c]; } \
    static void set_coarse_##c(int v) { profile_set_coarse(c, (uint)clamp(v, 0, 15)); } \
    static int  get_fine_##c(void)  { return (int)P()->fine[c]; } \
    static void set_fine_##c(int v) { profile_set_fine(c, (uint)clamp(v, 0, 255)); } \
    static int  get_off_##c(void)   { return P()->offset[c] / 4; } \
    static void set_off_##c(int v)  { profile_set_offset(c, clamp(v, -128, 127) * 4); }
FINE(0) FINE(1) FINE(2)
static void fmt_off(char *s, size_t n, int v) { snprintf(s, n, "%d", v * 4); }

static const item_t sampling[] = {
    { "Phase",       ITEM_KNOB, .get = get_phase,  .set = set_phase },
    { "Samples",     ITEM_KNOB, .get = get_pll,    .set = set_pll },
    { "Coarse R",    ITEM_KNOB, .get = get_coarse_0, .set = set_coarse_0 },
    { "Coarse G",    ITEM_KNOB, .get = get_coarse_1, .set = set_coarse_1 },
    { "Coarse B",    ITEM_KNOB, .get = get_coarse_2, .set = set_coarse_2 },
    { "Fine R",      ITEM_KNOB, .get = get_fine_0, .set = set_fine_0 },
    { "Fine G",      ITEM_KNOB, .get = get_fine_1, .set = set_fine_1 },
    { "Fine B",      ITEM_KNOB, .get = get_fine_2, .set = set_fine_2 },
    { "Offset R",    ITEM_KNOB, .get = get_off_0,  .set = set_off_0, .fmt = fmt_off },
    { "Offset G",    ITEM_KNOB, .get = get_off_1,  .set = set_off_1, .fmt = fmt_off },
    { "Offset B",    ITEM_KNOB, .get = get_off_2,  .set = set_off_2, .fmt = fmt_off },
};

// ---- Profile ----

static void profile_label(uint i, char *s, size_t n)
{
    char name[24];
    profile_name(i, name, sizeof name);
    snprintf(s, n, "%s%s", name, !strcmp(name, P()->name) ? " *" : "");
}

static void profile_pick(uint i)
{
    char name[24];
    if (profile_name(i, name, sizeof name)) profile_use(name);
}

static int  get_auto(void)  { return profile_auto(); }
static void set_auto(int v) { profile_set_auto(v); }

static void save_profile(void)
{
    if (!profile_fits_source()) { osd_message("Source doesn't match %s, use Save as new", P()->name); return; }
    osd_message(profile_save() ? "Saved %s" : "Not saved (flash full?): %s", P()->name);
}

static void save_new(void)
{
    char n[24];
    if (profile_save_new(n, sizeof n)) osd_message("Saved %s", n);
    else osd_message("Not saved (no signal or flash full)");
}

static void show_unknown(void)
{
    const fingerprint_t *f = profile_unknown(0);
    if (!f) { osd_message("No unknown sources"); return; }
    uint n = 1;
    while (profile_unknown(n)) n++;
    osd_message("Unknown: %u lines, %u clocks, hsync %u%s", f->lines, f->cpl, f->hsw, n > 1 ? " (+more)" : "");
}

static const item_t profile[] = {
    { "Select",      ITEM_LIST, .confirm = true, .count = profile_count, .label = profile_label,
                     .pick = profile_pick },
    { "Auto detect", ITEM_TOGGLE, .get = get_auto, .set = set_auto },
    { "Save",        ITEM_ACTION, .confirm = true, .run = save_profile },
    { "Save as new", ITEM_ACTION, .confirm = true, .run = save_new },
    { "Unknown",     ITEM_ACTION, .run = show_unknown },
};

// ---- Slots of the active profile ----

static void slots_label(uint i, char *s, size_t n)
{
    const char *t = slot_name(i), *d = slot_default();
    snprintf(s, n, "%s%s%s", t, d && !strcmp(d, t) ? " (def)" : "", !strcmp(t, slot_active()) ? " *" : "");
}

static void pick_load(uint i) { slot_load(slot_name(i)); }

static uint nslots(void) { return SLOTS; }
static void pos_name(uint i, char *s, size_t n) { snprintf(s, n, "%u", i + 1u); }
static void pos_label(uint i, char *s, size_t n)
{
    char name[4];
    pos_name(i, name, sizeof name);
    bool used = false;
    for (uint k = 0; slot_name(k); k++) used |= !strcmp(slot_name(k), name);
    snprintf(s, n, "%s  %s", name, used ? "(used)" : "-");
}
static void pick_save(uint i)
{
    char name[4];
    pos_name(i, name, sizeof name);
    osd_message(slot_save(name) ? "Saved %s / %s" : "Not saved (flash full?) %s / %s", P()->name, name);
}

static uint ndefault(void) { return slot_count() + 1u; }
static void default_label(uint i, char *s, size_t n)
{
    if (i) slots_label(i - 1u, s, n);
    else   snprintf(s, n, "off%s", slot_default() ? "" : " *");
}
static void default_pick(uint i) { slot_set_default(i ? slot_name(i - 1u) : NULL); }
static void pick_delete(uint i)  { slot_delete(slot_name(i)); }

static const item_t slots[] = {
    { "Load",    ITEM_LIST, .count = slot_count, .label = slots_label, .pick = pick_load },
    { "Save",    ITEM_LIST, .confirm = true, .count = nslots, .label = pos_label, .pick = pick_save },
    { "Default", ITEM_LIST, .confirm = true, .count = ndefault, .label = default_label, .pick = default_pick },
    { "Delete",  ITEM_LIST, .confirm = true, .count = slot_count, .label = slots_label,
                 .pick = pick_delete },
};

// ---- Input: connector and sync (stored) ----

static const char *const in_label[TVP_NIN] = { "SCART", "IDC", "DE-15" };
static uint ninputs(void) { return TVP_NIN; }
static void input_label(uint i, char *s, size_t n)
{
    snprintf(s, n, "%s%s", in_label[i], i == (uint)sync_input() ? " *" : "");
}
static void input_pick(uint i)
{
    // A sync the new connector lacks falls back to auto.
    const uint m = sync_mode_ok(i, sync_mode()) ? sync_mode() : 0u;
    sync_set_input((tvp_input_t)i, m);
}

// SCART's composite sync (pin 20) reaches the TVP through SOGIN_1: say csync.
static const char *sync_shown(void)
{
    return sync_source() == TVP_SYNC_SOG1 ? "csync" : tvp_sync_name(sync_source());
}

static uint nsyncs(void) { return 4u; }
static bool mode_ok(uint i) { return sync_mode_ok(sync_input(), i); }
static void mode_label(uint i, char *s, size_t n)
{
    const char *name = sync_input() == TVP_IN_SCART && i == 3 ? "csync (sog)" : sync_mode_name(i);
    snprintf(s, n, "%s%s%s", name, i == sync_mode() ? " *" : "",
             mode_ok(i) ? "" : " (n/a)");
}
static void mode_pick(uint i) { sync_set_input(sync_input(), i); }

static const item_t input[] = {
    { "Connector", ITEM_LIST, .count = ninputs, .label = input_label, .pick = input_pick },
    { "Sync",      ITEM_LIST, .count = nsyncs, .label = mode_label, .ok = mode_ok, .pick = mode_pick },
};

// ---- OSD, Remote, Info ----

static bool s_hold;             // the status line stays (refreshed), messages still come and go

static void show_status(void)  { cmd_info(1, NULL); }
static void show_capture(void) { char *a[] = { "info", "capture" }; cmd_info(2, a); }
static void show_version(void) { osd_message("rgb2dvi %s", RGB2DVI_VERSION); }
static int  get_hold(void)     { return s_hold; }
static void set_hold(int v)
{
    s_hold = v;
    if (v) view_measure_px();
    else   video_osd_hide();
}

static const item_t osd[] = {
    { "Status",  ITEM_ACTION, .run = show_status },
    { "Capture", ITEM_ACTION, .run = show_capture },
    { "Hold",    ITEM_TOGGLE, .get = get_hold, .set = set_hold },
};

static void sd_load(void) { card_load(false); }

static const item_t sdcard[] = {
    { "Import configs from card", ITEM_ACTION, .confirm = true, .run = sd_load },
    { "Write report", ITEM_ACTION, .confirm = true, .run = report },
    { "Clear card configs", ITEM_ACTION, .confirm = true, .run = card_clear },
};

static const item_t remote[] = {
    { "Learn", ITEM_ACTION, .run = learn_start },
};

static const item_t info[] = {
    { "Version", ITEM_ACTION, .run = show_version },
    { "Status",  ITEM_ACTION, .run = show_status },
    { "Capture", ITEM_ACTION, .run = show_capture },
};

#define SUB(n, list) { n, ITEM_SUB, .sub = list, .nsub = count_of(list) }

// ---- CRT: global, stored when the menu closes ----

static int  get_scan(void)  { return (int)crt_scan(); }
static void set_scan(int v) { crt_set_scan((uint)clamp(v, 0, 4)); }
static void fmt_scan(char *s, size_t n, int v) { snprintf(s, n, "%s", crt_scan_name((uint)v)); }
static int  get_align(void)  { return crt_top(); }
static void set_align(int v) { crt_set_top(clamp(v, 0, 1)); }
static void fmt_align(char *s, size_t n, int v) { snprintf(s, n, "%s", v ? "top" : "bottom"); }

static int  get_boost(void)  { return (int)crt_boost(); }
static void set_boost(int v) { crt_set_boost((uint)clamp(v, 0, 3)); }
static void fmt_boost(char *s, size_t n, int v) { if (v) snprintf(s, n, "%d", v); else snprintf(s, n, "off"); }

static int  get_blend(void)  { return (int)crt_blend(); }
static void set_blend(int v) { crt_set_blend((uint)clamp(v, 0, 2)); }
static void fmt_blend(char *s, size_t n, int v) { snprintf(s, n, "%s", crt_blend_name((uint)v)); }

static const item_t crt[] = {
    { "Scanlines", ITEM_KNOB, .get = get_scan,  .set = set_scan,  .fmt = fmt_scan },
    { "Align",     ITEM_KNOB, .get = get_align, .set = set_align, .fmt = fmt_align },
    { "Boost",     ITEM_KNOB, .get = get_boost, .set = set_boost, .fmt = fmt_boost },
    { "Blend",     ITEM_KNOB, .get = get_blend, .set = set_blend, .fmt = fmt_blend },
};

static const item_t top[] = {
    SUB("Input",    input),
    SUB("Picture",  picture),
    SUB("Sampling", sampling),
    SUB("CRT",      crt),
    SUB("Profile",  profile),
    SUB("Slots",    slots),
    SUB("OSD",      osd),
    SUB("SD card",  sdcard),
    SUB("Remote",   remote),
    SUB("Info",     info),
};

// 240p, 288p, ... from the lines per frame (interlace is not detected yet).
static void mode_name(uint lines, char *s, size_t n)
{
    static const struct { uint lo, hi; const char *name; } modes[] = {
        { 258, 268, "240p" }, { 307, 318, "288p" }, { 520, 530, "480i" }, { 620, 630, "576i" },
    };
    for (uint i = 0; i < count_of(modes); i++)
        if (lines >= modes[i].lo && lines <= modes[i].hi) { snprintf(s, n, "%s", modes[i].name); return; }
    snprintf(s, n, "%u lines", lines);
}

// Status 1, the source: profile/slot, mode, pixels across, rates, sync.
static void status_text(char *text, size_t n)
{
    const fingerprint_t *f = sync_reading();
    const uint v100 = f->lines && f->cpl ? (uint)(2700000000ull / ((uint64_t)f->cpl * f->lines)) : 0u;
    const uint h100 = f->cpl ? (uint)(2700000u / f->cpl) : 0u;      // kHz x 100
    const char *slot = slot_active();
    char mode[16], px[8] = "--";
    mode_name(f->lines, mode, sizeof mode);
    if (view_px() > 0) snprintf(px, sizeof px, "%d", view_px());
    snprintf(text, n, "%s%s%s  %s  %s px  H %u.%02u kHz  V %u.%02u Hz  %s%s", P()->name, slot[0] ? "/" : "", slot,
             mode, px, h100 / 100u, h100 % 100u, v100 / 100u, v100 % 100u, sync_shown(),
             profile_auto() ? "" : "  manual");
}

// Status 2, the capture: samples per line, window, format, buffering, phase, tables.
static void capture_text(char *text, size_t n)
{
    snprintf(text, n, "%u smp  win %u %u %u  %s %s  ph %u  tbl %s", P()->pll, P()->x0, P()->y0, P()->w,
             video_fmt_name(P()->format), video_double() ? "double" : "single", profile_phase(),
             tables_active());
}

// info: status 1 (measures the pixels first); info capture: status 2.
void cmd_info(int argc, char **argv)
{
    char text[96];
    if (argc >= 2 && !strcmp(argv[1], "capture")) {
        capture_text(text, sizeof text);
    } else {
        view_measure_px();
        status_text(text, sizeof text);
    }
    printf("%s\n", text);
    osd_message_ms(4000, "%s", text);
}

// Hold: the status line again every 500 ms, after any message.
static void status_poll(uint64_t now)
{
    static uint64_t next;
    if (!s_hold || now < next) return;
    next = now + 500000u;
    char text[96];
    status_text(text, sizeof text);
    osd_held(text);
}

// ---- engine (ttl2dvi's) ----

// A level lists either static items, or the entries of its owner's LIST.
typedef struct {
    const item_t *owner;        // NULL at the top
    const item_t *items;        // NULL: a LIST
    uint          n, sel;
} level_t;

typedef enum { BROWSE, EDIT, CONFIRM } state_t;

static level_t       s_lv[DEPTH];
static int           s_depth = -1;  // -1: closed
static int           s_saved = -1;  // depth when it timed out, to reopen there
static state_t       s_state;
static const item_t *s_pend;        // CONFIRM: what, and with which value
static int           s_arg;
static bool          s_yes;
static uint64_t      s_last;

static level_t *lv(void) { return &s_lv[s_depth]; }

static bool visible(const level_t *l, uint i)
{
    return !l->items || !l->items[i].shown || l->items[i].shown();
}

static void move(int dir)
{
    level_t *l = lv();
    if (!l->n) return;
    for (uint k = 0; k < l->n; k++) {
        l->sel = (l->sel + l->n + (uint)dir) % l->n;
        if (visible(l, l->sel)) return;
    }
}

static void push(const item_t *owner, const item_t *items, uint n)
{
    if (s_depth + 1 >= DEPTH) return;
    s_depth++;
    *lv() = (level_t){ owner, items, n, 0 };
    if (n && !visible(lv(), 0)) move(1);
}

static void menu_close(void)
{
    if (!crt_save()) osd_message("CRT settings not saved (flash?)");
    s_depth = -1;
    s_saved = -1;
    s_state = BROWSE;
    osd_menu_close();
}

// Timed out: keep the levels to reopen at the same place.
static void menu_sleep(void)
{
    const int d = s_depth;
    menu_close();
    s_saved = d;
}

// Lists may have changed while closed: count them again, keep sel in range.
static void menu_wake(void)
{
    s_depth = s_saved;
    s_saved = -1;
    for (int d = 0; d <= s_depth; d++) {
        level_t *l = &s_lv[d];
        if (!l->items) l->n = l->owner->count();
        if (l->sel >= l->n) l->sel = l->n ? l->n - 1u : 0u;
    }
}

static void act(const item_t *it, int arg)
{
    switch (it->kind) {
    case ITEM_TOGGLE: it->set(arg); break;
    case ITEM_LIST:   menu_sleep(); it->pick((uint)arg); break;
    case ITEM_ACTION: menu_sleep(); it->run(); break;
    default: break;
    }
}

static void ask(const item_t *it, int arg)
{
    if (!it->confirm) { act(it, arg); return; }
    s_state = CONFIRM;
    s_pend  = it;
    s_arg   = arg;
    s_yes   = false;
}

static void value(const item_t *it, char *s, size_t n)
{
    if (it->kind == ITEM_TOGGLE)    snprintf(s, n, "%s", it->get() ? "on" : "off");
    else if (it->kind != ITEM_KNOB) s[0] = 0;
    else if (it->fmt)               it->fmt(s, n, it->get());
    else                            snprintf(s, n, "%d", it->get());
}

static void draw(void)
{
    const level_t *l = lv();
    const char *title = l->owner ? l->owner->name : "Menu";
    char text[80], what[32], v[16];

    if (s_state == CONFIRM) {
        if (s_pend->kind == ITEM_LIST) s_pend->label((uint)s_arg, what, sizeof what);
        else if (s_pend->kind == ITEM_TOGGLE) snprintf(what, sizeof what, "%s %s",
                                                       s_pend->name, s_arg ? "on" : "off");
        else snprintf(what, sizeof what, "%s", s_pend->name);
        snprintf(text, sizeof text, "%-8s  %s?  %s", title, what,
                 s_yes ? " No  [Yes]" : "[No]  Yes ");
    } else if (!l->items) {
        if (l->n) l->owner->label(l->sel, what, sizeof what);
        else      snprintf(what, sizeof what, "(none)");
        snprintf(text, sizeof text, "%-8s  <  %-16s  >", title, what);
    } else {
        const item_t *it = &l->items[l->sel];
        value(it, v, sizeof v);
        if (s_state == EDIT)
            snprintf(text, sizeof text, "%-8s  >  %-12s [%6s]", title, it->name, v);
        else
            snprintf(text, sizeof text, "%-8s  <  %-12s %6s   >", title, it->name, v);
    }
    osd_menu(text);
}

static void handle(uint ev)
{
    if (s_state == CONFIRM) {
        if (ev == EV_UP || ev == EV_DOWN) s_yes = !s_yes;
        if (ev == EV_ENTER || ev == EV_BACK) {
            s_state = BROWSE;
            if (ev == EV_ENTER && s_yes) act(s_pend, s_arg);
        }
        return;
    }

    level_t *l = lv();
    const item_t *it = l->items ? &l->items[l->sel] : NULL;

    if (s_state == EDIT) {
        if (ev == EV_UP)   it->set(it->get() - 1);
        if (ev == EV_DOWN) it->set(it->get() + 1);
        if (ev == EV_ENTER || ev == EV_BACK) s_state = BROWSE;
        return;
    }

    switch (ev) {
    case EV_UP:   move(-1); break;
    case EV_DOWN: move(1);  break;
    case EV_BACK: if (--s_depth < 0) menu_close(); break;
    case EV_ENTER:
        if (!it) {
            if (l->n && (!l->owner->ok || l->owner->ok(l->sel))) ask(l->owner, (int)l->sel);
            break;
        }
        switch (it->kind) {
        case ITEM_SUB:    push(it, it->sub, it->nsub); break;
        case ITEM_KNOB:   s_state = EDIT; break;
        case ITEM_TOGGLE: ask(it, !it->get()); break;
        case ITEM_LIST:   push(it, NULL, it->count()); break;
        case ITEM_ACTION: ask(it, 0); break;
        }
        break;
    }
}

void menu_poll(uint ev)
{
    const uint64_t now = time_us_64();

    if (s_depth < 0) {
        if (s_saved >= 0 && (ev & (EV_ENTER | EV_UP | EV_DOWN))) {
            menu_wake();            // this press only reopens it
            s_last = now;
            draw();
        } else if (ev & EV_ENTER) {
            push(NULL, top, count_of(top));
            s_last = now;
            draw();
        } else {
            status_poll(now);
        }
        return;
    }
    if (!ev) {
        if (now - s_last >= IDLE_US) menu_sleep();
        return;
    }
    s_last = now;
    for (uint b = EV_UP; b <= EV_BACK && s_depth >= 0; b <<= 1)
        if (ev & b) handle(b);
    if (s_depth >= 0) draw();
}
