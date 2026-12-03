#ifndef RGB2DVI_BUTTONS_H
#define RGB2DVI_BUTTONS_H

#include <stdbool.h>
#include "pico/types.h"

#define EV_UP      (1u << 0)    // on press, repeating while held
#define EV_DOWN    (1u << 1)    // on press, repeating while held
#define EV_ENTER   (1u << 2)    // short press, on release
#define EV_BACK    (1u << 3)    // ENTER long press, once
#define EV_RESET   (1u << 4)    // ENTER + UP held 2 s
#define EV_BOOTSEL (1u << 5)    // ENTER + DOWN held 2 s
#define EV_SHOT    (1u << 6)    // UP + DOWN together
#define EV_NAV     (EV_UP | EV_DOWN | EV_ENTER | EV_BACK)

void buttons_init(void);

// Events since the last call.
uint buttons_poll(void);

// A combination being held, before it fires, and ms until it does.
#define BUTTONS_COMBO_RESET   1u
#define BUTTONS_COMBO_BOOTSEL 2u
#define BUTTONS_COMBO_SHOT    3u
uint buttons_combo(uint *left_ms);

// Raw pin levels, true = pressed.
void buttons_raw(bool *up, bool *down, bool *enter);

#endif
