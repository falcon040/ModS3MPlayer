# SC68 hardening and SNDH comparison — Git 1.3.1

Base: `ModS3MPlayer_1.3.1_SC68_Stereo.zip`. No AtariAudio, other decoder, DSP, UI, project/solution or codec-priority changes. SC68 remains a statically integrated Atari-only decoder with BLEP stereo and native Float32 up to 384 kHz.

## Defensive changes

- `file68.c`: validate SNDH TIME/FLAG/name-table bounds, offsets and string terminators; clamp track count before indexing the fixed 63-entry array; do not assert on unknown extension flags. Bound parsed rates (max 10 kHz), frame/time products and aggregate durations, check data lengths, cap recursive compressed container loading at four loader levels, avoid signed shifts in endian reads. Corrupt metadata may be rejected.
- `unice68_unpack.c`: check compressed input/output lengths and bit-reader bounds before dereference; validate literal and backward reference ranges before copying; terminate failed streams, validate completion and picture postprocessing bounds; keep picture accumulators in 16 bits. ICE caller still owns input/output buffers; the existing file loader checks the declared input size against bytes actually read.
- `emu68.c`, `lines/line4.c`, `api68.c`: reject invalid stack state/CPU address modes; retain a finite instruction budget in interrupt and STOP continuation, cap IRQ dispatches per replay pass at 65,536, avoid restarting with a zero (= unlimited) budget, propagate guest faults to the decoder error path; check active disk/track and replay load address.
- `mfpemul.c`, `mw_io.c`, `mwemul.c`: replace guest-triggerable assertions with bounded handling of overdue/wrapped timer counters and invalid Microwire requests. Byte reads retain register readback; unsupported even byte writes ignored. Event-count/pulse-width modes are still not fully implemented.
- `ymemul.c`: reject overflowed/out-of-order/out-of-pass PSG event lists before the renderer uses them; no cleanup assertion on overflow.
- `src/sc68_codec.cpp`: refuse non-finite rendered audio before the common downsampler and scope conversion. Existing error/fallback handling unchanged.
- No global suppression of assertions or compiler warnings. Internal assertions and legacy CPU assumptions remain; these changes do not make SC68 a sandbox or prove freedom from crashes. Malformed files may now be rejected instead of played. No out-of-process worker or OS-level isolation added. Native Visual Studio build not run here.

## Tests performed

Six CMake tests (`smoke`, `high_rates`, `float32`, `mfp_modes`, `stereo`, `hardening`) passed in Linux Debug, Release and Clang AddressSanitizer Debug (leak detection enabled). `hardening` performs 10,000 deterministic malformed ICE probes, 10,000 malformed SNDH tag probes, 10,000 malformed SC68 chunk probes and a synthetic guest infinite-init-loop budget test, as well as an API call without a loaded disk. The malformed input test covers loading, not arbitrary 68000 program execution. No guarantee of complete fuzz coverage.

External `Atari.zip`: 15 ICE-packed SNDH files, 26 subsongs. Both decoders rendered the first 5 seconds at 176400 and 384000 Hz, using native stereo Float32, without player downsampling/DSP. 104/104 renders returned success and finite nonzero output, 96/104 had nonzero side signal; Ninja Remix #3 and Readers Digest #1 start mono in both decoders at both rates. All 52 SC68 output fingerprints (FNV-1a-style rolling hash over float bit patterns) match the exact unmodified Stereo ZIP when built with the same Release configuration. This checks only the tested excerpts, not entire tracks or fidelity to real hardware. No Windows GUI/audio-device test or subjective listening test. Raw peak amplitudes are below 1 in these excerpts. No speed benchmark was made.

CSV: `tests/SC68_ATARI_HARDENED_COMPARE.csv`, `tests/SC68_HARDENING_PCM_REGRESSION.csv`. `engine=s` SC68, `a` AtariAudio; RMS is sqrt(mean((L^2+R^2)/2)), side RMS sqrt(mean(((L-R)/2)^2)), peak max(abs(L),abs(R)); all normalized decoder output, before common DSP. External tunes not redistributed.

Reproduce the portable tests: from project root, `cmake -S third_party/sc68 -B /tmp/sc68-test -DCMAKE_BUILD_TYPE=Debug`, `cmake --build /tmp/sc68-test`, `ctest --test-dir /tmp/sc68-test --output-on-failure`. For the external comparison, Linux shell:

