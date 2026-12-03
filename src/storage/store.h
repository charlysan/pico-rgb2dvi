#ifndef RGB2DVI_STORE_H
#define RGB2DVI_STORE_H

#include <stdbool.h>

// Named text records in flash, one per sector, by kind (a letter) and name.
#define STORE_NAME 40
#define STORE_TEXT 1024

const char *store_get(char kind, const char *name);     // NULL if none
bool store_put(char kind, const char *name, const char *text);
bool store_del(char kind, const char *name);

// Walks the records of one kind: *i starts at 0. NULL at the end.
const char *store_next(char kind, int *i, const char **name);

void cmd_store(int argc, char **argv);

#endif
