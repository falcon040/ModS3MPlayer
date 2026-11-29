/* the hirev part of inst */

#include <stdio.h>	/*stderr*/
#include <string.h>	/*(memset)*/

#include "defs.h"	/*->hirev.h (u8,u15x,...)*/
#include "dacio.h"	/*(dacioXXX)*/
#include "hirev.h"
#include "voice_scope_mapping.h"	/*InstHirevInfo*/
#include "mem.h"	/*(memPerm)*/

#define MAX_FRAMELEN (MAX_OUTRATE * 60 / (MIN_TEMPO * 24))

static struct {
    i31 *p0;
    i31 *p;
    i15x len;
} buf;

// 4-channel visualization tap. The normal mixed buffer is unchanged.
// Each channel's contribution is the difference before/after instHirevLoop.
// No work is done in the duration-counting pass.
#define DISPLAY_CHANNELS 4
static i31 *beforeChannelMix;
static int16_t *channelFrame;
static i15x capturedChannel = -1;
static int capturedSlot = -1;
static int ordinalForChannel[32];
static unsigned mappedVoices = 4;

/* Ordinals are assigned in the player before playback, skip unused S3M slots. */
void instHirevSetChannelMap(const int *ordinals, unsigned physicalChannels)
{
    unsigned i;
    mappedVoices = 0;
    for (i = 0; i < 32; ++i) {
        ordinalForChannel[i] = ordinals && i < physicalChannels ? ordinals[i] :
            (i < 4 ? (int)i : -1);
        if (ordinalForChannel[i] >= 0 && (unsigned)(ordinalForChannel[i] + 1) > mappedVoices)
            mappedVoices = (unsigned)(ordinalForChannel[i] + 1);
    }
    if (mappedVoices == 0) mappedVoices = 1;
}


void
instHirevCaptureBegin(i15x channel)
{
    capturedChannel = -1;
    capturedSlot = -1;
    if (channel >= 0 && channel < 32 && ordinalForChannel[channel] >= 0 &&
        dacioChannelCaptureEnabled() && buf.len > 0 && beforeChannelMix) {
        int ordinal = ordinalForChannel[channel];
        capturedSlot = voice_scope_slot((unsigned)ordinal, mappedVoices);
        memcpy(beforeChannelMix, buf.p0, sizeof(i31) * 2 * buf.len);
        capturedChannel = channel;
    }
}

void
instHirevCaptureEnd(i15x channel)
{
    i15x i;
    if (channel != capturedChannel || capturedSlot < 0 || !channelFrame) return;
    for (i = 0; i < buf.len; ++i) {
        // A single tracker voice may be panned L/R; sum both contributions.
        // Keep it in signed 16-bit form for a compact visualization ring.
        int64_t sample = (int64_t)buf.p0[2 * i] - beforeChannelMix[2 * i]
                       + (int64_t)buf.p0[2 * i + 1] - beforeChannelMix[2 * i + 1];
        sample = sample * 2 + channelFrame[4 * i + capturedSlot];
        if (sample > 32767) sample = 32767;
        if (sample < -32768) sample = -32768;
        channelFrame[4 * i + capturedSlot] = (int16_t)sample;
    }
    capturedChannel = -1;
    capturedSlot = -1;
}

void
instHirevInit(void)
{
    buf.p0 = memPerm(MAX_FRAMELEN * 2 * sizeof(*buf.p0));
    beforeChannelMix = memPerm(MAX_FRAMELEN * 2 * sizeof(*beforeChannelMix));
    channelFrame = memPerm(MAX_FRAMELEN * DISPLAY_CHANNELS * sizeof(*channelFrame));
    /*dacioInit();*/
    /*dacioConf();*/
    dacioIncomingBuf(buf.p0);
}

void
instHirevSetFrameLen(i15x l)
{
    dacioIncomingBufLen(l);
    buf.len = l;
}

#if 0
void
instHirevRewindBuf(/*i15x pan*/)
{
    /*buf.p = buf.p0 + (pan > 0);*/
    buf.p = buf.p0;
}
#endif

void
instHirevEraseBuf(void)
{
    memset(buf.p0, 0, sizeof(i31) * buf.len * 2);
    if (dacioChannelCaptureEnabled())
        memset(channelFrame, 0, sizeof(int16_t) * DISPLAY_CHANNELS * buf.len);
}

