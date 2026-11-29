#if 0
#include "defs.h"	/*->playnote.h (u8)*/
#include "inst.h"	/*->playnote.h (SampleInfo)*/
#endif

typedef struct {
    u8 note;
    u8 ins;
    u8 vol;
    u8 cmd;
    u8 info;
} Note;

//#include "playnote.h_"

void playNoteSetMono(i15x m);
void playNoteSetMasterVol(i15x mv);
void playNoteSetGlobalVol(i15x gv);
void playNoteSetSample(SampleInfo *sip);
void playNoteInit(void);
void playNoteSetOutRate(i31x sampleRate);
void playNoteSetTempo(i15x n);
void playNoteSetSpeed(i15x n);
void playNoteSetNote(i15x ch, const Note *np);
void playNoteSetPatRepeat(i15x n);
void playNote(void);
