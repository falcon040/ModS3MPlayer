#pragma once
// Minimal private OpenMPT decoder interface. Selected tracker formats (including AMF, DSM, FAR, GDM, IMF, STX, ULT, UMX, MED, OKT).
// No public libopenmpt API, stream callbacks or plugin host.
// Describe callback kinds: 0 title, 1 full format name, 2 instrument/sample name, 3 short type.
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct OpenMPTLiteModule;
OpenMPTLiteModule *OpenMPTLiteCreateMOD(const void *data, size_t size, uint32_t mixerRate);
OpenMPTLiteModule *OpenMPTLiteCreateS3M(const void *data, size_t size, uint32_t mixerRate);
OpenMPTLiteModule *OpenMPTLiteCreateXM(const void *data, size_t size, uint32_t mixerRate);
OpenMPTLiteModule *OpenMPTLiteCreateTracker(const void *data, size_t size, uint32_t mixerRate);
OpenMPTLiteModule *OpenMPTLiteCreateExtended(const void *data, size_t size, uint32_t mixerRate);
unsigned OpenMPTLiteChannels(const OpenMPTLiteModule *module);
int OpenMPTLiteHasOPL(const OpenMPTLiteModule *module);
void OpenMPTLiteDescribe(const OpenMPTLiteModule *module, void *context, void (*emit)(void*,unsigned,const wchar_t*));
size_t OpenMPTLiteRender(OpenMPTLiteModule *module, int16_t *outInterleavedStereo, size_t frames);
// PCM audio stays stereo. Optional fourVoices gets 4 interleaved, unprocessed
// tracker-channel waveforms for the existing oscilloscope (frames * 4 samples).
size_t OpenMPTLiteRenderWithScopes(OpenMPTLiteModule *module,
    int16_t *outInterleavedStereo, int16_t *fourVoices, size_t frames);
size_t OpenMPTLiteRenderFloatWithScopes(OpenMPTLiteModule *module,
    float *outInterleavedStereo, int16_t *fourVoices, size_t frames);
double OpenMPTLiteDuration(const OpenMPTLiteModule *module);
void OpenMPTLiteDestroy(OpenMPTLiteModule *module);
#ifdef __cplusplus
}
#endif
