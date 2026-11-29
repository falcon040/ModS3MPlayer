#pragma once
// Shared voice -> one of four waveform lanes. 1-4 voices map one-to-one;
// larger modules use blocks of four voices per lane. After 16 voices,
// each additional group cycles through the four visible lanes.
#ifdef __cplusplus
extern "C" {
#endif
static inline int voice_scope_slot(unsigned ordinal, unsigned voiceCount) {
    if (voiceCount == 0 || ordinal >= voiceCount) return -1;
    return voiceCount <= 4 ? (int)ordinal : (int)((ordinal / 4u) % 4u);
}
#ifdef __cplusplus
}
#endif
