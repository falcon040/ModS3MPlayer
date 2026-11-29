# FFT spectrum visualization

Base: ModS3MPlayer_VS2022_SAP_Legacy_Block_Fix.zip.

- Left-click anywhere inside the original 132 x 52 logical-pixel waveform rectangle to switch between four vertical channel scopes and a single spectrum analyzer. The original scopes remain the startup default. The mode persists across tracks and settings changes within the session; no INI setting is added. No control is moved and the 800 x 240 canvas and existing 50/70/100% scaling are unchanged. The mouse cursor becomes a hand over the visualization; double-click there does not change the window scale. Menus retain their existing hit-test priority.
- The spectrum has 28 log-spaced bands from 60 Hz to 20 kHz, a 4096-frame Hann window, and a fixed -66 to 0 dBFS-equivalent amplitude scale (peak FFT bin in each band). Left and right power are combined, not summed as mono; opposite-phase stereo remains visible unless it has already been removed by the user's audio crossfeed. DC is excluded. Translucent aqua-to-ice-blue rounded bars occupy the old scope rectangle, with a subtle baseline. Existing Waveform-Tempo refresh control applies to both views.
- WaveOutSink copies the already converted device samples into a 32768-frame byte history after successful submission. Idle audio is represented by zero in this visualization-only history. The actual device playback cursor determines the most recent analysis window, with zero padding at track start. New tracks and device reconfiguration reset the history boundary. Pause/stop/device errors return an empty snapshot. The ring is heap allocated (~256 KiB) to avoid increasing the Win32 UI stack significantly. The existing mutex protects snapshot copies; FFT is computed outside the mutex, on the GUI thread, only in spectrum mode when drawn. No FFT, new filter, quantization or modification of the output buffers occurs on the audio thread. Precomputed FFT tables are created once on first spectrum use.
- No decoder, native render path, FIR, stereo/mono mix formula, volume mapping, output format, playback navigation, build number, or compiler/linker optimization has been changed.

## Verification (Linux/GCC)

- `g++ -std=c++17 -O2 -Wall -Wextra -pedantic -Isrc tests/spectrum_analyzer_regression.cpp -o spectrum_test`: passed all 56 band-center tone cases across both output rates, independent stereo power, amplitude calibration, silence, DC, and PCM16/Float32 history tests (wrap, cursor, idle, track reset).
- Same analyzer regression with `-fsanitize=address,undefined`: passed.
- `g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc tests/spectrum_waveout_regression.cpp src/audio_waveout.cpp -o spectrum_sink_test`: passed all 12 audio configurations. The controlled mock holds the playback cursor at the end of music while future idle blocks are queued. The snapshot matches each actual expected final-format sample; pause/resume, stop and new-track reset checked.
- Existing `audio_float_waveout_regression.cpp`: all 12 output configurations passed, including mix/gain, quantization, clipping, and rejected-format handling.
- Existing `verify_repaired.py`: passed. Full project ZIP integrity and original-entry comparison checked.

The actual native Visual Studio build, real Windows WaveOut driver, GUI hit testing and visual rendering at all window scales have not been executed in this Linux environment. No CPU measurements on Windows were made. The source preserves the original decoder code byte for byte. The new analyzer uses a small continuous history copy even when the four-scope view is selected.
