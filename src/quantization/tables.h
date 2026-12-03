#ifndef RGB2DVI_TABLES_H
#define RGB2DVI_TABLES_H

#include <stdbool.h>
#include "pico/types.h"

// Named table sets per kind (LUT_332, LUT_565): truncation, the built-in ones (an
// INI text, [set.rgb332|rgb565] sections of `r|g|b = <digits>` lines), stored `T` records.
void tables_init(const char *text);
void tables_reload(void);       // after the SD card's sets changed
void tables_select(const char *t332, const char *t565);    // truncation where a name is missing
const char *tables_current(uint kind);

// The sets of the framebuffer format's kind (menu), by index.
uint tables_count(void);
const char *tables_name(uint i);
void tables_load(uint i);
const char *tables_active(void);

void cmd_table(int argc, char **argv);

#endif
