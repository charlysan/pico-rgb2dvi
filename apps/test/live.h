#ifndef RGB2DVI_TEST_LIVE_H
#define RGB2DVI_TEST_LIVE_H

void cmd_live(int argc, char **argv);
void live_off(void);   // also gives pio0 back to linecap after b565

#endif
