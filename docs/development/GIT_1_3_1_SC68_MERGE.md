# Git v1.3.1 – SC68 / codec fallback integration

Base: user-supplied ModS3MPlayer-1.3.1.tar.gz. This is the new development baseline, not a new tagged release. Version 1.3.1 resources are unchanged. Changes from the FFT Color Matrix 44 Sorted baseline to SC68 MSVC C4996 Fix were merged into the Git tree. The 44-color palette was already present. Git workflows, existing docs, screenshots and release assets remain; release notes and README now describe 15 codec families and nine native Float32 decoder paths.

- Codec fallback: each compatible engine is tried once before advancing; manual preference persists. Shared output failures stop playback.
- SC68 Atari-only: SC68 v1/v2, compatible gzip/ICE, SNDH/SND; no Paula, 44 embedded replayers. AtariAudio remains first for native SNDH when compatible. BLEP is default, PULS retained internally. Native Float32, up to 384 kHz, shared Blackman/SoXR and DSP. Config codec ID 12 appended without renumbering earlier IDs.
- SC68 C4996 fixes retained; no project-wide warning suppression.
- Four obsolete optional example file references removed from the project and filters; those files were already excluded from the Git source archive. No Git baseline files deleted.
- Existing PDF references remain historical; not revised here.

Verification in this merge: Linux CMake Release SC68 smoke/high_rates/float32 tests passed; codec fallback test (106496 combinations and 22 mock scenarios), player configuration UI tests, configuration and color palette regression tests passed. Solution and project reference checks and XML parsing passed. No native MSVC build or real Windows playback performed. A further compiler error was reported during the merge, but its diagnostic text was not available; no specific fix for that new error is claimed.

SC68 is GPL-3.0-or-later; distribution of the combined work requires compatible licensing and review of embedded replayer resource rights.
