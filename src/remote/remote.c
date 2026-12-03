#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "console.h"
#include "ir.h"
#include "buttons.h"
#include "store.h"
#include "learn.h"
#include "remote.h"

#define MAP_MAX  32
#define HOLD_US  200000     // repeats come every ~108 ms while held
#define DELAY_US 400000     // held this long before repeats act, as the buttons

static const char *default_map = "";

typedef struct {
    uint32_t code;
    bool     rep;
    uint     ev;            // an EV_*, or 0 for a command
    char     cmd[40];
} irkey_t;

static irkey_t s_map[MAP_MAX];
static uint    s_nmap, s_bad;
static bool    s_stored, s_sniff;
static uint32_t s_held;
static const irkey_t *s_key;
static uint64_t s_held_us, s_press_us;

static const struct { const char *name; uint ev; } nav[] = {
    { "@prev", EV_UP }, { "@next", EV_DOWN }, { "@enter", EV_ENTER }, { "@back", EV_BACK },
};

// "CODE  r|-  action"
static bool parse(const char *line, irkey_t *k)
{
    char rep, act[sizeof k->cmd];
    unsigned long code;
    if (sscanf(line, "%8lx %c %39[^\n]", &code, &rep, act) != 3 || (rep != 'r' && rep != '-')) return false;
    for (char *e = act + strlen(act); e > act && (e[-1] == ' ' || e[-1] == '\r'); ) *--e = 0;
    k->code = (uint32_t)code;
    k->rep  = rep == 'r';
    k->ev   = 0;
    snprintf(k->cmd, sizeof k->cmd, "%s", act);
    if (act[0] == '@') {
        for (uint i = 0; i < count_of(nav); i++)
            if (!strcmp(act, nav[i].name)) k->ev = nav[i].ev;
        if (!k->ev) return false;
    }
    return true;
}

void remote_reload(void)
{
    const char *t = store_get('I', "remote");
    s_stored = t != NULL;
    if (!t) t = default_map;
    s_nmap = s_bad = 0;
    s_key = NULL;
    while (*t) {
        char line[96];
        const size_t n = strcspn(t, "\n");
        snprintf(line, sizeof line, "%.*s", (int)n, t);
        t += n + (t[n] == '\n');
        const char *q = line + strspn(line, " \t");
        if (!*q || *q == '#') continue;
        if (s_nmap < MAP_MAX && parse(q, &s_map[s_nmap])) s_nmap++;
        else s_bad++;
    }
}

void remote_init(const char *map) { default_map = map; remote_reload(); }

static const irkey_t *find(uint32_t code)
{
    for (uint i = 0; i < s_nmap; i++)
        if (s_map[i].code == code) return &s_map[i];
    return NULL;
}

static uint act(const irkey_t *k)
{
    if (k->ev) return k->ev;
    console_exec(k->cmd);
    return 0;
}

uint remote_poll(void)
{
    const uint64_t now = time_us_64();
    uint32_t c;

    // Released: nothing for HOLD_US. Frames waiting in the FIFO mean still
    // held, however slow the main loop was.
    if (!ir_get(&c)) {
        if (now - s_held_us >= HOLD_US) {
            s_held = 0;
            s_key  = NULL;
        }
        return 0;
    }

    uint ev = 0;
    do {
        if (!ir_valid(c)) {
            if (s_sniff) printf("ir: bad %08lX\n", (unsigned long)c);
            continue;
        }
        // A repeat carries no code: the key is still held. So is the same code
        // again before the hold times out (some remotes resend the frame).
        if (c == IR_REPEAT || c == s_held) {
            if (!s_held) continue;
            s_held_us = now;
            if (s_key && s_key->rep && now - s_press_us >= DELAY_US) ev |= act(s_key);
            continue;
        }
        const bool learning = learn_active();
        s_held     = c;
        s_key      = learning ? NULL : find(c);
        s_held_us  = now;
        s_press_us = now;
        if (s_sniff)
            printf("ir: %08lX  addr %04lX cmd %02lX%s%s\n", (unsigned long)c,
                   (unsigned long)(c & 0xffffu), (unsigned long)((c >> 16) & 0xffu),
                   s_key ? "  -> " : "", s_key ? s_key->cmd : "");
        if (learning) learn_code(c);
        else if (s_key) ev |= act(s_key);
    } while (ir_get(&c));
    return ev;
}

void cmd_remote(int argc, char **argv)
{
    const char *a = argc >= 2 ? argv[1] : "";
    if (!strcmp(a, "map")) {
        printf("ir map (%s): %u key%s", s_stored ? "stored" : "built-in", s_nmap, s_nmap == 1 ? "" : "s");
        if (s_bad) printf(", %u line%s ignored", s_bad, s_bad == 1 ? "" : "s");
        printf("\n");
        for (uint i = 0; i < s_nmap; i++)
            printf("  %08lX  %c  %s\n", (unsigned long)s_map[i].code, s_map[i].rep ? 'r' : '-', s_map[i].cmd);
        return;
    }
    if (!strcmp(a, "default")) {
        store_del('I', "remote");
        remote_reload();
    } else if (!strcmp(a, "on") || !strcmp(a, "off")) {
        s_sniff = a[1] == 'n';
    } else if (a[0]) {
        printf("  ir               the state\n"
               "  ir on|off        print every received code\n"
               "  ir map           the key map\n"
               "  ir default       drop the stored map (learned in the menu), use the built-in\n");
        return;
    }
    printf("ir: print codes %s, map %s (%u keys)\n", s_sniff ? "on" : "off", s_stored ? "stored" : "built-in", s_nmap);
}
