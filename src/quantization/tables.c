#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "video.h"
#include "lut.h"
#include "store.h"
#include "ini.h"
#include "tables.h"

enum { K332 = LUT_332, K565 = LUT_565, NKIND = LUT_NKIND };
static uint8_t tab[NKIND][3][64];     // the live tables, per kind

#define SETS 16
static struct { char name[16]; uint8_t kind; uint8_t tab[3][64]; } s_set[SETS];
static uint s_nsets, s_cur[NKIND], s_ek;        // s_ek: the kind `table` edits
static const char *const kind_name[NKIND] = { "rgb332", "rgb565" };

static void apply(uint k) { lut_set_tables(k, (const uint8_t (*)[64])tab[k]); }

static uint set_find(uint k, const char *name)
{
    uint i = 0;
    while (i < s_nsets && (s_set[i].kind != k || strcmp(s_set[i].name, name))) i++;
    return i;
}

static void set_store(uint k, const char *name)
{
    const uint i = set_find(k, name);
    if (i == SETS) {
        printf("error: %u sets at most\n", SETS);
        return;
    }
    if (i == s_nsets) s_nsets++;
    snprintf(s_set[i].name, sizeof s_set[i].name, "%s", name);
    s_set[i].kind = (uint8_t)k;
    memcpy(s_set[i].tab, tab[k], sizeof tab[k]);
    s_cur[k] = i;
}

static void set_load(uint i)
{
    const uint k = s_set[i].kind;
    memcpy(tab[k], s_set[i].tab, sizeof tab[k]);
    apply(k);
    s_cur[k] = i;
}

static void trunc_tab(uint k)
{
    for (uint c = 0; c < 3; c++)
        for (uint v = 0; v < 64; v++)
            tab[k][c][v] = (uint8_t)(k == K332 ? (c < 2 ? v >> 3 : v >> 4) : (c == 1 ? v : v >> 1));
    apply(k);
}

static int hexdigit(char ch)
{
    return ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10
         : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1;
}

// One channel's table: 64 entries of 1 (RGB332) or 2 (RGB565) hex digits.
static bool parse(uint k, uint c, const char *s)
{
    const uint d = k == K332 ? 1u : 2u;
    uint8_t t[64];
    if (strlen(s) != 64u * d) return false;
    for (uint v = 0; v < 64; v++) {
        int x = 0;
        for (uint j = 0; j < d; j++) {
            const int h = hexdigit(s[v * d + j]);
            if (h < 0) return false;
            x = x * 16 + h;
        }
        if (x > lut_out_max[k][c]) return false;
        t[v] = (uint8_t)x;
    }
    memcpy(tab[k][c], t, sizeof t);
    return true;
}

// "r = <digits>" lines into tab[k]; false if any channel is missing or bad.
static bool text_load(uint k, const char *t)
{
    uint got = 0;
    while (*t) {
        char line[160];
        const size_t n = strcspn(t, "\n");
        snprintf(line, sizeof line, "%.*s", (int)n, t);
        t += n + (t[n] == '\n');
        if (line[0] == '[') break;                // the next INI section
        const char *c = strchr("rgb", line[0]);
        if (line[0] && c && line[1] == ' ' && line[2] == '=' && line[3] == ' ' && parse(k, (uint)(c - "rgb"), line + 4))
            got |= 1u << (c - "rgb");
    }
    apply(k);
    return got == 7u;
}

static void text_make(uint k, char *buf, size_t size)
{
    size_t n = 0;
    for (uint c = 0; c < 3; c++) {
        n += (size_t)snprintf(buf + n, size - n, "%c = ", "rgb"[c]);
        for (uint v = 0; v < 64 && n < size; v++) n += (size_t)snprintf(buf + n, size - n, k == K332 ? "%X" : "%02X", tab[k][c][v]);
        n += (size_t)snprintf(buf + n, size - n, "\n");
    }
}

// "<set>.rgb332|rgb565" and its `r|g|b = <digits>` lines.
static bool add(const char *full, const char *text)
{
    char n[sizeof s_set[0].name];
    const char *dot = strrchr(full, '.');
    if (!dot || (size_t)(dot - full) >= sizeof n) return false;
    uint k = 0;
    while (k < NKIND && strcmp(dot + 1, kind_name[k])) k++;
    if (k == NKIND) return false;
    snprintf(n, sizeof n, "%.*s", (int)(dot - full), full);
    if (!text_load(k, text)) return false;
    set_store(k, n);
    return true;
}

static const char *s_text;