void
instHirevFlushBuf(void)
{
    if (dacioChannelCaptureEnabled())
        dacioChannelOut(channelFrame, (unsigned)buf.len);
    dacioOut();
#if 0
    i31 *lp,*rp,*ep;

    lp = buf.l;
    rp = buf.r;
    ep = lp + buf.len;
    for (; lp < ep; lp++,rp++) {
	dacioOut(*lp/(64*4)+128, *rp/(64*4)+128);
    }
#endif
}

#if 0
void
instHirevSetGlobalVol(i15x gv)
{
}
#endif

static u16x outRate;

void
instHirevSetOutRate(u16x sampleRate)
{
    outRate = sampleRate;
}

static void
fadeout(InstHirevInfo *ihip)
{
    i15x lastL = ihip->lastL / 64;
    i15x lastR = ihip->lastR / 64;
    i15x f = ihip->fadeout;

    if (f > 63) f = 63;
    if (lastL || lastR) {
	i31 *bufp = buf.p;
	i15x n = (i15x)((buf.p0 + buf.len - bufp) / 2);
	if (n > f) n = f;
	for (; n > 0; n--,f--) {
	    *bufp++ += lastL * f;
	    *bufp++ += lastR * f;
	}
    }
    ihip->fadeout = f;
    if (!f) ihip->lastL = ihip->lastR = 0;
}

/* vol zero optimization: just calculates phase progress within this frame */
static void
vol0Opt(InstHirevInfo *ihip)
{
    if (ihip->lastL || ihip->lastR) {
	/* suddenly volume is turned to 0 -> click (chi_mai.s3m) */
	ihip->fadeout = 256;
	fadeout(ihip);
	ihip->fadeout = 0; /* don't note off (ambient_power.mod) */
    }
    ihip->wAcc = (u32x)(u16)ihip->wAcc + (u16)(ihip->w * buf.len);
    ihip->ptr += (ihip->w >> 16) * buf.len
	         + ((u16)ihip->w * buf.len >> 16)
	         + (ihip->wAcc >> 16);
    if (ihip->ptr >= ihip->end) {
	if (ihip->loopBeg) {
	    ihip->ptr = ihip->loopBeg +
		(ihip->ptr - ihip->end) % (ihip->end - ihip->loopBeg);
	} else {
	    ihip->ptr = NULL; /* note off */
	}
    }
    ihip->lastL = ihip->lastR = 0;
}

static InstHirevInfo ihi; /* cacheing */

static void
hirevLoop0(u32x n)
{
    i31 *bufp = buf.p;
    const u8 *ihiPtr = ihi.ptr;
    u32x ihiWAcc = ihi.wAcc;

    for (; n > 0; n--) {
	{
	    i15x d = (i7)*ihiPtr;
	    *bufp++ += d * ihi.volL;
	    *bufp++ += d * ihi.volR;
	}
	ihiWAcc = (u16)ihiWAcc + ihi.w; /*ihiWAcc & 0xffff + w*/
	ihiPtr += ihiWAcc >> 16;
    }
    buf.p = bufp;
    ihi.ptr = ihiPtr;
    ihi.wAcc = ihiWAcc;
}

static void
hirevLoop80(u32x n)
{
    i31 *bufp = buf.p;
    const u8 *ihiPtr = ihi.ptr;
    u32x ihiWAcc = ihi.wAcc;

    for (; n > 0; n--) {
	{
	    i15x d = (i7)(*ihiPtr ^ 0x80);
	    *bufp++ += d * ihi.volL;
	    *bufp++ += d * ihi.volR;
	}
	ihiWAcc = (u16)ihiWAcc + ihi.w; /*ihiWAcc & 0xffff + w*/
	ihiPtr += ihiWAcc >> 16;
    }
    buf.p = bufp;
    ihi.ptr = ihiPtr;
    ihi.wAcc = ihiWAcc;
}

#define hirevLoop(x) if (ihi.xorMask) hirevLoop80(x); else hirevLoop0(x)

