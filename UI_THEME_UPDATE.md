# UI Themes — Portable Config extension

Basis: ModS3MPlayer_VS2022_Portable_Config.zip. No decoder, audio engine,
DSP, resampler or compiler/linker setting was changed.

## Bedienung
- Right-click the existing ellipsis button to toggle the new Color Theme list.
- Left-click a row to select the palette immediately and close the list.
- The current palette has a checkmark and a highlighted row. Each row displays
  a swatch of its actual background and accent colors.
- Escape, click outside or loss of application activation dismisses the list.
- Left-clicking the ellipsis still opens the existing settings popup.
- The list reuses the 360 x 228 logical-pixel settings region without covering
  the header buttons; all eight rows fit at 50%, 70% and 100% window scale.
- The original Flat Glas layout, colors, fonts, alpha values and geometry are
  preserved at index 1. Seven alternatives are based on the approved mockup;
  Silver Night is omitted because it is closest to the original palette.

## Palette and scope
1. Flat Glas (default)
2. Arctic Blue
3. Aqua Mint
4. Lavender Mist
5. Rose Quartz
6. Sunset Amber
7. Emerald Glass
8. Slate Violet

`src/ui_theme.h` defines the color transformations. Non-default palettes tint
existing GUI colors while preserving highlights, shadows and alpha. They apply
throughout the main player, waveform traces, settings/codec/DSP/theme overlays,
playlist, instrument/metadata window and Audio Engine Infos. Existing independent
FFT profiles and the amber volume boost indication are deliberately unchanged.
Native Windows system dialogs are not custom-drawn and retain their system theme.
The change invalidates the existing windows only: no decoder or audio restart.

`Write Config` writes `ui_theme=1..8` to the existing ModS3MPlayer.conf beside
 the EXE. `Read Config` restores it. Old version-1 configs without the key retain
 the current theme (Flat Glas on fresh startup). Invalid values reject the entire
 file, as before. Manual save/read behavior is unchanged.

## Checks
- 156 UI menu / repaint / alpha checks with extracted actual source methods
  and portable stand-ins for Win32/GDI+; all three scale factors.
- Exhaustive original RGB identity (16,777,216 colors); eight distinct palette
  samples. Alpha retained by the GDI+ wrapper.
- 2,000 full configuration round trips, 81 rejected malformed/range inputs,
  10 spectrum restore cases. Also passed ASan/UBSan for config test.
- 21 original settings-menu checks, config I/O / failure and no duplicate
  restart, plus theme-only reload without audio reconfiguration (stubs).
- 123 DSP menu and existing FFT palette regressions passed.
- Native Windows/MSVC build and actual GDI+ visual verification not performed.
  The baseline already lacks the optional SidplayFP .vcxproj.filters file.

See tests/theme_testlogs/ for the recorded results. Test commands (Linux):
```
python tests/ui_theme_regression.py
python tests/player_config_ui_regression.py
python tests/dsp_menu_controls_regression.py
g++ -std=c++17 -O2 -Isrc tests/player_config_regression.cpp -o /tmp/config_test && /tmp/config_test
g++ -std=c++17 -O2 -Isrc tests/spectrum_colors_regression.cpp -o /tmp/spectrum_test && /tmp/spectrum_test
```
