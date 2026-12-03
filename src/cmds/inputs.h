#ifndef RGB2DVI_INPUTS_H
#define RGB2DVI_INPUTS_H

#include "pico/types.h"

void inputs_init(void);

// Buttons and IR, shown on the OSD and optionally printed.
void inputs_poll(void);

// The button combinations' countdowns and actions (inputs_poll calls it;
// an app with its own input loop calls it with buttons_poll()'s events).
void inputs_combos(uint ev);

// Called for each button event after its OSD message; an app defines it
// to give buttons a job (default: nothing).
void inputs_button(uint ev);

void cmd_btn(int argc, char **argv);
void cmd_ir(int argc, char **argv);

#endif
