#ifndef RGB2DVI_LEARN_H
#define RGB2DVI_LEARN_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/types.h"

// Learning a remote, driven by the buttons: each navigation key, then the
// shortcuts (console commands), then the map is saved (store record I).
typedef struct { const char *label, *action; } learn_shortcut_t;
void learn_init(const learn_shortcut_t *shortcuts, uint n);
void learn_start(void);
bool learn_active(void);

// While active: every remote frame comes here instead of the key map, and
// the buttons' EV_* bits instead of the menu.
void learn_code(uint32_t code);
void learn_poll(uint ev);

#endif
