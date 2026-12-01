#ifndef UADE_VOICE_SCOPE_H
#define UADE_VOICE_SCOPE_H
#include <stdint.h>
#include "uadeipc.h"
#define UADE_SCOPE_MAX_FRAMES ((UADE_MAX_MESSAGE_SIZE - 8) / 4)
#ifdef __cplusplus
extern "C" {
#endif
/* Exactly the samples emitted by the Paula engine, separate from stereo PCM.
   Core/renderer communicate through the existing serialized UADE IPC calls. */
/* Same frame cursor and IPC synchronization as the voice scope block. */
extern float ue_float_audio_block[UADE_SCOPE_MAX_FRAMES * 2];
extern int16_t ue_voice_scope_block[UADE_SCOPE_MAX_FRAMES * 4];
#ifdef __cplusplus
}
#endif
#endif
