#include <strings.h>
#include "tvp7002_regs.h"

#define REG(n, s, a, r) { #n, s, TVP_ACCESS_##a, r },
#define TVP_ACCESS_RO true
#define TVP_ACCESS_RW false
const tvp_reg_t tvp_regs[] = { TVP_REGS(REG) };
const uint tvp_nregs = sizeof tvp_regs / sizeof tvp_regs[0];

#define F1(n, s, m, l)                     [TVP_##n] = { #n, 1, { { s, m, l, 0 } } },
#define F2(n, s1, m1, l1, h1, s2, m2, l2, h2) [TVP_##n] = { #n, 2, { { s1, m1, l1, h1 }, { s2, m2, l2, h2 } } },
const tvp_field_info_t tvp_fields[TVP_NFIELDS] = { TVP_FIELDS(F1, F2) };

const tvp_reg_t *tvp_reg_find(const char *name)
{
    for (uint i = 0; i < tvp_nregs; i++)
        if (!strcasecmp(name, tvp_regs[i].name)) return &tvp_regs[i];
    return NULL;
}

const tvp_reg_t *tvp_reg_at(uint8_t sub)
{
    for (uint i = 0; i < tvp_nregs; i++)
        if (tvp_regs[i].sub == sub) return &tvp_regs[i];
    return NULL;
}

int tvp_field_find(const char *name)
{
    for (int i = 0; i < TVP_NFIELDS; i++)
        if (!strcasecmp(name, tvp_fields[i].name)) return i;
    return -1;
}

uint tvp_field_bits(tvp_field_t f)
{
    uint n = 0;
    for (uint i = 0; i < tvp_fields[f].nparts; i++)
        n += tvp_fields[f].part[i].msb - tvp_fields[f].part[i].lsb + 1u;
    return n;
}
