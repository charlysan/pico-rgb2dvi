#ifndef RGB2DVI_IR_H
#define RGB2DVI_IR_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/types.h"

// NEC frame, LSB first as sent: address (bits 0-15), command (16-23),
// inverse command (24-31).
#define IR_REPEAT 0xffffffffu

// After the overclock: the SM clock is derived from sysclk.
void ir_init(uint pin);

bool ir_get(uint32_t *code);
bool ir_valid(uint32_t code);

#endif
