# AtariAudio SNDH MFP timing update

Based on `ModS3MPlayer_VS2022_AtariAudio_Headroom_Fix.zip`. The 80% pre-limit mix gain and all analog filter settings remain unchanged. UADE and Musashi remain separate cores. No new dependency or Visual Studio compile unit is required.

## Changes

* SNDH-only MFP counter clock now uses the existing PAL CPU clock (8,021,247 Hz) and 2,457,600 Hz MFP clock with integer rational prescaler phase. Timer deadlines no longer depend on host PCM sample boundaries. A zero timer data byte denotes 256. Running timers advance even when their interrupt enable is clear; enabling does not restart the prescaler. Pending and service state still uses the existing IER/IMR/software EOI model.
* AtariMachine advances the MFP before MMIO accesses and through bounded CPU routine execution. IRQ dispatch uses the earliest due hardware deadline when the CPU is free. Multiple timer expirations while the CPU is busy latch pending state, rather than pretending the counter was paused. Priority order remains GPIP7, A, B, C, D. HBL counting retains the existing simplified 512 CPU-cycle line model.
* A synthetic RESET at the return sentinel no longer charges 132 extra hardware RESET cycles to every player/IRQ call. An IRQ entry now accounts for an approximate 44-cycle exception overhead and starts at interrupt mask level 6. The existing bounded-call architecture and RTE stack convention remain.
* PSG timestamps distinguish successive transfers within one instruction using a four-cycle spacing approximation. The first PSG access adds four wait cycles; MOVEM adds another four after every four subsequent accesses, following the existing Hatari-inspired model. Register-event order is preserved. The weighted YM resampler and STF/PWM filter modes are unchanged.
* The standalone YM/YMT/MIX1 MFP Tick path is deliberately left on its prior sample-clock model; no changes to SteDac, LMC1992, FIR, GUI, SidplayFP or other codecs.

## Tests

Linux CMake Release build (AtariAudio with optional YM enabled), followed by g++ C++17 native regression executables with assertions enabled. See `tests/ATARIAUDIO_MFP_TIMING_RESULTS.txt` and `tests/atariaudio_mfp_timing_regression.cpp`. Both user-provided SNDH files were tested externally, not redistributed in this archive. Real-file test: 10 seconds, default subsong, native decoder PCM16 stereo, six internal rates per title. All remained running, audible by nonzero sample peak, stereo, and without samples at PCM16 rails. No subjective listening test or native MSVC/Windows build was performed. These tests establish timing improvements and basic playback compatibility, not that the reported audible scratch has been eliminated.

## Remaining limitations

No full cycle-exact 68000 bus model, true nested IRQs or interrupt preemption of long player routines. DMA events retain sample-based production and may be dispatched late while the CPU is busy; pulse-width mode and HBL timing remain approximations. PSG bus timestamps are estimates, not complete instruction microcycle tracing. The real STE output can differ. If the scratch persists, compare an authentic recording or a Hatari reference render of the same song/subsong before changing YM waveform generation or adding further filtering.
