# FFT long-run cursor fix (1.4.0)

## Symptom and root cause

After prolonged device uptime, the FFT can display its baseline only while music continues. The original implementation extended a WinMM 32-bit raw position with modular deltas. It discarded deltas larger than half the assumed counter range and never repaired the resulting absolute position. Missing queries spanning wraps, unexpected driver resets or changes in reported units could therefore permanently desynchronize the cursor from the 32768-frame FFT history. Normal 32-bit sample and byte wraps with frequent position reads were already handled correctly. The exact driver behavior on the reported Windows machine is not known; the long-run failure was reproduced with synthetic WinMM reports.

## Implementation

- `WaveOutSink::Pump` records the absolute end of each successfully unprepared completed device block, including idle PCM. The independent 64-bit completion clock is preserved over song changes and reset on device reconfiguration only.
- `ReadDevicePositionLocked` maps each raw cursor into the interval bounded by confirmed completed frames, at most six queued blocks and total submitted frames. It does not depend on the last raw value, UI refresh rate, or the number of skipped wraps.
- Supports TIME_SAMPLES, TIME_BYTES, TIME_MS (unwrap the millisecond epoch before frame conversion) and sample reports derived from a wrapping byte counter. Unexpected/unsupported/failed reports fall back to conservatively played frames and recover on subsequent plausible reports.
- The absolute position remains monotonic and bounded by submissions. The fallback stays within one device queue; the compile-time FFT-history assertion guarantees room for the queue and an analysis window. No future idle/music is used as a fallback position.
- Existing mutex and playback/track/pause/reset semantics remain in place. The audio signal, FFT math, DSP, decoder engines, UI and version number are unchanged. No extra WinMM polling is added to the pump.

## Verification

Portable Linux/GCC builds using the existing WinMM mock:

- `spectrum_long_run_regression.cpp` (new): both sample rates and formats, full and byte-derived sample wraps, byte wraps, time format changes, multiple wraps without queries, first query after days, TIME_MS wraps across multiple epochs, invalid/unsupported/failed reports, backwards jitter, pause/stop/track reset and recovered nonzero spectra.
- `spectrum_waveout_regression.cpp` (extended): 12 existing configurations; actual production pump's completed-header fallback on the first failed cursor query, while future idle blocks are queued.
- Existing analyzer (56 tones), spectrum colors, float output (12 configurations), fast switching, CPU pressure and queue slider regressions passed.
- New long-run regression also passed AddressSanitizer and UndefinedBehaviorSanitizer with leak detection disabled. LeakSanitizer was unavailable in the restricted execution environment.
- `verify_repaired.py` and `scripts/verify-release.py v1.4.0` passed (structural checks, not a native build).

Example:
```sh
g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc tests/spectrum_long_run_regression.cpp src/audio_waveout.cpp -o spectrum_long_run
./spectrum_long_run
```

A native Visual Studio x86/x64 build, real WinMM device and actual multiday Windows playback remain to be verified.
