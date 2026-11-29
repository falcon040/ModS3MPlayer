# FFT spectrum color profiles

Base: ModS3MPlayer_VS2022_FFT_Waveform_Tempo.zip.

Ten translucent Flat Glass gradients (low to high frequencies): Aqua/Ice (existing default), Ocean/Frost, Mint/Jade, Violet/Lavender, Rose/Pearl, Amber/Gold, Coral/Peach, Aurora, Silver/Ice, Lime/Champagne. The bar and baseline alpha, geometry and original default RGB values are unchanged. The palette changes only on a completed right click inside the visible spectrum. The next click after profile ten selects profile one. Rapid clicks including WM_RBUTTONDBLCLK are handled; release outside and capture loss cancel the pending click. The left button retains the visualization toggle; a right click on the ordinary scopes or under a menu does not select a palette. The selection is session-local, retained during track/codec changes and mode switching, and reset to the original palette on application restart. No persistent settings were introduced.

Color changes repaint the cached spectrum, without running an additional FFT or altering its measurement rate. No audio, decoder, menu or window geometry changes.

Files: src/main.cpp, src/spectrum_colors.h, ModS3MPlayer.vcxproj and .filters (header entry), tests/spectrum_colors_regression.cpp and this document.

Verification (GCC C++17, O2): 10 palette endpoints, 280 band colors, exact original palette colors, 30 click cycles, canceled/invalid clicks; 56 frequency-band tests, stereo phase, dB and history; 12 WaveOut mock configurations, output sample capture, pause/resume and track reset. Project verification script and archive integrity checked. Windows/MSVC build, actual GUI mouse dispatch and visual rendering have not been tested here.
