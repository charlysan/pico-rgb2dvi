#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "store.h"
#include "sync.h"

#define PERIOD_US 100000u
#define STEADY    3u        // equal reads before a lock
#define HOLD      5u        // reads without sync before SYNC_LOST
#define HUNT      10u       // reads without sync between sync source tries

// Sync sources per input: HV, CS, SOG; NSYNC if the connector has none.
enum { SYNC_AUTO, SYNC_HV, SYNC_CS, SYNC_SOG, NSYNCMODE };
static const char *const mode_name[NSYNCMODE] = { "auto", "hv", "cs", "sog" };
static const tvp_sync_t by_input[TVP_NIN][3] = {
    [TVP_IN_SCART] = { TVP_NSYNC,     TVP_NSYNC,     TVP_SYNC_SOG1 },
    [TVP_IN_IDC]   = { TVP_SYNC_HV_A, TVP_SYNC_CS_A, TVP_NSYNC },
    [TVP_IN_DE15]  = { TVP_SYNC_HV_B, TVP_SYNC_CS_B, TVP_SYNC_SOG3 },
};

static tvp_input_t s_input = TVP_IN_DE15;
static uint       s_mode = SYNC_AUTO, s_try;    // s_try: auto's current kind (0 HV, 1 CS, 2 SOG)
static tvp_sync_t s_sync = TVP_SYNC_HV_B;
static uint32_t   s_hz = 15734;
static bool       s_locked, s_changed;
static uint       s_steady, s_lost;
static fingerprint_t s_last, s_fp;

tvp_sync_t sync_source(void)                 { return s_sync; }
tvp_input_t sync_input(void)                 { return s_input; }
uint sync_mode(void)                         { return s_mode; }
const char *sync_mode_name(uint m)           { return m < NSYNCMODE ? mode_name[m] : ""; }
bool sync_mode_ok(tvp_input_t in, uint m)    { return m == SYNC_AUTO || (m < NSYNCMODE && by_input[in][m - 1] != TVP_NSYNC); }
uint32_t sync_line_hz(void)                  { return s_hz; }
const fingerprint_t *sync_fingerprint(void)  { return &s_fp; }
const fingerprint_t *sync_reading(void)      { return &s_last; }
void sync_unlock(void)                       { s_locked = false; }

// HSYNC width may move by a clock between reads.
bool sync_same(const fingerprint_t *a, const fingerprint_t *b)
{
    return a->lines == b->lines && a->vsw == b->vsw
        && a->cpl + 3 >= b->cpl && b->cpl + 3 >= a->cpl && a->hsw + 2 >= b->hsw && b->hsw + 2 >= a->hsw;
}

static void set_sync(tvp_sync_t s)
{
    s_sync = s;
    tvp_set_sync_source(s);
}

// Auto: the input's next sync source that exists, wrapping.
static void hunt(void)
{
    for (uint k = 0; k < 3; k++) {
        s_try = (s_try + 1u) % 3u;
        if (by_input[s_input][s_try] != TVP_NSYNC) break;
    }
    set_sync(by_input[s_input][s_try]);
}

static void first_sync(void)
{
    s_try = 0;
    if (s_mode != SYNC_AUTO)                     s_sync = by_input[s_input][s_mode - 1];
    else if (by_input[s_input][0] != TVP_NSYNC)  s_sync = by_input[s_input][0];
    else { s_try = 2; s_sync = by_input[s_input][2]; }
}

bool sync_set_input(tvp_input_t in, uint mode)
{
    if (in >= TVP_NIN || !sync_mode_ok(in, mode)) return false;
    s_input = in;
    s_mode  = mode;
    first_sync();
    char t[48];
    snprintf(t, sizeof t, "input = %s\nsync = %s\n", tvp_input_name(in), mode_name[mode]);
    store_put('C', "input", t);
    s_locked = false;
    s_steady = 0;
    s_changed = true;
    return true;
}

void sync_init(void)
{
    const char *t = store_get('C', "input");
    char in[8], mode[8];
    if (t && sscanf(t, "input = %7s sync = %7s", in, mode) == 2) {
        for (uint i = 0; i < TVP_NIN; i++) if (!strcmp(in, tvp_input_name(i))) s_input = i;
        for (uint m = 0; m < NSYNCMODE; m++) if (!strcmp(mode, mode_name[m])) s_mode = m;
        if (!sync_mode_ok(s_input, s_mode)) s_mode = SYNC_AUTO;
    }
    first_sync();
}

void cmd_input(int argc, char **argv)
{
    tvp_input_t in = s_input;
    uint m = s_mode;
    for (int a = 1; a < argc; a++) {
        bool known = false;
        for (uint i = 0; i < TVP_NIN; i++) if (!strcmp(argv[a], tvp_input_name(i))) in = i, known = true;
        for (uint k = 0; k < NSYNCMODE; k++) if (!strcmp(argv[a], mode_name[k])) m = k, known = true;
        if (!known) {
            printf("  input                          connector and sync\n"
                   "  input [scart|idc|de15] [auto|hv|cs|sog]   set (stored); scart: sog only,\n"
                   "                                 idc: hv or cs, de15: any\n");
            return;
        }
    }
    if (argc > 1 && !sync_set_input(in, m)) { printf("error: %s has no %s sync\n", tvp_input_name(in), mode_name[m]); return; }
    printf("input %s, sync %s (now %s)\n", tvp_input_name(s_input), mode_name[s_mode], tvp_sync_name(s_sync));
}

sync_event_t sync_poll(void)
{
    if (s_changed) { s_changed = false; return SYNC_INPUT; }
    static uint64_t next;
    const uint64_t now = time_us_64();
    if (now < next) return SYNC_NONE;
    next = now + PERIOD_US;
    tvp_status_t s;
    if (tvp_status(&s)) return SYNC_NONE;

    if (!(s.hsd || s.sogd) || s.lines_per_frame < 200 || !s.clocks_per_line) {
        s_steady = 0;
        // Auto: the input's HV, CS, SOG in turn.
        if (++s_lost % HUNT == 0 && s_mode == SYNC_AUTO) hunt();
        if (s_lost == HOLD && s_locked) { s_locked = false; return SYNC_LOST; }
        return SYNC_NONE;
    }
    s_lost = 0;
    const fingerprint_t f = { s.lines_per_frame, s.clocks_per_line, s.hsync_width, s.vsync_width };
    if (!sync_same(&f, &s_last)) { s_last = f; s_steady = 0; return SYNC_NONE; }
    if (s_steady < STEADY) s_steady++;
    if (s_steady < STEADY || (s_locked && sync_same(&f, &s_fp))) return SYNC_NONE;
    s_fp = f;
    s_hz = TVP_REFCLK_HZ / f.cpl;
    s_locked = true;
    return SYNC_LOCKED;
}
