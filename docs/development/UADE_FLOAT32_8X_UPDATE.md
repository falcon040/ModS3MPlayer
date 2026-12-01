# UADE 2.13 – native Float32 and full 8× oversampling

Base: `ModS3MPlayer_1.3.1_Frodo_Chip_Display_Fix.zip`. No UADE 3.05 resources or code have been imported. All 154 replayer names, 333 distinct registered identifiers, embedded resources, original score, CPU core, RAM VFS, file detection, codec priority, other decoders and project settings are unchanged. This is a source development revision, not a new binary release.

## Audio

- Direct, anti-aliased and sinc/BLEP Paula sample handlers now provide a native float stereo block. The normal anti-aliased path preserves fractional cycle averages before the Amiga filter; the sinc path retains the fractional part of its fixed-point accumulation. The analog filter coefficients and model remain those of UADE 2.13. Separate filter state keeps the old integer output independent. Normalization uses the original full scale (32768), without an added limiter or PCM16 conversion. Paula mapping remains hardware channels 0+3 left, 1+2 right.
- The existing PCM16 message framing is retained as a synchronization mechanism and for compatibility of the legacy APIs. A parallel native float block shares the same frame cursor and serialized RAM IPC synchronization as the four existing scope lanes; no process, external library or extra DLL is required. The old PCM16 output and legacy frontend effects are still generated internally for the old APIs; the player's Float32 path uses neither their quantized data nor their effects. The main player's existing DSP remains downstream. The embedded configuration does not enable these legacy effects.
- `UADE_RenderFloat` and `UADE_RenderFloatWithScopes` return interleaved stereo float samples (2 × requested frame capacity); the latter also returns four interleaved display-only PCM16 scopes (4 × requested frame capacity). The same render cursor, partial reads, reset, end detection, error handling and one-instance restrictions apply as with the PCM16 API.
- The API maximum is 384000 Hz. The adapter now passes the actual requested mixer rate to the UADE core: 88200 / 96000, 176400 / 192000, 352800 / 384000 Hz for 2×, 4× and 8× at 44.1/48 kHz. Blackman now uses the normal 81 / 321 / 1281 taps. SoXR uses the actual input clock. No artificial upsampling of 192 kHz PCM. Four Paula scopes remain synchronized at the output frame rate using the existing decimation path.
- Audio Engine Infos displays Float32, actual rate and actual oversampling. Total decoder families: 16; native Float32 paths: 11. Earlier development notes and existing release assets/reference PDFs remain historical, not updated binaries or current specifications.

## Tests performed (Linux GCC/G++, Release)

- Static UADE engine CMake build; bundled static SoXR compiled from the same seven C translation units used by the main project.
- Native regression: 12 cases (two MOD fixtures × six rates). Finite nonzero stereo, fractional values between PCM16 steps, exact equality with/without scopes and across different render chunk sizes after reset, scope equality with legacy PCM16, invalid API inputs, stop. The synthetic four-voice fixture activates all four lanes. Max absolute sample deviation from the separately rendered legacy PCM16 signal is below 1.82 PCM16 LSB in these test excerpts.
- Actual UADE adapter, mock WaveOut: 24 cases (two MOD fixtures × two output rates × three factors × two resamplers). RAM and file paths, metadata, cancellation, scope synchronization, distinct 4×/8× output. The mock removes the SoXR transport prefix. Existing historical external UADE Songs fixtures are absent from this archive and not tested.
- Duration/short-read/FIR adapter mock: 72 cases at full rates, including partial final groups, cancellation and duration probes. Existing ambiguous Hippel alias audio probe deliberately keeps its legacy PCM16 logic to avoid changing codec selection.
- Audio info regression: 216 codec/settings combinations, 36 additional SidplayFP chip cases, 72 Frodo chip display cases, 4608 DSP/resampler info cases.
- Shared SoXR WaveOut mock: 48 cases for exact sample/duration behavior, short/long streams and DSP off/on. This is a shared-path regression, not a physical audio-device test.

See `tests/uade_float32_testlogs/` for the newly captured output. The real playback tests use the stock default UADE internal anti-aliased mode, not the optional direct/sinc internal configurations; those paths are implemented but not separately exercised here. No MSVC/Win32/x64 build, physical WaveOut, subjective listening, long-play or full-format compatibility test was performed. No CPU benchmark or executable size measurement was performed.

## Reproduction from project root

```sh
cmake -S third_party/uade -B /tmp/uade-build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/uade-build --target uadeengine -j

g++ -std=c++17 -O2 -pthread -Ithird_party/uade/engine tests/uade_float32_native_regression.cpp /tmp/uade-build/libuadeengine.a -lm -o /tmp/uade-native
/tmp/uade-native
/tmp/uade-native tests/fixtures/uade_four_voices.mod all

g++ -std=c++17 -O2 -pthread -Itests/mock_winmm tests/uade_duration_regression.cpp -o /tmp/uade-duration
/tmp/uade-duration

g++ -std=c++17 -O2 tests/audio_info_model_regression.cpp -o /tmp/uade-info
/tmp/uade-info

# Build the bundled SoXR static archive outside the source tree.
root="$PWD"
mkdir -p /tmp/uade-soxr
(cd /tmp/uade-soxr && gcc -O2 -DSOXR_LIB -I"$root/third_party/libsoxr" -c "$root"/third_party/libsoxr/{soxr,data-io,dbesi0,filter,fft4g64,cr,cr64}.c && ar rcs libsoxr.a *.o)
g++ -std=c++17 -O2 -pthread -DMODS3M_ENABLE_SOXR -Itests/mock_winmm tests/uade_oversampling_real_test.cpp /tmp/uade-build/libuadeengine.a /tmp/uade-soxr/libsoxr.a -lm -o /tmp/uade-real
/tmp/uade-real

g++ -std=c++17 -O2 -pthread -DMODS3M_ENABLE_SOXR -Itests/mock_winmm -Isrc tests/soxr_waveout_regression.cpp src/audio_waveout.cpp /tmp/uade-soxr/libsoxr.a -lm -o /tmp/uade-soxr-wave
/tmp/uade-soxr-wave
```
