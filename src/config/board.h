#ifndef RGB2DVI_BOARD_H
#define RGB2DVI_BOARD_H

#include "common_dvi_pin_configs.h"

#define PIN_DATA_BASE 0     // B9:4 GP0-5, G9:4 GP6-11, R9:4 GP12-17
#define PIN_HSOUT     18
#define PIN_VSOUT     19
#define PIN_DATACLK   20
#define PIN_RESETB    21

#define PIN_BTN_UP    22
#define PIN_BTN_DOWN  23
#define PIN_BTN_ENTER 24
#define PIN_IR        25

#define TVP_I2C       i2c1
#define PIN_I2C_SDA   26
#define PIN_I2C_SCL   27

// Waveshare's microSD slot, SPI1 in SPI mode (D1, D2 pulled up, unused).
#define PIN_SD_SCK    30
#define PIN_SD_MOSI   31
#define PIN_SD_MISO   40
#define PIN_SD_D1     41
#define PIN_SD_D2     42
#define PIN_SD_CS     43

#if defined(RGB2DVI_BOARD_pizero)
    #define BOARD_NAME     "waveshare_rp2350_pizero"
    #define DVI_SERIAL_CFG waveshare_rp2350_zero
    #define DVI_GPIO_BASE  16
#else
    #error "No board profile selected (RGB2DVI_BOARD_<name>, see cmake/boards.cmake)"
#endif

#endif