// Later ones replace earlier ones of the same name: built-in, SD card (G), stored (T).
void tables_init(const char *text)
{
    s_text = text;
    s_nsets = 0;
    for (uint k = 0; k < NKIND; k++) {
        trunc_tab(k);
        set_store(k, "truncation");
    }
    char name[STORE_NAME];
    const char *body;
    for (const char *pos = text; ini_next(&pos, name, sizeof name, &body); )
        if (!add(name, body)) printf("error: table set [%s] skipped\n", name);
    const char *t, *rec;
    for (const char *k = "GT"; *k; k++)
        for (int i = 0; (t = store_next(*k, &i, &rec)); ) add(rec, t);
}

void tables_reload(void) { tables_init(s_text); }

void tables_select(const char *t332, const char *t565)
{
    for (uint k = 0; k < NKIND; k++) {
        uint i = set_find(k, k == K332 ? t332 : t565);
        if (i >= s_nsets) i = set_find(k, "truncation");
        set_load(i);
    }
}

const char *tables_current(uint kind) { return kind < NKIND && s_nsets ? s_set[s_cur[kind]].name : ""; }

static const char *nth_set(uint i, uint *at)
{
    const uint k = lut_kind(video_format());
    for (uint j = 0; j < s_nsets; j++)
        if (s_set[j].kind == k && !i--) { if (at) *at = j; return s_set[j].name; }
    return NULL;
}

uint tables_count(void)
{
    uint i = 0;
    while (nth_set(i, NULL)) i++;
    return i;
}

const char *tables_name(uint i) { return nth_set(i, NULL); }

void tables_load(uint i)
{
    uint at;
    if (nth_set(i, &at)) set_load(at);
}

const char *tables_active(void) { return tables_current(lut_kind(video_format())); }

static void table_print(uint k)
{
    printf("sets (%s):", kind_name[k]);
    for (uint i = 0; i < s_nsets; i++)
        if (s_set[i].kind == k) printf(" %s%s", s_set[i].name, i == s_cur[k] ? "*" : "");
    printf("\n");
    for (uint c = 0; c < 3; c++) {
        printf("table %c ", "rgb"[c]);
        for (uint v = 0; v < 64; v++) printf(k == K332 ? "%X" : "%02X", tab[k][c][v]);
        printf("\n");
    }
}

// Works on the tables of the current format's kind.
void cmd_table(int argc, char **argv)
{
    const char *ch = argc >= 2 ? strchr("rgb", argv[1][0]) : NULL;
    if (!(argc == 3 && (!strcmp(argv[1], "store") || (ch && !argv[1][1])))) s_ek = lut_kind(video_format());
    const uint k = s_ek;
    if (argc == 2 && !strcmp(argv[1], "trunc")) {
        trunc_tab(k);
    } else if (argc == 3 && !strcmp(argv[1], "store")) {
        char n[STORE_NAME];
        static char t[STORE_TEXT];
        if (strlen(argv[2]) >= sizeof s_set[0].name) { printf("error: name too long\n"); return; }
        set_store(k, argv[2]);
        snprintf(n, sizeof n, "%s.%s", argv[2], kind_name[k]);
        text_make(k, t, sizeof t);
        if (!store_put('T', n, t)) printf("error: flash full or write failed\n");
    } else if (argc == 3 && !strcmp(argv[1], "delete")) {
        char n[STORE_NAME];
        snprintf(n, sizeof n, "%s.%s", argv[2], kind_name[k]);
        if (!store_del('T', n)) printf("error: no stored set '%s' (built-in sets stay until reboot)\n", argv[2]);
    } else if (argc == 3 && !strcmp(argv[1], "load")) {
        const uint i = set_find(k, argv[2]);
        if (i >= s_nsets) { printf("error: no set '%s'\n", argv[2]); return; }
        set_load(i);
    } else if (argc == 3 && ch && !argv[1][1]) {
        const uint c = (uint)(ch - "rgb");
        s_ek = strlen(argv[2]) == 64u ? K332 : K565;
        if (!parse(s_ek, c, argv[2])) {
            printf("error: 64 entries of 1 hex digit (rgb332: R, G 0-7, B 0-3) or 2 (rgb565: R, B 0-1F, G 0-3F)\n");
            return;
        }
        apply(s_ek);
    } else if (argc != 1) {
        printf("  table                     the current format's tables, as `table` lines\n"
               "  table r|g|b <digits>      64 entries, sample 0-63 to output step: one hex digit\n"
               "                            each for rgb332 (R, G 0-7, B 0-3), two for rgb565\n"
               "                            (R, B 0-1F, G 0-3F); the length picks the kind\n"
               "  table trunc               back to truncation (the top bits)\n"
               "  table load <name>         a named set (DOWN steps through them)\n"
               "  table store <name>        the tables as a named set, saved in flash\n"
               "  table delete <name>       a saved set\n"
               "  tools/levels.py builds them from dumps.\n");
        return;
    }
    table_print(s_ek);
}
