#ifndef RGB2DVI_INI_H
#define RGB2DVI_INI_H

#include <stdbool.h>
#include <stddef.h>

// `[name]` sections of an INI text: the name and where its body starts (the
// body ends at the next `[` line). *pos starts at the text; false at the end.
bool ini_next(const char **pos, char *name, size_t nsize, const char **body);

#endif
