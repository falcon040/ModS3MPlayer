# Palette revision — Amiga Workbench / Graphite / Champagne

Base: ModS3MPlayer_VS2022_Flat_Glas_8_Themes.zip.
Only profiles 4, 5 and 6 are replaced. Flat Glas, Arctic Blue, Aqua Mint,
Emerald Glass and Slate Violet retain exactly the previous color transforms.

4. Amiga Workbench — blue #0055AA, white #FFFFFF, black #000000,
   orange #FF8800, with existing glass gradients and opacity. This is a
   classic Workbench-inspired approximation; the latest inline reference
   image could not be accessed for pixel sampling in this session.
5. Graphite — neutral dark gray.
6. Champagne — muted warm beige-gray.

No new menu geometry, drawing calls, audio logic, decoder, DSP or build settings.
The original FFT palette selection and volume boost indication remain separate.
All numeric config indices are retained. Existing ui_theme=4/5/6 selections
therefore now select the corresponding replacement palette. No file migration.
The serialization comment is updated; all config parsing behavior is unchanged.

Tests run on Linux: actual extracted UI menu methods with portable stubs
(156 cases, all 3 scales); config round trips (2000, 81 invalid); config UI
(21 geometry checks plus file I/O stubs); DSP UI (123); FFT palette regression;
83,886,080 unchanged RGB comparisons across five profiles, new RGB range and
Amiga anchor checks. Reproduce additional palette check:
`g++ -std=c++17 -O2 -Isrc tests/ui_theme_palette_revision.cpp -o /tmp/palette && /tmp/palette`.
Native MSVC and actual Windows GDI+ visual tests not performed. Baseline
optional SidplayFP filters file remains absent.
