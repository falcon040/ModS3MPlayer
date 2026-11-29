# AtariAudio – reference-compatible SNDH rendering

Base: `ModS3MPlayer_VS2022_AtariAudio_MFP_Timing.zip`. This update supersedes the **default SNDH timing** descriptions in ATARIAUDIO_HATARI_UPDATE.md and ATARIAUDIO_MFP_TIMING_UPDATE.md. Those documents describe earlier development stages.

## Reason and changes

The user's listening comparisons identified the original AtariAudio 1.31 and STE Extended (variant F, 4x High) as clean; Hatari-based variants G/H and current direct 44.1 kHz variant E scratched. Thunderdome also sounded best in D/F. This is a regression in the later signal/timing path, not evidence of a single isolated faulty instruction or that high oversampling is bad.

SNDH production rendering uses the STE Extended reference behavior by default: 2 MHz YM clock, original integer tick averaging, immediate PSG accesses, atomic IRQ routines and the original sample-clock dispatch order (YM, DMA, mix, timers A/B/C/D/GPIP7). Legacy MFP register read compatibility and fixed original IRQ vectors are restored. No PSG wait cycles or delayed writes in this mode. Current physical CPU clock remains for Microwire. Standalone YM/YMT/MIX1 still use their existing renderer; no other codec is changed. The audio-info popup and SNDH clock metadata reflect the actual default.

The experimental cycle-timed MFP/event-queued PSG/weighted YM path remains in source, explicitly opt-in via `AtariMachine::Startup(rate, predictable, true)` for development and regression tests only. It is NOT used by SNDH playback in the player and is not presented as a production GUI mode. Hardware pending/priority, CPU-cycle MFP, per-instruction wait and timestamp refinements are thus not active by default. Full cycle-exact bus execution and nested IRQs remain unimplemented. The compatibility profile deliberately prioritizes the user's verified listening reference over the unverified advanced timing.

The latest 8-byte STE DMA FIFO, 50-kHz averaging, LMC1992 shelves (118.276 Hz/8438.756 Hz), 128-cycle Microwire, smudge blitter, measured ABC stereo, scaled DC removal, optional STF/PWM filters, and 0.8 pre-limit mix gain are retained. UADE and Musashi remain separate. No new dependencies or VS build units. No GUI or shared Float32/FIR/WaveOut changes apart from accurate audio-info strings.

## Validation

Rebuilt both exact STE Extended and updated sources using Linux/GCC C++17 Release, optional YM enabled. For each of Intensity and Thunderdome, 1,764,000 native mono samples (10 seconds, 176400 Hz, deterministic startup, unfiltered) match `round(F * 0.8)` exactly. Max absolute difference before rounding 0.4 PCM16 counts. Reference F was also independently rebuilt and raw mono files matched the previous listening comparison input byte-for-byte. FNV-1a fingerprints of these level-adjusted reference signals are in `tests/atariaudio_reference_regression.cpp`. Additional isolation builds with only weighted averaging or only the 2.005311 MHz clock restored produce different waveforms; see log. The RMS/correlation differences cannot establish audibility or identify the sole cause of scratching. The entire reference path is restored rather than declaring any one modification safe without listening.

- 18 default-subsong native mono/stereo render comparisons, 10 seconds each, six internal sample rates for each of the three user files. All running, stereo, no PCM16 rails, stereo sum vs 2*mono <= 1 count.
- Seven Lethal Xcess subsongs, 10 seconds at 176400 Hz; five have nonzero DMA visual frames. All running, no PCM16 rails. Visual levels are an activity proxy, not a comparison against real hardware.
- 36 actual player adapter capture configurations (mock WinMM) for the three titles, one second each, 44.1/48 kHz, 16/32 bit, 2/4/8x; 8 tone and 4 DMA-rate tests. 180 info configurations (144 general + 36 SID count).
- Both timing modes: 614 real 68000 IRQ calls in 100 ms at six rates each; experimental prescaler and pending/priority tests pass; 12 analog filter response tests across both resamplers; FIFO, Microwire, smudge and timed PSG pulse tests pass.
- Native ABC, LMC, YM4, synthetic Sinus-SID, duration and 10000 deterministic malformed-file mutation tests pass (not a complete security fuzz test). Test music is not included in project ZIP.

Build: `cmake -S third_party/atariaudio -B /tmp/atari-build -DATARIAUDIO_ENABLE_YM=ON -DCMAKE_BUILD_TYPE=Release` and `cmake --build /tmp/atari-build`. Link `g++ -std=c++17 -O2 tests/atariaudio_reference_regression.cpp /tmp/atari-build/libAtariAudio.a -o /tmp/reference-test`, then pass the three external SNDH file paths in the order Intensity, Thunderdome, Lethal Xcess. See `tests/ATARIAUDIO_REFERENCE_RESULTS.txt` and `tests/ATARIAUDIO_REFERENCE_ISOLATION.txt`. No native MSVC/Windows build, full song playback or subjective listening test performed here. The user must confirm the scratch is gone on the actual player.
