# DSP controls range / SoXR lock

Base: ModS3MPlayer_VS2022_DSP_Suite_SoXR_MSVC_Fix.zip.
- Crystalizer: 0.0 (Off) to 3.0 in 0.1 steps, shared maximum in UI and DSP validation. Original FIR2 formula unchanged. Values outside the range clamp to the nearest endpoint.
- SoXR quality and phase: disabled/dimmed in Blackman mode. The same enabled predicate governs drawing, hit testing and button actions. Stored SoXR choices survive a switch to Blackman and back. During an audio configuration change, resampler buttons are temporarily disabled as before (now visually indicated).
- Oversampling remains active for both engines: decoder render rate = output sample rate × effective oversampling. Blackman changes tap count; SoXR changes conversion ratio, with quality and phase independent. UADE remains limited to 4x effective, including when 8x is selected (Blackman uses 641 taps then). MikMod retains its own internal 4x HQ mixer. No decoder, resampler algorithm or build-setting changes.

## New verification (Linux GCC/G++)
- 123 handler checks (isolated actual C++ GUI handler methods, mocked platform/UI, 50/70/100% scaling).
- 120 DSP reference/bypass/block tests (including BS2B library comparison and clamp tests).
- 4608 DSP/resampler info configurations, 192 codec configurations and 36 SidplayFP configurations.
- 12 float FIR tests and 72 SoXR combinations; 48 SoXR WaveOut mock tests.
- No native MSVC build, GDI+ visual test, new listening test or CPU benchmark.

See tests/dsp_menu_controls_regression.py and the existing tests and DSP_SUITE_UPDATE.md for reproduction. Existing logs in tests/dsp_suite_testlogs remain historical.
