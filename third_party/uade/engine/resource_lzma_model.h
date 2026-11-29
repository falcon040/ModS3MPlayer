#pragma once
#include <stdint.h>
#include <stddef.h>
/* Probability model for fixed-property raw LZMA1. Indexing is independent
 * of the memory layout used by other LZMA implementations. */
typedef uint16_t UadeProb;
typedef struct {
    UadeProb choice[2], low[4][8], mid[4][8], high[256];
} UadeLenModel;
typedef struct {
    UadeProb match[12][4], rep[12], rep0[12], rep1[12], rep2[12];
    UadeProb rep0long[12][4], slot[4][64], special[10][32], align[16];
    UadeLenModel len, replen;
    UadeProb literal[8][768];
} UadeLzmaModel;
static inline void uade_probs_init(void *model, size_t bytes) {
    /* All members are uint16_t arrays; initialize by copying the native
       representation, avoiding pointer arithmetic across struct members. */
    unsigned char *p = (unsigned char *)model;
    UadeProb initial = 1024;
    size_t i;
    for (i = 0; i < bytes; i += sizeof initial) {
        const unsigned char *s = (const unsigned char *)&initial;
        size_t j;
        for (j = 0; j < sizeof initial; ++j) p[i+j] = s[j];
    }
}
static inline unsigned uade_lit_state(unsigned state) {
    return state < 4 ? 0 : state < 10 ? state - 3 : state - 6;
}
