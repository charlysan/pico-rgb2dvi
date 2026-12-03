#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pico/stdlib.h"
#include "osd.h"
#include "buttons.h"
#include "remote.h"
#include "store.h"
#include "learn.h"

#define IDLE_US  60000000   // gives up after this long without input
#define MAX_KEYS 24

// The navigation actions, asked in turn, then the app's shortcuts.
static const struct { const char *label, *action; char rep; } nav[] = {
    { "PREV", "@prev", 'r' }, { "NEXT", "@next", 'r' }, { "ENTER", "@enter", '-' }, { "BACK", "@back", '-' },
};
#define NNAV  count_of(nav)
#define NLIST (s_nsc + 1u)          // the shortcuts, after "Done"
static const learn_shortcut_t *s_sc;
static uint s_nsc;

void learn_init(const learn_shortcut_t *shortcuts, uint n) { s_sc = shortcuts; s_nsc = n; }

static const char *label(uint a)  { return a < NNAV ? nav[a].label : s_sc[a - NNAV].label; }
static const char *action(uint a) { return a < NNAV ? nav[a].action : s_sc[a - NNAV].action; }
static char rep(uint a)           { return a < NNAV ? nav[a].rep : '-'; }

typedef enum { OFF, KEYS, SHORTCUTS, WAITKEY, CONFIRM } state_t;

static state_t  s_state;
static uint     s_step;             // KEYS: the action asked for
static uint     s_sel;              // SHORTCUTS: 0 = Done, else shortcut s_sel - 1
static uint32_t s_code[MAX_KEYS];
static uint8_t  s_act[MAX_KEYS];
static uint     s_n;
static bool     s_yes;
static char     s_note[40];         // the last thing that happened
static uint64_t s_last;

bool learn_active(void) { return s_state != OFF; }

static uint keys_for(uint act)
{
    uint k = 0;
    for (uint i = 0; i < s_n; i++) k += s_act[i] == act;
    return k;
}

static void forget(uint act)
{
    uint j = 0;
    for (uint i = 0; i < s_n; i++)
        if (s_act[i] != act) {
            s_code[j] = s_code[i];
            s_act[j++] = s_act[i];
        }
    s_n = j;
}

static uint picked(void) { return NNAV + s_sel - 1u; }

static void draw(void)
{
    char text[80];
    switch (s_state) {
    case KEYS:
        if (!keys_for(s_step))
            snprintf(text, sizeof text, "Learn %u/%u  Press %s on the remote  %s",
                     s_step + 1, NNAV, label(s_step), s_note);
        else
            snprintf(text, sizeof text, "Learn %u/%u  %s: %u key%s  %s  ENTER: next",
                     s_step + 1, NNAV, label(s_step), keys_for(s_step),
                     keys_for(s_step) == 1 ? "" : "s", s_note);
        break;
    case SHORTCUTS:
        if (!s_sel)
            snprintf(text, sizeof text, "Shortcuts  <  Done, save         >  %s", s_note);
        else
            snprintf(text, sizeof text, "Shortcuts  <  %-10s %-6s  >  %s", label(picked()),
                     keys_for(picked()) ? "(set)" : "", s_note);
        break;
    case WAITKEY:
        snprintf(text, sizeof text, "Shortcuts  Press a key for %s  %s",
                 label(picked()), s_note);
        break;
    default:
        snprintf(text, sizeof text, "Learn  Save remote?  %s",
                 s_yes ? " No  [Yes]" : "[No]  Yes ");
        break;
    }
    osd_menu(text);
}

static void stop(const char *why)
{
    s_state = OFF;
    osd_menu_close();
    osd_message("%s", why);
}

void learn_start(void)
{
    s_state = KEYS;
    s_step  = 0;
    s_n     = 0;
    s_note[0] = 0;
    s_last  = time_us_64();
    draw();
}

// A remote key for act: refused if another action has it.
static bool assign(uint32_t code, uint act)
{
    for (uint i = 0; i < s_n; i++)
        if (s_code[i] == code) {
            if (s_act[i] == act) return true;
            snprintf(s_note, sizeof s_note, "(%08lX already %s)",
                     (unsigned long)code, label(s_act[i]));
            return false;
        }
    if (s_n == MAX_KEYS) {
        snprintf(s_note, sizeof s_note, "(no room for more keys)");
        return false;
    }
    s_code[s_n] = code;
    s_act[s_n++] = (uint8_t)act;
    snprintf(s_note, sizeof s_note, "(%08lX)", (unsigned long)code);
    return true;
}

void learn_code(uint32_t code)
{
    if (s_state != KEYS && s_state != WAITKEY) return;
    s_last = time_us_64();
    if (s_state == KEYS) {
        assign(code, s_step);
    } else {
        // One key per shortcut: a new one replaces it, unless another action
        // has it (then the old one stays).
        const uint act = picked();
        bool taken = false;
        for (uint i = 0; i < s_n; i++) taken |= s_code[i] == code && s_act[i] != act;
        if (!taken) forget(act);
        if (assign(code, act)) s_state = SHORTCUTS;
    }
    draw();
}

static void save(void)
{
    static char text[64 + MAX_KEYS * 40];
    int len = snprintf(text, sizeof text, "# rgb2dvi IR key map, learned on the device\n"
                                          "# code     repeat  action\n");
    for (uint i = 0; i < s_n; i++)
        len += snprintf(text + len, sizeof text - (uint)len, "%08lX   %c       %s\n",
                        (unsigned long)s_code[i], rep(s_act[i]), action(s_act[i]));
    const bool ok = store_put('I', "remote", text);
    remote_reload();
    stop(ok ? "Learn: remote saved" : "Learn: flash full, remote not changed");
}

void learn_poll(uint ev)
{
    if (s_state == OFF) return;
    const uint64_t now = time_us_64();
    if (!ev) {
        if (now - s_last >= IDLE_US) stop("Learn: timed out, remote not changed");
        return;
    }
    s_last = now;

    // Long press: back to the list while waiting for a key, cancel elsewhere.
    if (ev & EV_BACK) {
        if (s_state == WAITKEY) {
            s_state = SHORTCUTS;
            s_note[0] = 0;
            draw();
        } else {
            stop("Learn: cancelled, remote not changed");
        }
        return;
    }

    switch (s_state) {
    case KEYS:
        // UP: forget this action's keys and press them again.
        if (ev & EV_UP) {
            forget(s_step);
            snprintf(s_note, sizeof s_note, "(cleared)");
        }
        if ((ev & (EV_ENTER | EV_DOWN)) && keys_for(s_step)) {
            s_note[0] = 0;
            if (++s_step == NNAV) {
                s_state = SHORTCUTS;
                s_sel   = 0;
            }
        }
        break;
    case SHORTCUTS:
        if (ev & EV_UP)   { s_sel = (s_sel + NLIST - 1u) % NLIST; s_note[0] = 0; }
        if (ev & EV_DOWN) { s_sel = (s_sel + 1u) % NLIST;          s_note[0] = 0; }
        if (ev & EV_ENTER) {
            s_note[0] = 0;
            if (!s_sel) { s_state = CONFIRM; s_yes = false; }
            else        s_state = WAITKEY;
        }
        break;
    case CONFIRM:
        if (ev & (EV_UP | EV_DOWN)) s_yes = !s_yes;
        if (ev & EV_ENTER) {
            if (s_yes) { save(); return; }
            stop("Learn: remote not changed");
            return;
        }
        break;
    default:
        break;
    }
    draw();
}
