#ifndef NSP_DACIO_H
#define NSP_DACIO_H
#include "defs.h"
#include <stdint.h>
/* Tracker mixer emits 176.4-kHz stereo PCM; a FIR stage after this adapter
 * reduces it to 44.1 kHz for the Windows waveOut device. */
typedef int (*DacioWriteFn)(const unsigned char *data, unsigned length, void *user);
typedef int (*DacioCancelFn)(void *user);
// 4 real tracker channels before final stereo mixing: signed 16-bit,
// interleaved [CH1, CH2, CH3, CH4] for each 176.4-kHz mixer frame.
typedef void (*DacioChannelFn)(const int16_t *samples, unsigned frames, void *user);
void dacioSetChannelCallback(DacioChannelFn callback, void *user);
int dacioChannelCaptureEnabled(void);
void dacioChannelOut(const int16_t *samples, unsigned frames);
void dacioSetCallbacks(DacioWriteFn writer, void *writeUser,
                       DacioCancelFn cancel, void *cancelUser);
void dacioConf(void);
/* Select normalized float PCM on the byte callback for the next render. */
void dacioSetFloatOutput(int enabled);
/* Count mixer frames without PCM conversion / output for accurate duration. */
void dacioSetCountingOnly(int enabled);
uint64_t dacioFramesCounted(void);
void dacioFlush(void);
void dacioIncomingBuf(const i31 *bp);
void dacioIncomingBufLen(i15x len);
void dacioGlobalVol(i15x v);
void dacioOut(void);
int dacioStopped(void);
int dacioFailed(void);
#endif
