# GME KSS: Y8950 / MSX-AUDIO integration

Base: ModS3MPlayer_VS2022_GME_KSS_Teilfix_4Scopes.zip.
Source: user-supplied emu8950-develop.zip, commit bf9f0112e5bcbbbbd598212514601f9c992fb673. Four C/header files plus original MIT license and changelog are in third_party/libgme/gme/ext. No extra DLL or new project. No private music included.

## Changes
- Kss_Emu: instantiate Y8950 only on MSX with header bit 3; route C0/C1 writes and status/data reads through real OPL API; remove fixed 0x88 response. Run chip before reads/writes and at end of each frame, one native tick per 72 Z80 clocks. Add OPL_calcNative entry point to bypass the chip's own resampler and unused mono mixer. Retain previous YM2413 and stack fix.
- 9 physical Y8950 FM channels (rhythm output paired by physical channel) plus separate ADPCM voice. Dynamic names/types, maximum 32 voices for dual FM KSS, explicit unsigned mute-bit shifts. Clear ADPCM RAM at track restart, guard allocation, use calloc in ADPCM constructor to make failure cleanup safe; MSVC-compatible inline spelling. Preserve original chip implementation otherwise.
- Audio gain for Y8950 uses the same 0.8 * GME gain convention as YM2413; not calibrated against physical hardware. Original upstream ADPCM/status approximations remain (including always-ready BRDY before masking). No claim of cycle-exact MSX emulation or complete KSS compatibility.
- Added both C sources and headers to main VS2022 project and filters. Existing scope multichannel mechanism groups voices modulo 8 then folds into four lanes. No duplicated output, no changes to GUI, common Float32 FIR, PCM16/IEEE Float settings or other decoders. GME native output remains PCM16.

## Tests
Clean Linux GME build (all top-level C++ sources and 3 C cores) and player adapter with mock WaveOut. 48/48 cases: two supplied KSS files (first four seconds), NSF and VGZ fixtures, 44.1/48 kHz, 2x/4x/8x, 16/32-bit settings. All 24 KSS cases have all four scope groups nonzero. NSF/VGZ Float32 output hashes unchanged relative to prior KSS fix in all 24 cases. These are pre-device samples, not hardware output tests.
Independent 30-second renders with only PSG/SCC, YM2413, Y8950 FM, or Y8950 ADPCM unmuted: both dual-FM files have nonzero output from YM2413, Y8950 FM and ADPCM; PSG/SCC silent. Xtazy first second silent during initialization; no forced skipping. See tests/gme_kss_y8950_voice_regression.cpp and tests/gme_kss_y8950_testlogs/.
Native Windows MSVC build, real WaveOut, GUI visual inspection, full musical listening and hardware-reference comparison not performed. Relative FM gain, upstream timing/ADPCM approximations and other KSS titles require further validation.
