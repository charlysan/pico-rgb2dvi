#ifndef RGB2DVI_CAP_CMDS_H
#define RGB2DVI_CAP_CMDS_H

#include <stdint.h>

// Each app provides these: its background capture stops for `dump` and `cap`.
void capture_suspend(void);
void capture_resume(void);

// Counters of the background capture (livecap), core1 and the main loop.
// print: the lines after the app's own header line; us: time since reset.
void cap_stats_reset(void);
uint64_t cap_stats_us(void);
void cap_stats_print(void);

void cmd_cap(int argc, char **argv);
void cmd_dump(int argc, char **argv);

#endif
