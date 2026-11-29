> Historischer Teilfix: Y8950 ist inzwischen integriert. Siehe GME_KSS_Y8950_UPDATE.md.

# GME KSS / four scopes — partial compatibility update

Base: ModS3MPlayer_VS2022_GME_Float32_Minimize.zip. No changes to GUI geometry, audio settings, WaveOut, other decoders or project settings.

## KSS
- The original GME returned all-zero samples for both supplied MBM2 KSSX files (8 seconds tested at 44100 Hz). Both use flags 0x5D. The original KSS core does not implement their FM chips.
- Reuse the already integrated emu2413 OPLL implementation for MSX-MUSIC, with timed 7C/7D writes and 14 separate melodic/rhythm voice outputs through Blip_Buffer. Move the initial stack below the F37D-F37F BIOS hook to prevent overwriting the return address.
- **Incomplete MSX-AUDIO support:** on dual-FM MSX files, a read of C0 returns BRDY+IRQ (0x88) to allow drivers to finish otherwise stalled ADPCM transfers. MSX-AUDIO writes/samples are discarded; no Y8950 FM, timers or ADPCM sound is implemented. The metadata warning explicitly states partial playback. This compatibility workaround is not a correct hardware status model. A proper Y8950 core should replace it. No filename-dependent fixes.
- Both supplied files produce nonzero output after these changes. This is not verification of the complete arrangement or timing. The original songs remain external to the archive.

## Four waveform groups
- GME multichannel API for supported classic engines; fold eight stereo voice lanes into four groups. VGM/VGZ/GYM/SPC use separate muted-voice renders, up to four auxiliary emulators. All auxiliary instances run at final output sample rate, not oversampling rate. Empty/inactive groups are silent. The audio emulator and FIR history are independent. Additional CPU cost is expected and has not been benchmarked on Windows.
- GME retains its PCM16 decoder output, the common float FIR and existing output settings.

## Tests
- Rebuilt GME C/C++ files with GCC/G++ on Linux. Mock WaveOut adapter: 48/48 configurations (4 inputs x 2 rates x 3 oversampling factors x 2 output bit-depth settings). KSS first four seconds, NSF/VGZ first half second. Audio finite, nonzero, fractional post-FIR values, correct scope count. Both KSS input files are user-owned external test inputs.
- NSF and VGZ audible float sample hashes match the original adapter in all 24 configurations. (Noncryptographic hash of float words.) In tested excerpts, Crystal and VGZ have four nonzero groups; Dandan three; NSF two. Quiet groups are not duplicated or fabricated.
- Logs in tests/gme_kss_scope_testlogs. No native MSVC build, real WaveOut hardware test, full listening test or CPU benchmark performed. Native output bit-depth settings were exercised through the mock, not through a physical output device.
