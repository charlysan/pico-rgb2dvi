#ifndef RGB2DVI_PROFILE_H
#define RGB2DVI_PROFILE_H

#include <stdbool.h>
#include <stddef.h>
#include "pico/types.h"
#include "tvp7002.h"
#include "video.h"
#include "sync.h"

// One source mode. As text (`profile`, stored records, tools/push.py) each
// field is a `key = value` line; see keys[] in profile.c. Slots hold the keys from pll on.
typedef struct {
    char        name[24];
    uint        lines, cpl, hsw, vsw;   // match: lines, clocks per line, sync widths; 0 = any
    uint        pll;                    // samples per line
    uint        phase[3];               // per sync source: HV, CS, SOG
    uint        coarse[3];              // coarse gain per channel: R, G, B (analog, 0.5 + 0.1 n)
    uint        fine[3];                // fine gain per channel (digital, 1 + n/256)
    int         offset[3];              // fine offset per channel, 10-bit units (16 per 6-bit code)
    uint        x0, y0, w;              // capture window: samples from HSOUT, lines from VSOUT
    video_fmt_t format;
    uint        pick;                   // rgb565-320: which sample of each pair
    uint        dbl;                    // double buffering where two fit
    char        t332[16], t565[16];     // table sets by name
} profile_t;

#define PROFILE_SLOT_KEYS 5

// The built-in profiles, an INI text ([name] sections), after the stored ones;
// "generic" (no match keys) is used at boot.
void profile_init(const char *text);

// The profile in use, with the live changes (`capture`, buttons, `table`).
profile_t *profile_active(void);

// Auto: the profile follows the source's fingerprint. Fingerprints no profile matched.
bool profile_auto(void);
void profile_set_auto(bool on);
void profile_unknown_add(const fingerprint_t *f);
const fingerprint_t *profile_unknown(uint i);   // NULL past the end

bool profile_find(const char *name, profile_t *out);
bool profile_match(const fingerprint_t *f, profile_t *out);

// Makes base active (plus its default slot and table sets) and sets the TVP
// up for it. The caller restarts capture. TVP_OK or a tvp_err_t.
int profile_activate(const profile_t *base);
int profile_reapply(void);              // the TVP again, after a sync change (tables kept)
void profile_boot(void);                // generic, capture on
bool profile_start(void);               // the active profile into the view (capture on)
void profile_use_active(void);          // tables, TVP and view from the active profile, OSD
void profile_reload(void);              // after the SD card changed the sources

// For the menu: the profiles (stored, then built-in).
uint profile_count(void);
bool profile_name(uint i, char *out, size_t size);
const char *profile_source(const char *name);   // "stored", "sd" or "" (built-in)
bool profile_use(const char *name);             // turns auto off
bool profile_save(void);                        // with the live TVP values
bool profile_fits_source(void);                 // or it has no fingerprint
bool profile_save_new(char *name, size_t size); // as userN, with the source's fingerprint

// For slot.c: `key = value` text from keys[from] on; the TVP's live values
// and the table sets into the active profile.
bool profile_parse(profile_t *p, const char *text, uint from);
void profile_text(const profile_t *p, char *buf, size_t size, uint from);
void profile_snapshot(void);
bool profile_check(const char *name, const char *body);    // an INI section's body (card.c)

// Sampling knobs, live: the TVP and the active profile.
uint profile_phase(void);
void profile_set_phase(uint v);
void profile_set_pll(uint v);
void profile_set_coarse(uint ch, uint v);      // ch: 0 R, 1 G, 2 B
void profile_set_fine(uint ch, uint v);         // ch: 0 R, 1 G, 2 B
void profile_set_offset(uint ch, int v);

void cmd_profile(int argc, char **argv);
void cmd_capture(int argc, char **argv);

#endif
