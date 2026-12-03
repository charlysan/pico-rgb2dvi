#ifndef RGB2DVI_REMOTE_H
#define RGB2DVI_REMOTE_H

#include "pico/types.h"

// IR key map: the stored record I "remote", else default_map (`CODE r|- action`
// lines; actions @prev, @next, @enter, @back or a console command).
void remote_init(const char *default_map);
void remote_reload(void);

// Drains the decoder: mapped navigation as EV_* bits; commands run here.
uint remote_poll(void);

void cmd_remote(int argc, char **argv);

#endif
