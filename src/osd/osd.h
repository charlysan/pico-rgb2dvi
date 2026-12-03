#ifndef RGB2DVI_OSD_H
#define RGB2DVI_OSD_H

#include "pico/types.h"

// printf-style text for 2 s, or for ms.
void osd_message(const char *fmt, ...);
void osd_message_ms(uint ms, const char *fmt, ...);

// A line that stays, refreshed by the caller; skipped while a message, the
// menu or an override is showing.
void osd_held(const char *text);

// The menu's line. While it is shown, other messages are dropped.
void osd_menu(const char *text);
void osd_menu_close(void);

// A line over everything, the menu included (button combination countdowns).
// Ending it puts the menu's line back if the menu is still open.
void osd_override(const char *text);
void osd_override_end(void);

void cmd_osd(int argc, char **argv);
void cmd_osd_print(int argc, char **argv);

#endif
