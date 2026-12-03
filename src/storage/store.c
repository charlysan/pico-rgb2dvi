#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "store.h"
#include "cap_cmds.h"

#define MAGIC   0x52545352u            // "RSTR"
#define SECTORS 64u
#define BASE    (PICO_FLASH_SIZE_BYTES - SECTORS * FLASH_SECTOR_SIZE)

typedef struct {
    uint32_t magic;
    char     kind;
    char     name[STORE_NAME - 1];
    char     text[];
} rec_t;

static const rec_t *rec(uint i) { return (const rec_t *)(XIP_BASE + BASE + i * FLASH_SECTOR_SIZE); }

static int find(char kind, const char *name)
{
    for (uint i = 0; i < SECTORS; i++)
        if (rec(i)->magic == MAGIC && rec(i)->kind == kind && !strcmp(rec(i)->name, name)) return (int)i;
    return -1;
}

const char *store_get(char kind, const char *name)
{
    const int i = find(kind, name);
    return i < 0 ? NULL : rec((uint)i)->text;
}

const char *store_next(char kind, int *i, const char **name)
{
    for (; *i < (int)SECTORS; (*i)++) {
        const rec_t *r = rec((uint)*i);
        if (r->magic == MAGIC && r->kind == kind) {
            (*i)++;
            *name = r->name;
            return r->text;
        }
    }
    return NULL;
}

// core1 and its interrupt run from RAM (check_ram.sh), so the picture keeps
// going; capture stops for the erase (core0's interrupts are off).
static void write(uint i, const void *data, uint len)
{
    capture_suspend();
    const uint32_t ints = save_and_disable_interrupts();
    flash_range_erase(BASE + i * FLASH_SECTOR_SIZE, FLASH_SECTOR_SIZE);
    if (len) flash_range_program(BASE + i * FLASH_SECTOR_SIZE, data, len);
    restore_interrupts(ints);
    capture_resume();
}

bool store_put(char kind, const char *name, const char *text)
{
    static union {
        rec_t   r;
        uint8_t raw[(STORE_NAME + 4 + STORE_TEXT + FLASH_PAGE_SIZE - 1) / FLASH_PAGE_SIZE * FLASH_PAGE_SIZE];
    } u;
    const uint n = strlen(text) + 1;
    if (strlen(name) >= sizeof u.r.name || n > STORE_TEXT) return false;
    int i = find(kind, name);
    for (uint j = 0; i < 0 && j < SECTORS; j++)
        if (rec(j)->magic != MAGIC) i = (int)j;
    if (i < 0) return false;
    memset(u.raw, 0xff, sizeof u.raw);
    u.r.magic = MAGIC;
    u.r.kind  = kind;
    memset(u.r.name, 0, sizeof u.r.name);
    strcpy(u.r.name, name);
    memcpy(u.r.text, text, n);
    const uint len = (uint)(sizeof(rec_t) + n + FLASH_PAGE_SIZE - 1) / FLASH_PAGE_SIZE * FLASH_PAGE_SIZE;
    write((uint)i, u.raw, len);
    return !strcmp(rec((uint)i)->text, text);
}

bool store_del(char kind, const char *name)
{
    const int i = find(kind, name);
    if (i >= 0) write((uint)i, NULL, 0);
    return i >= 0;
}

void cmd_store(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1], "erase") && !strcmp(argv[2], "all")) {
        for (uint i = 0; i < SECTORS; i++)
            if (rec(i)->magic != 0xffffffffu) write(i, NULL, 0);
    } else if (argc != 1) {
        printf("  store             the records in flash\n"
               "  store erase all   delete every record\n");
        return;
    }
    uint used = 0;
    for (uint i = 0; i < SECTORS; i++)
        if (rec(i)->magic == MAGIC) {
            printf("  %c %s (%u bytes)\n", rec(i)->kind, rec(i)->name, (uint)strlen(rec(i)->text));
            used++;
        }
    printf("%u of %u records used\n", used, SECTORS);
}
