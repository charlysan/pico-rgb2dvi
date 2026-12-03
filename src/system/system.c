#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "pico/multicore.h"
#include "hardware/clocks.h"
#include "hardware/watchdog.h"
#include "board.h"
#include "version.h"
#include "system.h"

void cycles_init(void)
{
    m33_hw->demcr |= M33_DEMCR_TRCENA_BITS;
    m33_hw->dwt_ctrl |= M33_DWT_CTRL_CYCCNTENA_BITS;
}

#define PAINT 0x5354434bu

extern uint32_t __scratch_y_end__[];         // core0's stack: the rest of scratch Y
static uint32_t *s_core1_lo;                 // core1's: the SDK's PICO_CORE1_STACK_SIZE
static void (*s_core1_entry)(void);

static void paint(uint32_t *lo, const uint32_t *hi)
{
    while (lo < hi) *lo++ = PAINT;
}

void sys_stack_init(void)
{
    uint32_t here;
    paint(__scratch_y_end__, &here - 32);
}

// On core1: its stack top is a little above `here`, so this bottom is never
// below the real one (scratch X's code sits under it).
static void core1_start(void)
{
    uint32_t here;
    s_core1_lo = &here - (PICO_CORE1_STACK_SIZE - 128u) / 4u;
    paint(s_core1_lo, &here - 32);
    s_core1_entry();
}

void sys_launch_core1(void (*entry)(void))
{
    s_core1_entry = entry;
    multicore_launch_core1(core1_start);
}

uint32_t sys_stack_free(uint core)
{
    const uint32_t *p = core ? s_core1_lo : __scratch_y_end__, *start = p;
    if (!p) return 0;
    while (*p == PAINT) p++;
    return (uint32_t)(p - start) * 4u;
}

static uint32_t s_loop_prev, s_loop_max;

void sys_loop_mark(void)
{
    const uint32_t now = time_us_32();
    if (s_loop_prev && now - s_loop_prev > s_loop_max) s_loop_max = now - s_loop_prev;
    s_loop_prev = now;
}

uint32_t sys_loop_max_us(void) { return s_loop_max; }
void sys_loop_reset(void)      { s_loop_max = 0; s_loop_prev = 0; }

// The pause lets the console line and an OSD message out before the chip goes.
void sys_reboot(void)
{
    printf("rebooting...\n");
    sleep_ms(50);
    watchdog_reboot(0, 0, 10);
    while (true) tight_loop_contents();
}

void sys_bootsel(void)
{
    printf("rebooting to BOOTSEL...\n");
    sleep_ms(50);
    reset_usb_boot(0, 0);
}

void cmd_version(int argc, char **argv)
{
    (void)argc; (void)argv;
    printf("rgb2dvi %s\n", RGB2DVI_VERSION);
}

void cmd_status(int argc, char **argv)
{
    (void)argc; (void)argv;
    const uint64_t s = time_us_64() / 1000000u;
    printf("  board   %s\n", BOARD_NAME);
    printf("  sysclk  %lu kHz\n", (unsigned long)(clock_get_hz(clk_sys) / 1000u));
    printf("  uptime  %lu:%02lu:%02lu\n", (unsigned long)(s / 3600u),
           (unsigned long)(s / 60u % 60u), (unsigned long)(s % 60u));
    printf("  stack   never used: core0 %lu B, core1 %lu B\n",
           (unsigned long)sys_stack_free(0), (unsigned long)sys_stack_free(1));
}

void cmd_reboot(int argc, char **argv)  { (void)argc; (void)argv; sys_reboot(); }
void cmd_bootsel(int argc, char **argv) { (void)argc; (void)argv; sys_bootsel(); }