#if 0
static void
fillLast(u32x n, i15x d)
{
    i31x lastL,lastR;

    lastL = ihi.lastL = d * ihi.volL;
    lastR = ihi.lastR = d * ihi.volR;
    if (!lastL && !lastR) {
	ihi.ptr = NULL; /* note off */
    } else {
	i31 *bufp = buf.p;
	for (; n > 0; n--) { /* fill with the last data */
	    *bufp++ += lastL;
	    *bufp++ += lastR;
	}
	ihi.fadeout = 256; /* fadeout next frame */
    }
}
#endif
    
void
instHirevLoop(InstHirevInfo *ihip)
{
    u32x restF;
    u32x restS;
    i15x lastD;

    if (ihip->ptr == NULL) return; /* note is off */
    buf.p = buf.p0;
    if (ihip->fadeout) {
	fadeout(ihip);
	if (!ihip->fadeout) ihip->ptr = NULL; /* note off */
	return;
    }
#if 1
    if (!ihip->volL && !ihip->volR) { vol0Opt(ihip); return; }
#endif
    ihi = *ihip; /* load to cache */
    restF = buf.len;
    do {
	i31x l8, l0;
	ihi.wAcc = (u16)ihi.wAcc;

	/* restS := ((end - ptr) << 16 + w-1 - wAcc) / w */
	/* Pointer differences are ptrdiff_t on x64; the mixer uses i31x. */
	/* Multiplication also avoids shifting a potentially negative difference. */
	l8 = (i31x)((ihi.end - ihi.ptr) * 256);
	if (!l8 && !ihi.wAcc) { /* happens only on empty samples */
	    ihip->fadeout = 256;
	    fadeout(ihip);
	    if (!ihip->fadeout) ihip->ptr = NULL; /* note off */
	    return;
	}
#if 1
	if (l8 <= 0) {
	    //fprintf(stderr, "bug: restF=%u\n",restF);
	    //fprintf(stderr, "end-ptr=%d w=%u\n",ihi.end-ihi.ptr,ihi.w);
	    //fprintf(stderr, "wAcc = %u\n",ihi.wAcc);
	    /*fprintf(stderr, "i = %d wAcc = %u\n",i, ihi.wAcc);*/
	    /*exit(1);*/
	}
#endif
        if (!ihi.w) { ihip->ptr = NULL; return; }
	l0 = ihi.w - 1 - ihi.wAcc;
	l8 += l0 >> 8;
	l0 &= 0xff;
	restS = ((l8 / ihi.w) << 8) + (((l8 % ihi.w) << 8) + l0) / ihi.w;

	if (restF < restS) { /* sample is longer than frame */
	    hirevLoop(restF);
	    lastD = (i7)(*(ihi.ptr - (ihi.wAcc >> 16)) ^ ihi.xorMask);
	    break;
	}
	/* restF >= restS */
	hirevLoop(restS);
	lastD = (i7)(*(ihi.ptr - (ihi.wAcc >> 16)) ^ ihi.xorMask);
#if 1
	if (ihi.ptr < ihi.end || ihi.end <= ihi.ptr - (ihi.wAcc >> 16)) {
	    //fprintf(stderr, "bug: restS = %u restF=%u end-ptr = %d, ptr=%u\n",
		//    restS, restF, ihi.end-ihi.ptr, (u32x)ihi.ptr);
	    //fprintf(stderr, "last ptr=%u\n",
		//    (u32x)(ihi.ptr - (ihi.wAcc >> 16)));
            ihip->ptr = NULL;
            return;
	}
#endif
	restF -= restS;
	if (ihi.loopBeg) {
	    ihi.ptr = ihi.loopBeg +
		(ihi.ptr - ihi.end) % (ihi.end - ihi.loopBeg);
	} else {
#if 1
	    ihi.lastL = lastD * ihi.volL;
	    ihi.lastR = lastD * ihi.volR;
	    ihi.fadeout = 256;
	    fadeout(&ihi);
	    if (!ihi.fadeout) ihi.ptr = NULL; /* note off */
	    goto RET;
#else
	    fillLast(restF, lastD);
#endif
	    break;
	}
    } while (restF);
    ihi.lastL = lastD * ihi.volL;
    ihi.lastR = lastD * ihi.volR;
 RET:
    *ihip = ihi; /* save cache */
}
