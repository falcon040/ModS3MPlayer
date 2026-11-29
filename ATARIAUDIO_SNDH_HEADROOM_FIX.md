# AtariAudio – SNDH mixer headroom / Intensity (200 Hz)

Basis: `ModS3MPlayer_VS2022_SidplayFP_Stereo.zip`.

In `third_party/atariaudio/src/SteDac.cpp`, `SteDac::Mix`, both the combined YM/DMA mid and side components now receive a fixed gain of 0.8 (−1.938 dB) **before** the PCM16 mid/side constraints. This prevents the premature limiting observed in the opening of Intensity (200 Hz). The relative YM/DMA mix, stereo distribution and LMC1992 coefficients and controls are unchanged. The final PCM16 saturation remains as a safety measure; other music or boosted tone settings may still exceed the available headroom. This gain applies to all SNDH playback using SteDac, including STE DMA; standalone YM/YMT/MIX1 playback is unaffected. WaveOut, default audio settings, GUI, FIR and all other codecs are unchanged. No automatic gain control, compressor or additional dynamic DSP was added.

## Tests actually performed

- Built AtariAudio with GCC/C++17, CMake Release and YM enabled, before and after the change.
- `tests/atariaudio_headroom_regression.cpp`: 10 seconds of native stereo PCM16 from both user-provided SNDH files at six internal sample rates; compared against the original library. All 12 configurations per version rendered with nonzero stereo output. Intensity had zero samples at either PCM16 rail after the change. The synthetic mid/side test verifies the intended 0.8 gain before clipping. Reference music is not bundled.
- `tests/atariaudio_hatari_regression.cpp` and `tests/atariaudio_extended_regression.cpp`: passed, with the expected absolute mixer levels adjusted for the intentional −1.94 dB change. Includes hardware, stereo, tone, synthetic YM4/Sinus-SID, duration and 10,000 mutated input tests (without sanitizers in this run).
- `tests/atariaudio_regression.cpp`: 36 capture-sink renderings (Intensity, Lethal Xcess, ROFM2_1.YM; 12 audio configurations each, approximately one second each), plus eight tone-frequency tests and four DMA tests, passed. This is not actual Windows audio output.
- Logs: `tests/ATARIAUDIO_HEADROOM_RESULTS.txt`.

No native MSVC/Windows build, full-song clipping analysis or audible comparison was performed. The measurements establish the reduction of early clipping in the tested excerpt, not the absence of all possible audible distortion.

Reproduce using the CMake build command in `ATARIAUDIO_INTEGRATION.md`, then:

```
g++ -std=c++17 -O2 tests/atariaudio_headroom_regression.cpp /tmp/atari-build/libAtariAudio.a -o /tmp/headroom-test
/tmp/headroom-test Intensity_200hz.sndh 'Lethal_Xcess_(STe).sndh'
```

For the original library add `-DATARI_HEADROOM_BASELINE`.
