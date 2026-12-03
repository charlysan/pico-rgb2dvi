#ifndef RGB2DVI_CARD_H
#define RGB2DVI_CARD_H

#include <stdbool.h>

// rgb2dvi/profiles.ini and rgb2dvi/tables.ini on the SD card, copied into flash
// (records F, G; K their checksums) when they changed. The copy stays without the card.
bool card_load(bool boot);      // boot: before profile_boot(), quiet unless something changed
void card_clear(void);
void cmd_sd(int argc, char **argv);

#endif
