// Internal compatibility-rule test, standalone C translation unit.
// gcc -std=gnu11 -O2 tests/asap_phase_guard_regression.c -lm -o /tmp/asap_guard
#include "../third_party/asap/asap.c"
#include <assert.h>
#include <stdio.h>
static void init(PokeyPair *p, int c, bool stereo) {
    PokeyPair_Initialize(p,false,stereo,176400);
    p->basePokey.channels[c].audc = p->extraPokey.channels[c].audc = 0xa8;
    p->mirrorPairs=32; p->mirrorAddr = 0xd200+2*c; p->mirrorCycle = 100; p->mirrorData = 42;
}
static int match(PokeyPair *p, int c, int data, int time) {
    return PokeyPair_MirroredToneCycle(p,&p->extraPokey,0xd210+2*c,data,time);
}
int main(void) {
    PokeyPair *p=calloc(1,sizeof(*p)), *q=calloc(1,sizeof(*q)); assert(p && q);
    for(int c=0;c<4;c++) {
        init(p,c,true); assert(match(p,c,42,104)==100);
        assert(match(p,c,42,113)==100);
        assert(match(p,c,43,104)==104); // different pitch
        assert(match(p,c,42,117)==117); // not adjacent
        assert(match(p,c,42,99)==99); // no negative interval
        p->basePokey.channels[(c+1)%4].audf=1;
        assert(match(p,c,42,104)==104); // independently programmed other voice
        init(p,c,true); p->extraPokey.channels[c].audc=0xc8;
        assert(match(p,c,42,104)==104); // polynomial
        init(p,c,true); p->basePokey.channels[c].audc=p->extraPokey.channels[c].audc=0xf8;
        assert(match(p,c,42,104)==104); // volume-only DAC
        init(p,c,true); p->basePokey.audctl=p->extraPokey.audctl=8;
        assert(match(p,c,42,104)==104); // linked/filter modes excluded
        init(p,c,true); p->extraPokey.skctl=0;
        assert(match(p,c,42,104)==104);
        init(p,c,true); assert(PokeyPair_MirroredToneCycle(p,&p->basePokey,0xd20e,1,102)==102);
        assert(match(p,c,42,104)==104); // IRQ use disables the rule
        init(p,c,false); assert(match(p,c,42,104)==104);
        init(p,c,true); p->mirrorAddr=-1; assert(match(p,c,42,104)==104); // frame reset
        init(p,c,true); init(q,c,true); q->mirrorData=43;
        assert(match(p,c,42,104)==100 && match(q,c,42,104)==104); // instance-local
        p->mirrorAddr=0xd210+2*c;
        assert(PokeyPair_MirroredToneCycle(p,&p->basePokey,0xd200+2*c,42,104)==100); // either order
        p->mirrorAddr=0xd200+2*c+1; p->mirrorData=0xa5; p->basePokey.channels[c].audc=0xa5;
        assert(PokeyPair_MirroredToneCycle(p,&p->extraPokey,0xd210+2*c+1,0xa5,104)==100);
    }
    PokeyPair_Initialize(p,false,true,176400);
    // 32 consecutive *complete* pairs qualify, an unmatched write disables permanently.
    for(int i=0;i<32;++i) {
        PokeyPair_Poke(p,0xd200,0,20*i+1);
        PokeyPair_Poke(p,0xd210,0,20*i+5);
        assert(p->mirrorPairs==(unsigned)(i+1) && p->mirrorSafe);
    }
    PokeyPair_Poke(p,0xd200,1,700);
    PokeyPair_Poke(p,0xd210,2,704);
    assert(!p->mirrorSafe);
    PokeyPair_Poke(p,0xd200,3,720);
    PokeyPair_Poke(p,0xd210,3,724);
    assert(!p->mirrorSafe);
    PokeyPair_Initialize(p,false,true,176400); assert(p->mirrorSafe && p->mirrorPairs==0 && p->mirrorAddr==-1);
    free(p);free(q);puts("4 channels: mirrored timing, independent stereo, noise/DAC, linked modes, IRQ, reset, mono and instance guards PASS");
}
