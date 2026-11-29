# ASAP: mirrored POKEY tone compatibility

Base: ModS3MPlayer_VS2022_ASAP_Float32_Integration.zip.
The user confirmed the sound of experimental version C is indistinguishable from GME for the problematic excerpt of `1.sap` (sEXTOn Is Come); adding the experimental DC filter (D) brought no audible benefit. This revision preserves the DC filter of the previous Float32 integration.

## Implementation
Only production code changed: `third_party/asap/asap.c`.
The two POKEYs receive adjacent equal sound-register writes in this tune. Small timing differences can affect divider reloads and phase, causing partial cancellation of mirrored pure tones in the player's crossfeed/mono mix. The new rule is a narrowly scoped playback compatibility heuristic, not a verified hardware timing correction.
- Detect non-overlapping pairs of identical values to corresponding D200–D21F registers, in either order, within 16 CPU cycles. Require 32 consecutive complete pairs before any adjustment.
- A nonmatching/unpaired write (including one left pending at CPU frame end) disables the rule for the remainder of that playback instance/song. Nonzero IRQ enable also disables it. Reset all tracking on song restart. No global/static mutable state.
- Only retime the second paired AUDF/AUDC write to the earlier cycle if both register images otherwise match, AUDCTL is zero on both chips, SKCTL is 3 on both, and the target voice is an independent pure tone (or transitions to/from control value zero). The same rule works for all four channel indices. No forced oscillator reset or copied PCM, no retiming noise, volume-only DAC, linked/fast counters, high-pass configurations, STIMER, or IRQ writes. CPU time is unchanged.
- Real independent stereo register sequences keep their original write times. A genuinely stereo tune with an initially fully mirrored section could still be affected during that section; a later independent write cannot undo earlier phase changes. This is not a universal physical POKEY model. A hardware recording is not available. No filename-specific exception.
- Float32, SINC synthesis, nonlinear DAC, current DC coefficient, oversampling, scope extraction, GME, output pipeline and all other codecs unchanged. No GUI or project configuration changes.

## Verification performed (Linux GCC)
- 12 seconds of `1.sap` after the shared FIR: exact sample equality to experimental C at 44.1 kHz / 2x, 4x, 8x. SHA256 in `reference_c.txt`. This compares the raw render before crossfeed/level normalization, not the previously supplied WAV container. The user listening result refers to earlier C, not a fresh Windows listening test.
- 24 original ASAP examples, default subsong, 12 seconds at 176.4 kHz: all native float audio hashes AND scope hashes equal the previous production revision. Initial less-restrictive candidate changed `ultrance.tm8`; the final guard eliminates that difference in this tested interval. The `1.sap` hash changes as expected.
- 300 adapter configurations (24 examples + 1.sap, 12 settings each); all pass, all 288 original configuration audio hashes match the previous integration logs.
- 181 native decoder cases, finite output, block continuity and scope isolation. 12 native cases for 1.sap and ultrance.tm8 under AddressSanitizer/UndefinedBehaviorSanitizer; pass. Internal guard tests across all four channels with ASan/UBSan pass; cover qualification, divergent writes, different voice configuration, mono, noise, volume-only, linked/filter clocks, IRQ, instance isolation and reset.
- The native Windows/MSVC build, actual WaveOut hardware, full-duration listening tests and physical POKEY fidelity remain unverified. The 12-second and short adapter tests do not prove universal compatibility. A broader 12-second full FIR matrix was interrupted for runtime; the completed final 24-title native/Scope comparison replaces it and is not claimed as a full FIR matrix.

## Reproduction
From root, set EXAMPLES to unpacked ASAP 8.0.1 examples and supply the private 1.sap fixture separately.
```
gcc -std=gnu11 -O2 -c third_party/asap/asap.c -o /tmp/asap.o
gcc -std=gnu11 -O2 tests/asap_phase_guard_regression.c -lm -o /tmp/guard
/tmp/guard
g++ -std=c++17 -O2 tests/asap_phase_music_regression.cpp /tmp/asap.o -lm -o /tmp/phase_music
/tmp/phase_music "$EXAMPLES"/* /path/to/1.sap
```
Compare the output with a build of the same test using the preceding ASAP core. Existing adapter and native test commands are in ASAP_INTEGRATION.md. The original ASAP license and source are retained; private music is not copied into the archive.
