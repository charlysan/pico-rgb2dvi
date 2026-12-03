#include <string.h>
#include "pico/stdlib.h"
#include "sync.h"
#include "view.h"
#include "video.h"
#include "osd.h"
#include "profile.h"
#include "slot.h"
#include "detect.h"

// Same profile: apply it again as it is (live changes kept). Other: switch.
// No match: keep the active one.
static void lock(void)
{
    profile_t p;
    const fingerprint_t *f = sync_fingerprint();
    const bool a = profile_auto(), m = a && profile_match(f, &p);
    if (a && !m) profile_unknown_add(f);
    view_stop();
    const int e = m && strcmp(p.name, profile_active()->name) ? profile_activate(&p) : profile_reapply();
    profile_start();
    sleep_ms(100);              // the PLL settles after the reset
    view_measure_px();          // for the status line
    if (e) osd_message("TVP error %d", e);
    else   osd_message("%s%s", profile_active()->name, a && !m ? " (unknown source)" : "");
}

void detect_poll(void)
{
    switch (sync_poll()) {
    case SYNC_LOCKED:
        lock();
        break;
    case SYNC_LOST:
        view_stop();
        video_clear();
        osd_message("no signal");
        break;
    case SYNC_INPUT:
        view_stop();
        video_clear();
        profile_reapply();
        osd_message("Input %s, sync %s", tvp_input_name(sync_input()), sync_mode_name(sync_mode()));
        break;
    default:
        break;
    }
}
