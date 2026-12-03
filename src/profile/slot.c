#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "store.h"
#include "osd.h"
#include "slot.h"

static char s_slot[16];

static const char *rec(const char *profile, const char *slot)
{
    static char n[STORE_NAME];
    snprintf(n, sizeof n, "%s/%s", profile, slot);
    return n;
}

static const char *active_name(void) { return profile_active()->name; }

void slot_apply_default(profile_t *p)
{
    s_slot[0] = 0;
    const char *d = store_get('D', p->name);
    const char *t = d ? store_get('S', rec(p->name, d)) : NULL;
    if (t && profile_parse(p, t, PROFILE_SLOT_KEYS)) snprintf(s_slot, sizeof s_slot, "%s", d);
}

void slot_clear(void) { s_slot[0] = 0; }

static bool move(char kind, const char *from, const char *to)
{
    static char t[STORE_TEXT];
    const char *r = store_get(kind, from);
    if (!r) return false;
    snprintf(t, sizeof t, "%s", r);
    return store_put(kind, to, t) && store_del(kind, from);
}

bool slot_rename(const char *from, const char *to)
{
    const size_t n = strlen(from);
    for (bool found = true; found; ) {
        char a[STORE_NAME], b[STORE_NAME];
        const char *name;
        int k = 0;
        found = false;
        while (!found && store_next('S', &k, &name))
            if (!strncmp(name, from, n) && name[n] == '/') {
                snprintf(a, sizeof a, "%s", name);
                snprintf(b, sizeof b, "%s", rec(to, name + n + 1));
                found = true;
            }
        if (found && !move('S', a, b)) return false;
    }
    move('D', from, to);
    return true;
}

const char *slot_name(uint i)
{
    const char *p = active_name();
    const size_t n = strlen(p);
    const char *name;
    int k = 0;
    for (const char *r; (r = store_next('S', &k, &name)); )
        if (!strncmp(name, p, n) && name[n] == '/' && !i--) return name + n + 1;
    return NULL;
}

uint slot_count(void)
{
    uint i = 0;
    while (slot_name(i)) i++;
    return i;
}

const char *slot_active(void)  { return s_slot; }
const char *slot_default(void) { return store_get('D', active_name()); }

bool slot_load(const char *name)
{
    profile_t *cur = profile_active();
    const char *t = store_get('S', rec(cur->name, name));
    profile_t p = *cur;
    if (!t || !profile_parse(&p, t, PROFILE_SLOT_KEYS)) return false;
    *cur = p;
    snprintf(s_slot, sizeof s_slot, "%s", name);
    profile_use_active();
    return true;
}

bool slot_save(const char *name)
{
    static char t[STORE_TEXT];
    if (strlen(name) >= sizeof s_slot) return false;
    profile_snapshot();
    profile_text(profile_active(), t, sizeof t, PROFILE_SLOT_KEYS);
    if (!store_put('S', rec(active_name(), name), t)) return false;
    strcpy(s_slot, name);
    return true;
}

bool slot_delete(const char *name)
{
    const char *d = slot_default();
    const bool was_default = d && !strcmp(d, name);
    if (!store_del('S', rec(active_name(), name))) return false;
    if (was_default) store_del('D', active_name());
    if (!strcmp(s_slot, name)) s_slot[0] = 0;
    return true;
}

bool slot_set_default(const char *name)
{
    if (!name) { store_del('D', active_name()); return true; }
    return store_get('S', rec(active_name(), name)) && store_put('D', active_name(), name);
}

// The next or previous slot of the active profile, wrapping.
void slot_step(int dir)
{
    const uint n = slot_count();
    if (!n) { osd_message("No slots for %s", active_name()); return; }
    int at = -1;
    for (uint i = 0; i < n; i++) if (!strcmp(slot_name(i), s_slot)) at = (int)i;
    const uint next = at < 0 ? (dir > 0 ? 0u : n - 1u) : (uint)((at + dir + (int)n) % (int)n);
    slot_load(slot_name(next));
}

void cmd_slot(int argc, char **argv)
{
    const char *a = argc >= 2 ? argv[1] : "";
    const char *n = argc == 3 ? argv[2] : "";
    bool ok = true;
    if (!a[0]) {
        const char *d = slot_default();
        for (uint i = 0; i < slot_count(); i++) {
            const char *s = slot_name(i);
            printf("  %s%s%s\n", s, d && !strcmp(d, s) ? " (default)" : "", !strcmp(s_slot, s) ? " (active)" : "");
        }
    } else if (!strcmp(a, "save") && n[0]) {
        if ((ok = slot_save(n))) printf("saved %s / %s\n", active_name(), n);
    } else if (!strcmp(a, "load") && n[0]) {
        ok = slot_load(n);
    } else if (!strcmp(a, "default") && n[0]) {
        ok = slot_set_default(strcmp(n, "none") ? n : NULL);
    } else if (!strcmp(a, "delete") && n[0]) {
        ok = slot_delete(n);
    } else if (!strcmp(a, "next") || !strcmp(a, "prev")) {
        slot_step(a[0] == 'n' ? 1 : -1);
    } else {
        printf("  slot                       the active profile's slots\n"
               "  slot save <name>           the live settings as a slot (name up to 15)\n"
               "  slot load <name>           apply a slot\n"
               "  slot next|prev             the next or previous one (UP/DOWN, menu closed)\n"
               "  slot default <name>|none   applied whenever the profile becomes active\n"
               "  slot delete <name>\n");
    }
    if (!ok) printf("error: no slot '%s', or flash full\n", n);
}
