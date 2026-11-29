# UADE Hippel ST: short TFMX rip

Base: ModS3MPlayer_VS2022_FFT_Color_Profiles.zip.

User-provided `astaroth.sog` (12,960 bytes, raw `TFMX`, zero embedded
samples) was rejected by JochenHippel. The existing HST fallback reported
`InitPlayer function returned fail` and `Odd subsongs` but still emitted
changing PCM. At 88,200 Hz, 12 seconds yielded peak 311/32768 (~-40.5 dBFS),
RMS ~184–191 PCM16 units; this explains FFT movement without correct music.
The original HST replayer notes describe historical short rips:
https://raw.githubusercontent.com/dv1/uade/master/amigasrc/players/wanted_team/Jochen_Hippel_ST/EP_JHippelST.readme

Appending one zero byte does not fix initialization; two zero bytes do.
At 44,100 Hz, the repaired input reports subsong range 1–7 and peak 10920
(~-9.5 dBFS) over the measured excerpt. This is not a proof that every
reported subsong contains music. The original missing byte values are unknown.

Changes:
- `src/uade_codec.cpp`: repair only the verified 12,960-byte raw module
  (FNV-1a 64-bit fingerprint e7f18e33af97771b), in RAM, for SOG/SOC/HST
  tags. Select existing HST replayer. No name-specific rule; no general
  padding of damaged modules. All other alias behavior unchanged.
- `third_party/uade/engine/uadeengine.c`: treat the exact explicit HST
  InitPlayer failure message as a decoder error, after draining the IPC
  reply. No amplitude-based rejection; no change to other replayers.
- No changes to gain, FIR, FFT, UI, codec registry, build settings or files.
  The original private music file is not included in this ZIP.

Tests (Linux/GCC, real embedded UADE, mock WaveOut):
- New test `tests/uade_hippel_st_tail_regression.cpp`: original and one-byte
  padded raw input rejected by engine; exact repair guard checked; 12
  configuration cases pass (two rates, three OS settings, two bit depth
  settings; 16-bit cases disk, 32-bit cases renamed RAM member). Captures
  post-FIR Float32 buffers, not final hardware PCM. Three seconds per case.
  Peak ~0.339–0.340. RMS differs across disk/RAM runs; no bit-exact
  equivalence claim, only successful init and active finite audio.
- Existing `uade_oversampling_real_test.cpp`: 12/12 MOD/FC4 cases pass.
- Existing `uade_format_registry_test.cpp`: 333 embedded tags, 4 ZIP
  candidates, pass.
- Logs: `tests/UADE_HIPPEL_ST_TAIL_RESULTS.txt`.

Not tested: full-track listening, all reported subsongs, Windows/MSVC,
actual WaveOut hardware, other historical short HST rips. The repair is
intentionally specific to the verified content. No new music archive data.
