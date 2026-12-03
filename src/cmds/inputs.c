#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "board.h"
#include "buttons.h"
#include "ir.h"
#include "osd.h"
#include "system.h"
#include "inputs.h"

static bool     s_btn_print, s_ir_print;
static uint32_t s_ir_last;
static uint     s_ir_repeats, s_ir_bad;

static const struct { uint ev; const char *name; } events[] = {
    { EV_UP, "UP" }, { EV_DOWN, "DOWN" }, { EV_ENTER, "ENTER" }, { EV_BACK, "BACK" },
};

void __weak inputs_button(uint ev) { (void)ev; }

void inputs_init(void)
{
    buttons_init();
    ir_init(PIN_IR);
}

// ENTER + UP / DOWN held: a countdown, then reset / BOOTSEL. (UP + DOWN,
// EV_SHOT, is the app's.)
void inputs_combos(uint ev)
{
    static uint shown;
    if (ev & EV_RESET)   { osd_override("Rebooting...");            sys_reboot(); }
    if (ev & EV_BOOTSEL) { osd_override("Rebooting to BOOTSEL..."); sys_bootsel(); }

    uint left_ms = 0;
    const uint c = buttons_combo(&left_ms);
    uint s = c ? (left_ms + 999u) / 1000u : 0u;
    if (c && !s) s = 1;
    if (s == shown) return;
    shown = s;
    if (!s) { osd_override_end(); return; }
    char text[48];
    snprintf(text, sizeof text, "%s in %u...  release to cancel",
             c == BUTTONS_COMBO_RESET ? "Reset" : c == BUTTONS_COMBO_BOOTSEL ? "BOOTSEL" : "Screenshot", s);
    osd_override(text);
}

static void show_ir(uint32_t c)
{
    const unsigned addr = c & 0xffffu, cmd = (c >> 16) & 0xffu;
    if (s_ir_repeats) osd_message("IR %04X %02X  repeat %u", addr, cmd, s_ir_repeats);
    else              osd_message("IR %04X %02X", addr, cmd);
}

void inputs_poll(void)
{
    const uint ev = buttons_poll();
    inputs_combos(ev);
    for (uint i = 0; i < count_of(events); i++) {
        if (!(ev & events[i].ev)) continue;
        osd_message("BUTTON %s", events[i].name);
        if (s_btn_print) printf("btn: %s\n", events[i].name);
        inputs_button(events[i].ev);
    }

    uint32_t c;
    while (ir_get(&c)) {
        if (!ir_valid(c)) {
            s_ir_bad++;
            osd_message("IR bad %08lX", (unsigned long)c);
            if (s_ir_print) printf("ir: bad %08lX\n", (unsigned long)c);
        } else if (c == IR_REPEAT) {
            if (!s_ir_last) continue;
            s_ir_repeats++;
            show_ir(s_ir_last);
            if (s_ir_print) printf("ir: repeat %08lX\n", (unsigned long)s_ir_last);
        } else {
            s_ir_last    = c;
            s_ir_repeats = 0;
            show_ir(c);
            if (s_ir_print)
                printf("ir: %08lX  addr %04lX cmd %02lX\n", (unsigned long)c,
                       (unsigned long)(c & 0xffffu), (unsigned long)((c >> 16) & 0xffu));
        }
    }
}

void cmd_btn(int argc, char **argv)
{
    if (argc >= 2) s_btn_print = !strcmp(argv[1], "on");
    bool up, dn, enter;
    buttons_raw(&up, &dn, &enter);
    printf("btn: print %s, pressed: up %d down %d enter %d\n",
           s_btn_print ? "on" : "off", up, dn, enter);
}

void cmd_ir(int argc, char **argv)
{
    if (argc >= 2) s_ir_print = !strcmp(argv[1], "on");
    printf("ir: print %s, pin %d, last %08lX, bad %u\n", s_ir_print ? "on" : "off",
           gpio_get(PIN_IR), (unsigned long)s_ir_last, s_ir_bad);
}
