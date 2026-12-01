#pragma once

// Compatibility for PSID tunes with replay code in RAM under BASIC ROM.
// Only the first audio block is probed; ordinary tunes retain the original
// bank-switching emulation and its exact PCM output.

#include "emucfg.h"
#include "sidtune.h"
#include "../sid/resid_hooks.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

enum class SidMemoryModeResult {
    Original,
    TransparentRom,
    RestoreFailed
};

inline SidMemoryModeResult FillFirstSidBlockWithCompatibility(
    emuEngine& emulator, sidTune& tune, const emuConfig& originalConfig,
    uint16_t selectedSong, int16_t* output, unsigned highFrames) {
    const auto samples = static_cast<std::size_t>(highFrames) * 2U;
    const auto bytes = static_cast<udword>(samples * sizeof(int16_t));
    sidEmuFillBuffer(emulator, tune, output, bytes);
    const auto anyAudio = [samples](const int16_t* pcm) {
        if (gResidHooks) return gResidHooks->hasSignal();
        return std::any_of(pcm, pcm + samples,
                           [](int16_t sample) { return sample != 0; });
    };
    if ((gResidExecutionGuard && gResidExecutionGuard->failed) || anyAudio(output)) return SidMemoryModeResult::Original;

    // The original bank-switching environment can execute BASIC-ROM stubs
    // instead of the tune's RAM player (e.g. Wizball). Try the alternate
    // environment without altering audio, filtering, clock or volume settings.
    emuConfig alternateConfig = originalConfig;
    alternateConfig.memoryMode = MPU_TRANSPARENT_ROM;
    const bool alternateReady = emulator.setConfig(alternateConfig) &&
        sidEmuInitializeSong(emulator, tune, selectedSong);
    if (gResidExecutionGuard && gResidExecutionGuard->failed) return SidMemoryModeResult::Original;
    if (alternateReady) {
        sidEmuFillBuffer(emulator, tune, output, bytes);
        if ((gResidExecutionGuard && gResidExecutionGuard->failed) || anyAudio(output)) return SidMemoryModeResult::TransparentRom;
    }

    // Both environments begin with silence (or alternative failed): keep
    // the original behavior and the exact original first audio block.
    emuConfig restoredConfig = originalConfig;
    if (!emulator.setConfig(restoredConfig) ||
        !sidEmuInitializeSong(emulator, tune, selectedSong)) {
        return SidMemoryModeResult::RestoreFailed;
    }
    sidEmuFillBuffer(emulator, tune, output, bytes);
    return SidMemoryModeResult::Original;
}
