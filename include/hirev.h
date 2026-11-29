#if 0
#include "defs.h"	/*->hirev.h (u8,u15x,...)*/
#endif

typedef struct {
    u32x w;	/* omega: 65536 = 2*pi */
    u32x wAcc;	/* w accumlator */
    const u8 *ptr;
    const u8 *end;
    const u8 *loopBeg;
    i15x xorMask;
    /*i15x vol;*/
    i15x volL;
    i15x volR;
    i15x fadeout;
    i15x lastL;
    i15x lastR;
} InstHirevInfo;

//#include "hirev.h_"
void instHirevSetChannelMap(const int *ordinals, unsigned physicalChannels);
void instHirevInit(void);
void instHirevSetFrameLen(i15x l);
void instHirevEraseBuf(void);
void instHirevFlushBuf(void);
void instHirevSetOutRate(u16x sampleRate);
void instHirevLoop(InstHirevInfo *ihip);
void instHirevCaptureBegin(i15x channel);
void instHirevCaptureEnd(i15x channel);
