#include <string.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "board.h"
#include "tvp7002_i2c.h"

static uint s_khz;

void tvp_i2c_init(uint khz)
{
    s_khz = i2c_init(TVP_I2C, khz * 1000u) / 1000u;
    gpio_set_function(PIN_I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_I2C_SCL, GPIO_FUNC_I2C);
}

uint tvp_i2c_khz(void) { return s_khz; }

static uint timeout_us(uint bytes)
{
    return 1000u + bytes * 10u * 1000u / s_khz * 2u;
}

static int err(int r, int want)
{
    if (r == want)               return TVP_OK;
    if (r == PICO_ERROR_TIMEOUT) return TVP_ERR_TIMEOUT;
    return TVP_ERR_NACK;
}

static bool in_reset(void) { return !gpio_get(PIN_RESETB); }

// STOP between the subaddress and the read, not a repeated start: OSSC found
// repeated start unreliable with this chip at 400 kHz.
int tvp_i2c_read(uint8_t sub, uint8_t *buf, uint n)
{
    if (in_reset()) return TVP_ERR_RESET;
    if (!n || n > TVP_I2C_BURST) return TVP_ERR_ARG;
    int r = i2c_write_timeout_us(TVP_I2C, TVP_I2C_ADDR, &sub, 1, false, timeout_us(2));
    if (r != 1) return err(r, 1);
    r = i2c_read_timeout_us(TVP_I2C, TVP_I2C_ADDR, buf, n, false, timeout_us(n + 1));
    return err(r, (int)n);
}

int tvp_i2c_write(uint8_t sub, const uint8_t *buf, uint n)
{
    if (in_reset()) return TVP_ERR_RESET;
    if (!n || n > TVP_I2C_BURST) return TVP_ERR_ARG;
    uint8_t tx[TVP_I2C_BURST + 1];
    tx[0] = sub;
    memcpy(tx + 1, buf, n);
    const int r = i2c_write_timeout_us(TVP_I2C, TVP_I2C_ADDR, tx, n + 1, false, timeout_us(n + 2));
    return err(r, (int)n + 1);
}

int tvp_i2c_probe(uint8_t addr)
{
    if (in_reset()) return TVP_ERR_RESET;
    uint8_t b;
    return err(i2c_read_timeout_us(TVP_I2C, addr, &b, 1, false, timeout_us(2)), 1);
}

const char *tvp_err_str(int e)
{
    switch (e) {
    case TVP_OK:          return "ok";
    case TVP_ERR_NACK:    return "nack";
    case TVP_ERR_TIMEOUT: return "timeout";
    case TVP_ERR_RESET:   return "TVP in reset (tvp reset 1)";
    case TVP_ERR_ARG:     return "bad argument";
    default:              return "error";
    }
}
