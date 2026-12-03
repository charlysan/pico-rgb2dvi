#include "pico/stdlib.h"
#include "hardware/vreg.h"
#include "hardware/clocks.h"
#include "console.h"
#include "video.h"
#include "osd.h"
#include "system.h"
#include "inputs.h"
#include "tvp7002.h"
#include "tvp_cmds.h"
#include "linecap.h"
#include "livecap.h"
#include "cap_cmds.h"
#include "live.h"
#include "bench.h"

int main(void)
{
    sys_stack_init();
    vreg_set_voltage(VIDEO_SYSCLK_KHZ > 256000 ? VREG_VOLTAGE_1_25 : VREG_VOLTAGE_1_20);
    sleep_ms(10);
    set_sys_clock_khz(VIDEO_SYSCLK_KHZ, true);

    video_init();
    video_test_bars();
    inputs_init();
    tvp_init();
    linecap_init();
    livecap_init();

    stdio_init_all();

    console_init();
    console_register("version",   cmd_version,   "firmware version");
    console_register("status",    cmd_status,    "board, sysclk, uptime");
    console_register("btn",       cmd_btn,       "buttons: btn [on|off] (print events), raw state");
    console_register("ir",        cmd_ir,        "IR: ir [on|off] (print codes), last code");
    console_register("osd",       cmd_osd,       "on-screen display: osd on|off|auto|hold|hide");
    console_register("osd_print", cmd_osd_print, "show text on screen: osd_print <text>");
    console_register("tvp",       cmd_tvp,       "TVP7002: reset|rev|status|pll|src|in|fmt|preset");
    console_register("i2c",       cmd_i2c,       "raw I2C: scan|rd|wr|speed");
    console_register("reg",       cmd_reg,       "TVP7002 register by name: get|set|dump");
    console_register("fld",       cmd_fld,       "TVP7002 field by name: get|set|list");
    console_register("cap",       cmd_cap,       "capture one line from the data bus: cap <line> [n]");
    console_register("live",      cmd_live,      "live capture in the background: live on|off|reset, counters");
    console_register("bench",     cmd_bench,     "TMDS encode cost per line, for each encoder");
    console_register("cap565",    cmd_cap565,    "path B experiment: PIO-packed RGB565 line vs path A");
    console_register("dump",      cmd_dump,      "binary frame capture: dump [x0 w y0 h] (tools/dump2png.py)");
    console_register("reboot",    cmd_reboot,    "reboot");
    console_register("bootsel",   cmd_bootsel,   "reboot into USB BOOTSEL");

    osd_message("rgb2dvi test");

    while (true) {
        sys_loop_mark();
        console_poll();
        inputs_poll();
    }
}
