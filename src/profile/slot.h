#ifndef RGB2DVI_SLOT_H
#define RGB2DVI_SLOT_H

#include <stdbool.h>
#include "pico/types.h"
#include "profile.h"

// Settings slots of the active profile (records S "<profile>/<slot>", D the default).
uint slot_count(void);
const char *slot_name(uint i);          // NULL past the end
const char *slot_active(void);          // "" if none
const char *slot_default(void);         // NULL if none
bool slot_load(const char *name);
bool slot_save(const char *name);
bool slot_delete(const char *name);
bool slot_set_default(const char *name);    // NULL: none
void slot_step(int dir);

// For profile.c.
void slot_apply_default(profile_t *p);      // p's default slot into p, active; else none active
void slot_clear(void);
bool slot_rename(const char *from, const char *to);     // a profile's slots and default

void cmd_slot(int argc, char **argv);

#endif
