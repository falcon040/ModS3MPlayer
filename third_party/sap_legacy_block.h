#pragma once
#include <stddef.h>
#include <stdint.h>

/* A historical SAP type B driver found in Jade and Mental Age has an
   inclusive end address two bytes beyond the actual final block. Recognize
   the exact shared driver payload, not a file name. Do not relax bounds
   checks for unrelated or more severely truncated modules. The missing
   bytes are treated as zero-initialized RAM, not read from the input. */
static inline int SapLegacyFinalBlock(const uint8_t* data, size_t available,
    unsigned start, unsigned end, unsigned init, unsigned player, int type)
{
    if (type != 'B' || start != 0x04f3 || end != 0x0db4 ||
        init != 0x04f3 || player != 0x0503 || available != 2240)
        return 0;
    uint64_t hash = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < available; ++i)
        hash = (hash ^ data[i]) * UINT64_C(1099511628211);
    return hash == UINT64_C(0x6c7f675f893141fe);
}
