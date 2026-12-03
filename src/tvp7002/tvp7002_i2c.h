#ifndef RGB2DVI_TVP7002_I2C_H
#define RGB2DVI_TVP7002_I2C_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/types.h"

#define TVP_I2C_ADDR  0x5C
#define TVP_I2C_BURST 128

typedef enum {
    TVP_OK          = 0,
    TVP_ERR_NACK    = -1,
    TVP_ERR_TIMEOUT = -2,
    TVP_ERR_RESET   = -3,   // RESETB low: the bus must stay idle
    TVP_ERR_ARG     = -4,
} tvp_err_t;

void tvp_i2c_init(uint khz);
uint tvp_i2c_khz(void);

// The subaddress auto-increments in a burst.
int tvp_i2c_read(uint8_t sub, uint8_t *buf, uint n);
int tvp_i2c_write(uint8_t sub, const uint8_t *buf, uint n);

// Any 7-bit address, for a bus scan.
int tvp_i2c_probe(uint8_t addr);

const char *tvp_err_str(int err);

#endif
