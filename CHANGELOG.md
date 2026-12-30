# Changelog

## 1.4.1

### Added
- Automatically load and apply an existing portable `ModS3MPlayer.conf` at startup, before audio initialization, initial window display and command-line playback. Missing files leave defaults silently; invalid or unreadable files warn without partially applying settings. Manual read/write of settings is retained.
- On clean exit, persist the current playlist’s top-level folder and ZIP sources in the same config; on startup, rebuild the playlist without auto-playing or retaining individual songs. Explicit command-line input wins; missing roots are retained for retry. Other preferences remain manually saved. Older integer-only config files remain readable.

### Changed
- Compact right-side playlist: scale row height and Verdana font to the player window; 7/9/11 visible rows at 50/70/100% instead of 4/6/10. Original filenames, continuous numbering, theme, content-based width and mouse interaction are retained.
- High Contrast White playlist: pure-white filenames and brighter, slightly softer numbering with a brighter selected index; background, transparency and font geometry unchanged.

### Fixed
- FFT and playback visualization long-run cursor synchronization: recover absolute WaveOut positions from the actual device queue and completed headers, including counter wraps and invalid cursor reports.

## 1.4.0

- Audio Engine Infos: three compact, playback-specific Render Path rows for system, sound chip and engine details; active decoder metadata follows codec fallback and track changes.

### Added
- Atari-only SC68 3.0.0a integration with embedded replay resources, native Float32, BLEP stereo and STE DMA.
- Frodo 4.5 SID core with MOS 6581/8580, PAL/NTSC, Float64 filtering and native Float32 stereo; classic PSID and DAT/SID loader integration.
- Automatic fallback across compatible decoder engines and 44 FFT color profiles.

### Changed
- UADE 2.13 core now renders native Float32 and full 2×/4×/8× up to 384 kHz. The 3.05 replayer resource collection is merged without replacing the CPU or Paula core. 175 names, 375 identifiers; 196 embedded resources. All 167 original resources are backed up outside the embedded resource input.
- Updated Hippel ST is the sole active ST replayer; old portable configuration keys remain readable but no longer select the legacy version. The gear button is labelled UADE.
- Updated German and English technical reference manuals (35 pages each).
- Release metadata and GitHub release notes synchronized to 1.4.0; tag-triggered x86/x64 builds and draft packaging retained with explicit redistribution approval gate.

### Fixed
- SC68 MSVC integration, unsupported MFP timer-mode handling and defensive parser/emulator checks.
- Shared legacy SID error handling and Frodo output validation; Afterburner ring modulation and correct effective SID chip display.
- UADE Hippel ST compatibility with the earlier Astaroth repair preserved.

Previous development snapshots and their test records are retained in `docs/development/` and `tests/`. See `docs/releases/v1.4.1.md` for current release notes and `docs/releases/RELEASE_CHECKLIST.md` for outstanding release checks.