```sh
S=third_party/atariaudio/src
g++ -O2 -std=c++17 -DATARIAUDIO_ENABLE_YM=1 -Ithird_party/sc68/libsc68 -Ithird_party/sc68/file68 tests/sc68_sndh_compare.cpp "$S"/*.cpp "$S"/external/ice_24.cpp "$S"/external/Musashi/*.cpp /tmp/sc68-test/libsc68_minimal.a -lz -lm -o /tmp/sndhcompare
/tmp/sndhcompare s /path/to/Intensity_200hz.sndh 1 176400 5
/tmp/sndhcompare a /path/to/Intensity_200hz.sndh 1 176400 5
```

Subsong 0 prints metadata/track count only. Run each case in a separate process and impose a test timeout when testing untrusted tunes. Linux CMake uses system zlib, Windows embedded integration uses the player's existing gzip adapter.

## Direct comparison of source implementations

| Component | AtariAudio 1.31 (our modified reference path) | SC68 Atari-only (our modified core) |
| --- | --- | --- |
| Language / CPU | C++, Musashi `external/Musashi` | C, independent `emu68`, generated opcode handlers |
| Guest RAM / default SNDH upload | 4 MiB / 0x10002 | 1 MiB default / 0x10000 |
| Music calls | `SndhRenderer.cpp`, `AtariMachine.cpp`, init and +8 play | `api68.c` `run_music_init`, `finish`, +8 play, `emu68_interrupt` |
| Replay clock | fractional host samples per tick; current reference path sample-based timer dispatch | cycles per replay pass; rounded for YM; CPU clock 8,010,612 Hz |
| YM | 2,000,000 Hz, tick at 250 kHz, legacy averaging; optional STF/PWM; experimental cycle path inactive | 2,002,653 Hz default, BLEP bandlimited steps; PULS optional internally |
| MFP | `Mk68901.cpp`, legacy sample timing, atomic IRQ handlers in production | `mfpemul.c`, `mfp_io.c`, bogo-cycle timing and replay-pass IRQ scheduling, not complete event-count/pulse-width model |
| YM stereo | recorded mix table, AB−BC side, DC removal and headroom | independent BLEP side history, AB−BC side with 50% gain; both preserve mid |
| STE DMA / LMC1992 | `SteDac.cpp`, FIFO/HBL approximation, per-channel digital tone shelves, 0.8 headroom | `mwemul.c`, fixed-point DMA address phase and its own LMC gain model |
| Blitter | approximate model in `Blitter.cpp` | no separate blitter plugin in this reduced build |
| ICE | Hans Wessels `ice_24.cpp` | Benjamin Gerard `unice68_unpack.c`, same format/algorithm, distinct code |
| Duration | TIME and FRMS tags and compact SC68-derived hash table | TIME and SC68 frame/timing info, own duration/hardware database, default 180s when no known duration |
| Formats | SNDH and YM family | SNDH and Atari SC68 containers |
| Shared player path | Float32 → Blackman/SoXR → FIFO → stereo/mono + DSP → WaveOut | same |

Both execute the actual music driver rather than decode prerecorded PCM. Shared hardware and common mathematical ideas are not evidence of identical emulator code. Both YM models use 32^3=32768-element non-linear mixing tables. Comparing `ym2149_tables.h` `s_ym2149RecordedMixTable` and `ymout2k9.h` as raw integer arrays gives 1/32768 identical entries (zero; different scales), maxima 32767 and 65535, Pearson correlation 0.99124 in stored order; normalized maximum absolute difference ~0.1173. The tables are not identical or proven interchangeable. The two duration databases share the SC68 hash lineage: 11,064 distinct (hash,subsong) keys in AtariAudio vs 9,706 in SC68; intersection 9,027, identical frame value for 8,236. SC68 includes hardware flags, AtariAudio's compact version does not. This does not justify replacing either table with the other.

Example 5-second raw output at 176400 Hz, peak / RMS / side RMS:

| Tune | AtariAudio | SC68 |
| --- | --- | --- |
| Intensity 200Hz | 0.84565431 / 0.12118619 / 0.08085098 | 0.71012539 / 0.11482175 / 0.04826686 |
| Thunderdome | 0.96669924 / 0.21624435 / 0.14451644 | 0.82583547 / 0.15312828 / 0.06659222 |
| Lethal Xcess STE #1 | 0.08811035 / 0.02135536 / 0.01352473 | 0.33151209 / 0.01518549 / 0.00533620 |

The sample hashes and these values differ. They are not scores of sound quality, hardware accuracy, or perceived loudness. Keep AtariAudio as primary and SC68 as alternative: they provide complementary behavior, especially for timing and chip synthesis. No merging of the two cores recommended solely on the basis of common hardware and metadata.
