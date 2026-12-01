# SC68: unsupported MFP timer mode assertion

Base: ModS3MPlayer_1.3.1_SC68_MSVC_FD_Fix.zip.

Reported with Intensity_200hz.sndh: `mfpemul.c:360`, assertion
`!"mfp mode not supported"`.

Timer A/B control values 8 (event-count) and 9–15 (pulse-width) are
legitimate hardware modes, but are not implemented by this SC68 core.
The original code already preserved the register value and stopped the
corresponding internal timer in builds with NDEBUG. Remove the single
assertion in that branch so assertion-enabled builds behave identically
in this respect. Existing TRACE68 diagnostics remain. No global NDEBUG
or compiler settings changed. Other timer modes and AtariAudio untouched.

This is not a full implementation of event-count/pulse-width modes. Tunes
that depend on those signals may still sound incorrect or fail to play.
The original Intensity_200hz.sndh file was not supplied, so its musical
compatibility has not been verified. A native MSVC build was not run.

## Tests performed (Linux)

- Original mfpemul.c linked into the new debug regression: reproduces
  assertion at line 360, process abort (exit 134).
- Patched Debug and Release CMake builds: all four CTest tests pass.
- New mfp_modes regression: 16 combinations (A/B × modes 8–15),
  register readback, stopping/resuming delay timer, isolation of C/D.
- Synthetic SNDH init writes every unsupported control mode and resets
  them; float output is nonzero and bit-identical to the control fixture
  at 8 rates (44.1–384 kHz) with BLEP and PULS (16 pairs per build).
- Existing smoke, high_rates and float32 regression tests pass.
