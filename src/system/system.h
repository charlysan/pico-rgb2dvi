#ifndef RGB2DVI_SYSTEM_H
#define RGB2DVI_SYSTEM_H

#include <stdint.h>
#include "hardware/structs/m33.h"

// Cortex-M33 cycle counter. Each core has its own: call cycles_init() on
// every core that reads it.
void cycles_init(void);
static inline uint32_t cycles_now(void) { return m33_hw->dwt_cyccnt; }

// Main loop timing: sys_loop_mark() once per pass; the longest gap since
// sys_loop_reset().
void sys_loop_mark(void);
uint32_t sys_loop_max_us(void);
void sys_loop_reset(void);

// Stack high-water marks. sys_stack_init() first thing in main(); core1 is
// started through sys_launch_core1(). Free = bytes never touched.
void sys_stack_init(void);
void sys_launch_core1(void (*entry)(void));
uint32_t sys_stack_free(uint core);

// Neither returns.
void sys_reboot(void);
void sys_bootsel(void);

void cmd_version(int argc, char **argv);
void cmd_status(int argc, char **argv);
void cmd_reboot(int argc, char **argv);
void cmd_bootsel(int argc, char **argv);

#endif
