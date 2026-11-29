#include "resource_lzma.h"
#include "resource_lzma_model.h"
#include <stdlib.h>
#include <string.h>

typedef struct { const unsigned char *p, *end; uint32_t range, code; int bad; } Decoder;
static void normalize(Decoder *d) {
    if (d->range < (1u << 24)) {
        if (d->p == d->end) { d->bad = 1; return; }
        d->range <<= 8; d->code = (d->code << 8) | *d->p++;
    }
}
static unsigned bit(Decoder *d, UadeProb *p) {
    uint32_t bound = (d->range >> 11) * *p;
    unsigned b;
    if (d->code < bound) { d->range = bound; *p += (2048 - *p) >> 5; b = 0; }
    else { d->range -= bound; d->code -= bound; *p -= *p >> 5; b = 1; }
    normalize(d); return b;
}
static unsigned tree(Decoder *d, UadeProb *p, unsigned n) {
    unsigned v = 1, i;
    for (i = 0; i < n; ++i) v = (v << 1) | bit(d, p+v);
    return v - (1u << n);
}
static unsigned reverse_tree(Decoder *d, UadeProb *p, unsigned n) {
    unsigned v = 1, result = 0, i;
    for (i = 0; i < n; ++i) { unsigned b = bit(d, p+v); v = (v<<1)|b; result |= b<<i; }
    return result;
}
static uint32_t direct(Decoder *d, unsigned n) {
    uint32_t v=0;
    while (n--) { unsigned b; d->range >>= 1; b = d->code >= d->range;
        if (b) d->code -= d->range;
        v = (v<<1)|b; normalize(d); }
    return v;
}
static unsigned length(Decoder *d, UadeLenModel *m, unsigned ps) {
    if (!bit(d, &m->choice[0])) return 2+tree(d,m->low[ps],3);
    if (!bit(d, &m->choice[1])) return 10+tree(d,m->mid[ps],3);
    return 18+tree(d,m->high,8);
}
int uade_lzma_decode(const unsigned char *src, size_t src_size,
                     unsigned char *dst, size_t dst_size) {
    UadeLzmaModel *m; Decoder d; size_t pos=0; unsigned state=0, i;
    uint32_t reps[4]={0,0,0,0}; int ok=0;
    if (!src || !dst || src_size<5 || src[0]!=0) return 0;
    m=(UadeLzmaModel*)malloc(sizeof *m); if(!m) return 0;
    uade_probs_init(m,sizeof *m);
    d.p=src+1; d.end=src+src_size; d.range=UINT32_MAX; d.code=0; d.bad=0;
    for(i=0;i<4;i++) d.code=(d.code<<8)|*d.p++;
    while (!d.bad) {
        unsigned ps=(unsigned)pos&3, len;
        if (!bit(&d,&m->match[state][ps])) {
            unsigned v=1; UadeProb *p;
            if(pos==dst_size) break;
            p=m->literal[pos?dst[pos-1]>>5:0];
            if(state>=7) {
                unsigned match;
                if(reps[0]>=pos || reps[0]>=UADE_LZMA_DICT) break;
                match=dst[pos-1-reps[0]];
                do { unsigned mb=(match>>7)&1, b; match<<=1;
                    b=bit(&d,p+0x100+(mb<<8)+v); v=(v<<1)|b;
                    if(mb!=b) break;
                } while(v<256);
            }
            while(v<256) v=(v<<1)|bit(&d,p+v);
            if(d.bad) break;
            dst[pos++]=(unsigned char)v; state=uade_lit_state(state); continue;
        }
        if (bit(&d,&m->rep[state])) {
            if (!bit(&d,&m->rep0[state])) {
                if (!bit(&d,&m->rep0long[state][ps])) { len=1; state=state<7?9:11; }
                else { len=length(&d,&m->replen,ps); state=state<7?8:11; }
            } else {
                uint32_t dist;
                if(!bit(&d,&m->rep1[state])) dist=reps[1];
                else { if(!bit(&d,&m->rep2[state])) dist=reps[2];
                    else {dist=reps[3];reps[3]=reps[2];} reps[2]=reps[1]; }
                reps[1]=reps[0]; reps[0]=dist;
                len=length(&d,&m->replen,ps); state=state<7?8:11;
            }
        } else {
            unsigned slot, n; uint32_t dist;
            len=length(&d,&m->len,ps); slot=tree(&d,m->slot[len<6?len-2:3],6);
            if(slot<4) dist=slot;
            else {
                n=(slot>>1)-1; dist=(2u|(slot&1u))<<n;
                if(slot<14) dist+=reverse_tree(&d,m->special[slot-4],n);
                else dist+=(direct(&d,n-4)<<4)+reverse_tree(&d,m->align,4);
            }
            if(dist==UINT32_MAX) {ok=!d.bad && len==2 && pos==dst_size && d.p==d.end && d.code==0;break;}
            reps[3]=reps[2];reps[2]=reps[1];reps[1]=reps[0];reps[0]=dist;
            state=state<7?7:10;
        }
        if(d.bad || reps[0]>=pos || reps[0]>=UADE_LZMA_DICT || len>dst_size-pos) break;
        while(len--) {dst[pos]=dst[pos-1-reps[0]];pos++;}
    }
    free(m);return ok;
}
uint32_t uade_resource_crc32(const unsigned char *src, size_t size) {
    uint32_t crc=UINT32_MAX; size_t i; unsigned j;
    for(i=0;i<size;i++){crc^=src[i];for(j=0;j<8;j++)crc=(crc>>1)^((0u-(crc&1u))&UINT32_C(0xedb88320));}
    return ~crc;
}
