#include <stdio.h>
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
#include "profile.h"
#include "tables.h"
#include "detect.h"
#include "sync.h"
#include "slot.h"
#include "view.h"
#include "store.h"
#include "buttons.h"
#include "remote.h"
#include "learn.h"
#include "menu.h"
#include "shot.h"
#include "crt.h"
#include "card.h"
#include "report.h"

// ttl2dvi's remote (its ir.txt), with rgb2dvi's actions.
static const char remote_map[] =
    "F807FF00 r @prev\n"  "E619FF00 r @prev\n"
    "F609FF00 r @next\n"  "BF40FF00 r @next\n"
    "EA15FF00 - @enter\n"
    "B847FF00 - @back\n"  "E718FF00 - @back\n"
    "F30CFF00 - info\n";

static const learn_shortcut_t shortcuts[] = {
    { "Status", "info" }, { "Next slot", "slot next" }, { "Prev slot", "slot prev" },
    { "Auto on", "profile auto on" }, { "OSD hide", "osd hide" },
};

// data/profiles.ini, data/tables.ini (embedded by CMake).
extern const char data_profiles_ini[], data_tables_ini[];

// cap_cmds hooks: around `dump`, `cap`, flash writes and screenshots.
void capture_suspend(void) { view_stop(); }
void capture_resume(void)  { profile_start(); }

static bool shot(char *path, size_t size) { return shot_take(profile_active()->name, path, size); }

static void cmd_shot(int argc, char **argv)
{
    (void)argc; (void)argv;
    char path[64];
    if (!shot(path, sizeof path)) printf("screenshot failed (see the OSD)\n");
}

// What a report holds: these commands' output, then the raw frames and the phase sweep.
static const char *const report_cmds[] = {
    "version", "status", "info", "info capture", "profile", "profile list", "profile measure",
    "profile unknown", "slot", "input", "table", "crt", "capture", "sd", "tvp status", "reg dump",
};

void report(void)
{
    const profile_t *p = profile_active();
    const report_cfg_t c = {
        report_cmds, count_of(report_cmds),
        p->x0 > 16 ? p->x0 - 16 : 0, p->w + 32, p->y0 > 8 ? p->y0 - 8 : 0, VIDEO_ROWS + 16,
        4, profile_phase, profile_set_phase, 32,
    };
    char dir[64];
    report_write(p->name, &c, dir, sizeof dir);
}

static void cmd_report(int argc, char **argv) { (void)argc; (void)argv; report(); }

int main(void)
{
    sys_stack_init();
    vreg_set_voltage(VIDEO_SYSCLK_KHZ > 256000 ? VREG_VOLTAGE_1_25 : VREG_VOLTAGE_1_20);
    sleep_ms(10);
    set_sys_clock_khz(VIDEO_SYSCLK_KHZ, true);

    video_init();
    inputs_init();
    tvp_init();
    linecap_init();
    livecap_init();

    stdio_init_all();

    console_init();
    console_register("version",   cmd_version,   "firmware version");
    console_register("status",    cmd_status,    "board, sysclk, uptime, stacks");
    console_register("btn",       cmd_btn,       "buttons: btn [on|off] (print events), raw state");
    console_register("ir",        cmd_remote,    "IR remote: ir [on|off|map|default]");
    console_register("osd",       cmd_osd,       "on-screen display: osd on|off|auto|hold|hide");
    console_register("osd_print", cmd_osd_print, "show text on screen: osd_print <text>");
    console_register("tvp",       cmd_tvp,       "TVP7002: reset|rev|status|pll|src|in|fmt|preset");
    console_register("i2c",       cmd_i2c,       "raw I2C: scan|rd|wr|speed");
    console_register("reg",       cmd_reg,       "TVP7002 register by name: get|set|dump");
    console_register("fld",       cmd_fld,       "TVP7002 field by name: get|set|list");
    console_register("cap",       cmd_cap,       "capture one line from the data bus: cap <line> [n]");
    console_register("dump",      cmd_dump,      "binary frame capture: dump [x0 w y0 h] (tools/dump2png.py)");
    console_register("capture",   cmd_capture,   "background capture: capture [on|off|reset], counters");
    console_register("table",     cmd_table,     "quantization tables: table [r|g|b <64 digits> | trunc]");
    console_register("profile",   cmd_profile,   "source profiles: profile [list|<name>|auto|set|apply|save|...]");
    console_register("slot",      cmd_slot,      "settings slots of the active profile: slot [save|load|default|delete]");
    console_register("store",     cmd_store,     "records in flash: store [erase all]");
    console_register("input",     cmd_input,     "connector and sync: input [scart|idc|de15] [auto|hv|cs|sog]");
    console_register("info",      cmd_info,      "status on the OSD: info (source), info capture");
    console_register("crt",       cmd_crt,       "CRT filters: crt [scanlines off|25|50|75|100] [align top|bottom] [boost 0-3] [blend off|plain|dither]");
    console_register("shot",      cmd_shot,      "screenshot to the SD card: shots/<profile>_NNNN.bmp");
    console_register("report",    cmd_report,    "report to the SD card: rgb2dvi/reports/<profile>-NNN/");
    console_register("sd",        cmd_sd,        "profiles and tables from the SD card: sd [load|clear]");
    console_register("reboot",    cmd_reboot,    "reboot");
    console_register("bootsel",   cmd_bootsel,   "reboot into USB BOOTSEL");

    remote_init(remote_map);
    learn_init(shortcuts, count_of(shortcuts));
    sync_init();
    profile_init(data_profiles_ini);
    card_load(true);
    tables_init(data_tables_ini);
    crt_init();
    profile_boot();
    osd_message("rgb2dvi");

    while (true) {
        sys_loop_mark();
        console_poll();
        const uint btn = buttons_poll();
        inputs_combos(btn);
        if (btn & EV_SHOT) { char path[64]; shot(path, sizeof path); }
        const uint ev = (btn & EV_NAV) | remote_poll();
        if (learn_active()) learn_poll(ev);
        else                menu_poll(ev);
        detect_poll();
    }
}
