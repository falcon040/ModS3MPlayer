# XM support and OpenMPT/S3M waveform visualization adjustment

## XM playback

The reduced OpenMPT library now has exactly the format loaders `Load_mod.cpp`,
`Load_stk.cpp` (legacy 15-sample MOD), `Load_s3m.cpp`, and `Load_xm.cpp`.
XM files are routed directly through OpenMPT, independently of the NSP/OpenMPT
selection for MOD and S3M. Regular FastTracker II PCM XM samples are supported;
OXM/Ogg-based samples are intentionally not included.
XM works with drag-and-drop, folder scanning, and ZIP extraction in memory.
Existing GUI size, controls, WaveOut, and oversampling choices are preserved.

## S3M waveform level (OpenMPT only)

OpenMPT captured the first four physical channel indices. In S3M these may
include disabled channels, because the format has up to 32 physical slots. The
visualization now maps the first four **enabled** S3M slots to the four display
lanes. Unused lanes are silent. MOD and XM keep their previous 0..3 mapping.

In addition, a visualization-only per-channel gain stage in
`src/openmpt_s3m_scope_gain.h` boosts quiet S3M waveform signals. Gain is
smoothly increased up to 4x, reduced immediately when peaks appear, and never
applied to the audible stereo PCM. Zero input stays zero. The NSP, MOD, and XM
visualizations are untouched.

## Validation

- The native OpenMPT library was linked after updating the changed mixer files.
- FastTracker II four-channel PCM XM: audible signal at all six internal rates.
- S3M with one physically enabled channel 7: scope lane 1 receives signal,
  the other three lanes remain silent, and stereo PCM matches bit-for-bit.
- Existing MOD/M15/S3M scope comparison: stereo PCM unchanged when scope capture
  is enabled, at all six internal rates.
- Separate scope-gain test: quiet signals amplified, loud signals unchanged,
  silence unchanged.
- XM-in-ZIP test: passed with in-memory extraction and playback.
- The project and all relative `.vcxproj` file references were checked.

A full Windows GUI build with MSVC and a visual comparison of the waveforms
have **not** been performed here. The screenshot-level amplitude is subjective,
and actual S3M songs may contain fewer than four active tracker voices.
