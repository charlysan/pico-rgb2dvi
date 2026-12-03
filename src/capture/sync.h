#ifndef RGB2DVI_SYNC_H
#define RGB2DVI_SYNC_H

#include <stdbool.h>
#include "pico/types.h"
#include "tvp7002.h"

// Input, sync source and the source's fingerprint, from the TVP every 100 ms.
typedef struct { uint lines, cpl, hsw, vsw; } fingerprint_t;

typedef enum {
    SYNC_NONE,
    SYNC_LOCKED,        // a new steady fingerprint (sync_fingerprint())
    SYNC_LOST,          // no sync for a while after a lock
    SYNC_INPUT,         // sync_set_input(): the TVP needs setting up again
} sync_event_t;

void sync_init(void);                   // the stored input and sync (record C "input")
sync_event_t sync_poll(void);           // every loop
void sync_unlock(void);                 // the next steady reading gives SYNC_LOCKED again

// Sync mode: 0 auto (the input's HV, CS, SOG in turn while there is no
// signal), 1 HV, 2 CS, 3 SOG.
tvp_input_t sync_input(void);
tvp_sync_t sync_source(void);
uint sync_mode(void);
const char *sync_mode_name(uint m);
bool sync_mode_ok(tvp_input_t in, uint m);
bool sync_set_input(tvp_input_t in, uint mode);    // stored; false if the input has no such sync

uint32_t sync_line_hz(void);
const fingerprint_t *sync_fingerprint(void);       // the last steady one
const fingerprint_t *sync_reading(void);           // the latest
bool sync_same(const fingerprint_t *a, const fingerprint_t *b);

void cmd_input(int argc, char **argv);

#endif
