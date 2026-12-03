#include <stdio.h>
#include <string.h>
#include "ini.h"

static const char *next_line(const char *t) { t += strcspn(t, "\n"); return t + (*t == '\n'); }

bool ini_next(const char **pos, char *name, size_t nsize, const char **body)
{
    const char *t = *pos;
    while (*t) {
        const char *l = t + strspn(t, " \t");
        t = next_line(t);
        const size_t n = strcspn(l + 1, "]\n");
        if (*l != '[' || l[1 + n] != ']') continue;
        snprintf(name, nsize, "%.*s", (int)n, l + 1);
        *body = t;
        while (*t && t[strspn(t, " \t")] != '[') t = next_line(t);
        *pos = t;
        return true;
    }
    *pos = t;
    return false;
}
