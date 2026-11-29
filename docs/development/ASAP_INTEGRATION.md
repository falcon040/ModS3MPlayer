# ASAP 8.0.1 – Atari 8-bit decoder

Base: ModS3MPlayer_VS2022_Playlist_Previous_Skip_Fix.zip. Adds ASAP without replacing GME, VGM, UADE, OpenMPT or any other decoder. 13 codec families; seven decoder families with direct high-precision Float32 output before the common FIR.

## Integration
- Dynamic menu slot 0: ASAP; slot 3: GME when compatible. ASAP is the automatic choice for successful ASAP content probes. Existing manual preference rules remain. SAP B/C can also be tried with GME; SAP D/S are ASAP formats. No new menu size or control layout.
- Extensions: SAP, CMC, CM3, CMR, CMS, DMC, DLT, MPT, MPD, MD1, MD2, D15, D8, RMT, TMC, TM8, TM2, FC. Atari FC requires signature 26 23 and minimum length 899; Amiga FC remains on its old path. ASAP validates content with its loader. Default subsong and all available durations read from ASAP. Unknown duration is shown as --:--; elapsed time continues. Known duration is used for one playback pass. No new seek UI or external STIL database.
- MD1 uses D15 preferentially, then D8; MD2 uses D8. The companion lookup stays within the same directory and archive container, case-insensitive. Standalone D15/D8 is supported; sample files belonging to a main module are not listed separately on batch imports. Both sample candidates can be kept in RAM for MD1 fallback. ZIP, standalone supported LHA/LZH and ZIP->LHA use the existing limits and extraction; no temp files. Legacy LHA virtual tracks exclude newly handled ASAP entries to avoid duplicates. The existing 5000-entry limit is unchanged.
- Info popup: title, author, date if present, actual format, PAL/NTSC, POKEY count, subsong durations and loop flags. Audio Engine Infos identifies native Float32 and voice groups. Build timestamp, playlist reverse-skip and prior changes preserved.

## Playback-only core
`third_party/asap/asap.c` is the modified generated C from user-supplied ASAP 8.0.1, compiled as C11 in the existing main VS2022 project. `asap.h` is its adapted interface. Original generated source, original Fusion/6502 sources and GPL notice retained in `upstream/` for reference and corresponding source; only the modified C is built. Writer, XEX/FlashPack routines, writer-only resources and WAV-header generation removed from compiled source. No external audio driver, Fusion compiler, assembler, zlib or new runtime DLL required. `asap.c` 236147 bytes; GCC -O2 object 111768 bytes on the test system (not Windows EXE growth).

- Existing nonlinear POKEY DAC table, CPU and peripheral emulation, SINC table and chip clock selection retained. Wider integer sample factor, phase, delta accumulation and block counters; fixed bounded buffers sized for 384 kHz PAL plus tail; memmove for overlapping frame shifts; selected signed-shift and loader bounds corrections.
- DC integrator uses double, with continuous coefficient 264600/(2048*rate), instead of integer division to zero above 264.6 kHz. This deliberately changes DC-filter precision even at lower rates; no claim of bit-identical output to stock ASAP. The pre-rounding accumulator is normalized by 2^26 to Float32 without PCM16 clipping/quantization. Common FIR, FIFO, crossfeed, gain and final output conversion are unchanged. No guarantee of effective 24-bit physical resolution.
- Four scope accumulators per chip tap actual channel delta events using the same SINC interpolation; linear voice visualization is not the nonlinear DAC mix. Corresponding channels averaged for stereo. GTIA/COVOX external audio shares group 4. Separate scope data, reduced by block averaging to output rate, does not change audible mix. Silent voices are not artificially filled; no extra CPU-emulator instances.
- Playback uses the existing output selection (44.1/48 kHz, 2x/4x/8x, PCM16/IEEE Float32). Sample loader accepts RAM companion buffers without filesystem callbacks. Basic malformed file checks added; not a sandbox or comprehensive security audit.

## Tests actually run (Linux/GCC, not MSVC)
- 288 adapter captures: 24 upstream examples x 12 audio settings, about half a second at output rate per case, with mock sink. All produced finite, nonzero float audio and fractional PCM16-scale values after FIR; max observed absolute peak 0.933498. Four independent groups supplied in every case; all four nonzero in 72 captures, at least one active in every capture. Both bit-depth settings use the same float path; actual final conversion checked separately.
- 175 direct decoder cases: default subsongs at five internal rates and all subsongs at 384 kHz, 8192 frames each. One-block scope-enabled output exactly equals split-block scope-disabled output. 163 excerpts showed pre-FIR sub-PCM16 detail (some short startup excerpts silent). All 175 passed ASan/UBSan as well.
- 502 truncated input prefixes from supplied examples exercised under ASan/UBSan. No finding in these cases. Not exhaustive fuzzing.
- 12 RAM tracks from generated standalone LHA and ZIP (nested LHA + direct ZIP members) including MD1/D15, MD2/D8, FC, SAP, rendered through mock sink. Companion bytes, missing companion rejection and FC distinction checked. Old nested archive and extra tracker archive regression passed.
- Existing codec priority, reverse playlist skip, updated audio info model (180 settings +36 SID configurations), 12 shared FIR and 12 real WaveOutSink/mock endpoint configurations passed.
- Native Windows VS2022 build, Windows audio hardware, complete musical listening comparisons, CPU benchmarks, full MPD original fixture (not supplied), exhaustive malformed input/format compatibility, and full licensing review remain pending. No test music is added to the project ZIP; use the examples directory from the user's ASAP archive.

## Reproduce portable tests
From project root, set `EXAMPLES` to unpacked ASAP 8.0.1 examples directory.
```
gcc -std=gnu11 -O2 -c third_party/asap/asap.c -o /tmp/asap.o
g++ -std=c++17 -O2 -Isrc -Itests/mock_winmm tests/asap_adapter_regression.cpp src/asap_codec.cpp /tmp/asap.o -lm -o /tmp/asap_adapter
/tmp/asap_adapter "$EXAMPLES"/*
g++ -std=c++17 -O2 tests/asap_native_regression.cpp /tmp/asap.o -lm -o /tmp/asap_native
/tmp/asap_native "$EXAMPLES"/*
python tests/asap_archive_fixture.py "$EXAMPLES" /tmp/asap.lha /tmp/asap.zip
g++ -std=c++17 -O2 -Isrc -Itests/mock_winmm tests/asap_archive_regression.cpp src/asap_codec.cpp src/zip_memory.cpp src/tfmx_lha.cpp /tmp/asap.o -lm -o /tmp/asap_archive
/tmp/asap_archive "$EXAMPLES" /tmp/asap.lha /tmp/asap.zip
```
For sanitizer tests rebuild the core and test executables with `-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer`; `tests/asap_bad_input_regression.cpp` accepts the same example file list.

## License
ASAP by Piotr Fusik: GPL version 2 or later, see `third_party/asap/COPYING` and `ASAPInfo_CREDITS`. The supplied original source is retained. Distribution of a statically combined application requires checking the licenses of the complete project, GPL obligations, and corresponding source. No claim of completed license clearance.
