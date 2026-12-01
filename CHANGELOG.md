# Changelog

## 1.4.0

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

Previous development snapshots and their test records are retained in `docs/development/` and `tests/`. See `docs/releases/v1.4.0.md` for release notes and `docs/releases/RELEASE_CHECKLIST.md` for outstanding release checks.
