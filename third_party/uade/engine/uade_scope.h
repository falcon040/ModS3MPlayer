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
extern int16_t ue_voice_scope_block[UADE_SCOPE_MAX_FRAMES * 4];
#ifdef __cplusplus
}
#endif
#endif
