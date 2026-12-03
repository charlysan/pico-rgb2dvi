#ifndef RGB2DVI_MENU_H
#define RGB2DVI_MENU_H

#include "pico/types.h"

// One-line OSD menu. ev: EV_* bits from buttons and remote, every loop
// (also 0: that times it out).
void menu_poll(uint ev);

// Profile, fingerprint, frame rate and detection on the OSD (and console).
void cmd_info(int argc, char **argv);

// main.c: the report folder on the SD card.
void report(void);

#endif
