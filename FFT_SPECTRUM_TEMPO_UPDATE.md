# Shared Waveform-Tempo / FFT update rate

Base: ModS3MPlayer_VS2022_FFT_Spectrum_Analyzer.zip.

The previous implementation used the shared UI timer for repainting, but recomputed the spectrum on every paint, including unrelated mouse hover and settings changes. The existing Waveform-Tempo control now also governs the actual periodic FFT measurements. The 28-band levels are cached on the GUI thread. WM_TIMER refreshes the cache only in spectrum mode during playback with the window visible (not minimized); drawing only reads the cache. Entering spectrum mode performs one immediate measurement, independent of the timer. New playback and pause clear the cache; stopped/paused states draw an empty spectrum. There is no new timer or change to the original waveform rendering.

The existing 10–30 Hz range, 15 Hz startup default, slider label and geometry are unchanged. The Windows timer uses rounded millisecond intervals (100 ms, 67 ms and 33 ms at 10, 15 and 30 Hz); real cadence depends on Windows message scheduling. While dragging, changing the rate restarts the timer as previously. No changes to FFT window, colors, decoder, audio thread, FIR, or WaveOut output.

## Verification

- Portable spectrum_analyzer_regression.cpp: all 56 frequency-band cases, phase, amplitude, DC/silence and history tests passed (GCC C++17 O2).
- Portable spectrum_waveout_regression.cpp: all 12 audio configurations, playback cursor, pause/resume, stop, track reset passed (GCC C++17 O2, WinMM mock).
- verify_repaired.py: passed.
- Source review: only the timer and explicit visualization toggle invoke RefreshSpectrum; DrawSpectrum reads cached levels only. The native Windows GUI cadence and MSVC build have not been measured/tested here.
