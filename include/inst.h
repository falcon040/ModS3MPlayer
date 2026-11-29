#if 0
#include "defs.h"	/*->inst.h (u8,u15x,...)*/
#endif

/* sample info */
typedef struct {
    const u8 *beg;
    const u8 *end;
    i15x xorMask;	/* 0x80 (sampleRate 0x8000?) */
    const u8 *loopBeg;
    i15x c4spd;
    i15x vol;
    i15x mag;	/* magnification */
} SampleInfo;

//#include "inst.h_"
void instOutRate(u16x sampleRate);
void instSelectCh(i15x ch);
void instClearPFW(void);
void instDoPerFrameWorks(i15x frame);
void instLoop(void);
void instInit(void);
void instNote(i15x n, i15x delay);
void instMono(i15x n);
void instVol(i15x v, i15x delay);
void instTuning(i15x c4spd);
void instSample(const SampleInfo *sip, i15x delay);
void instVolSlide(void);
void instSetVolSlideParams(i15x d, i15x mul, i15x div, i15x nthFrame, i15x fine);
void instSetVolSlideFast(i15x onOff);
void instPeriodSlideUp(void);
void instPeriodSlideDown(void);
void instSetPeriodSlideParams(i15x speed, i15x fine);
void instSetPeriodAmigaLimit(i15x onOff);
void instPortamento(void);
void instSetPortamentoTo(i15x to);
void instSetPortamentoSpeed(i15x speed);
void instSetPortamentoDefaultVol(void);
void instSetPortamentoGlissando(i15x onOff);
void instArpeggio(void);
void instSetArpeggioParams(i15x plus1, i15x plus2);
void instRetrig(void);
void instSetRetrigParam(i15x nthFrame);
void instSampleOffset(i31x offset);
void instVibrato(void);
void instSetVibratoParams(i15x d, i15x depth);
void instSetVibratoWave(i15x type, i15x noRetrig);
void instTremolo(void);
void instSetTremoloParams(i15x d, i15x depth);
void instSetTremoloWave(i15x type, i15x noRetrig);
void instNoteCut(i15x frame);
void instTremor(void);
void instSetTremorParams(i15x onTime, i15x offTime);
void instNoteOff(i15x delay);
i15x instIsNoteOff(void);
void instPanPosition(i15x pos);
void instEmptyCmd(void);
