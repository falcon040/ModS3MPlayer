# Frodo / legacy SID input hardening

Base: ModS3MPlayer_1.3.1_Frodo_SID_Float32_Stereo.zip. Version 1.3.1 retained.

- Bounds-check both Amiga INFO render records, bitmap depths, byte counts, default-tool length and each tooltype. Reject malformed or truncated input before reading it; no undefined bitmap shifts.
- Validate PSID version, header length and payload offset before reading an embedded load address; accept the proper v1/v2 header lengths.
- Bound MUS voice lengths and PETSCII cursor movement, terminate each metadata string.
- Own a bounded NUL-terminated ASCII description in the paired SID parser; bound the shared string helpers.
- Avoid out-of-range pointer arithmetic in smartPtr and use typed array deletion.
- Map invalid PlaySID sample scales to a zero period; apply 16-bit C64 address wrapping to Galway lookups.
- Use signed 16-bit conversion for the old signed panning table, avoiding negative floating-to-unsigned conversion.
- Frodo only: cancellation within the 6510 instruction budget, immediate termination after failed CPU sample generation, render calls and replay blocks and first-block compatibility retries, capture range checks, finite PCM conversion and failure on non-finite mid/side values. Existing SID synthesis cores and normal codec priorities unchanged.

Verification in Linux: `tests/run_sid_input_hardening.sh` (Clang ASan/UBSan, 86,319 iterations covering truncated/mutated INFO, all 65,536 PSID data offsets, truncated MUS and ASCII, and all 256 sample scale values; valid fixtures, capture guard and pre-cancelled CPU/render calls also passed). `tests/run_frodo_regressions.sh`: 32 chip/clock/rate combinations, 960,000 random synthesis steps, 84 native stereo/capture/digi cases, 59 adapter cases including seven historic files and two CPU loop cases, passed. Codec fallback: 229,376 candidate/primary combinations, 22 completion scenarios passed. Solution and project references verified by verify_repaired.py.

Limitations: not a full fuzzing campaign or proof of crash freedom. Native MSVC build and listening tests not run. No EQ/notch or changes to Frodo waveforms/filter coefficients have been applied. Shared loader fixes affect Sidplay, reSID, FastSID and Frodo; cancellation watchdog remains Frodo-only.
