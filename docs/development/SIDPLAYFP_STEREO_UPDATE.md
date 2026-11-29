# SidplayFP single-SID stereo and voice scopes

Base: ModS3MPlayer_VS2022_AtariAudio_Hatari.zip. All legacy codecs, AtariAudio/Hatari features, both 68000 cores, gear geometry and codec priorities, common Float32/FIR/WaveOut configuration and defaults are retained.

## Implementation

- Single-chip PSID and RSID automatically use the new stereo path. One C64 machine and one set of three reSIDfp oscillator/envelope generators are clocked. The unmodified full-chip signal remains the mid reference.
- Two auxiliary analog filter paths consume the already evaluated DAC voltages: voices 1+3 with voice 2 replaced by a quiet voltage, and a quiet-voices baseline. The latter retains common volume-register/external-input response. Both follow the actual SID filter register writes, model, external filter and SINC sampling. Auxiliary normalization does not advance the reference dither sequence. This is a variation of the proposed three-path architecture: the right group is derived as the residual rather than clocked by another independent right-group analog filter. It avoids double-counting common nonlinear/DC/digi contributions.
- At PCM16 output, `leftContribution = leftGroup - quietBaseline`, `side = 2*leftContribution - mid`. Symmetrically limit side to the available signed PCM16 headroom, then output `mid+side` and `mid-side`. At unity library mixer volume their arithmetic mean is exactly the reference PCM16. The existing common Float32 FIR and stereo/mono control are unchanged. Nonlinear interaction and volume-register effects belong to the residual on the right; exact separation of all analog SID/digi techniques is not guaranteed. This is a synthetic stereo presentation of a physically mono chip, not a second SID chip or independent hardware filter for each voice.
- Dual/triple SID use the original upstream chip mixer; no auxiliary paths or DAC scope buffers allocated for these tracks.
- Three actual amplitude-modulated DAC voice signals are captured once per cycle, averaged into chip output sample intervals and then into display-rate intervals. This is a separate scope-only PCM16 path, not the post-filter isolated voice output; the scope averaging does not change speaker audio. Multi-SID retains two mixed-output scopes.
- The audio-info popup distinguishes single-chip voice stereo vs native multi-SID and describes the scope source. The chip count is snapshotted with the running decoder identity. No new GUI controls.
- The legacy PCM mixer now consumes pending samples before executing additional C64 events, avoiding a buffer overflow found at 384 kHz when clients request short blocks repeatedly. Chip buffers also grow before writes using the one-sample-per-cycle upper bound at supported rates. Side and scope buffers move together with PCM leftovers.

## Verification (Linux GCC C++17, optimized)

- Rebuilt all 51 library translation units and the actual player adapter with the mock/capture endpoint.
- `tests/sidfp_voice_stereo_regression.cpp`: 84 direct-chip cases (6581/8580, six internal rates, isolated V1/V2/V3 with and without LP routing, volume-register digi). Exact reference midpoint and PCM range, intended pan using first-difference energy (rejects slow DC startup), real DAC scope isolation. All passed. 8580 digi strength is not asserted because this chip's volume-register digi is inherently weaker.
- `tests/sidfp_stereo_player_regression.cpp`: 30 full C64 cases, all six internal rates, one second per render, with uneven 1009-frame requests. User RSIDs Echoes and Echofied_6581, Commando PSID, synthetic dual/triple fixtures. Exact single-chip midpoint compared against the same library with stereo off; identical multi-SID output with the extension requested/off. All passed. This is not a listening comparison or proof of exact analog separation.
- `tests/sidfp_playback_regression.cpp`: 60 shared FIR/Float32 capture cases (five files, two output rates, two output bits, three OS levels), now checking real stereo difference, scope channel count and energy. All passed.
- `tests/audio_info_model_regression.cpp`: 144 existing configurations and 36 additional SID chip-count combinations passed. The old test logs in this project are historical; the new logs are `tests/SIDPLAYFP_STEREO_*_RESULTS.txt`.
- Native Windows/MSVC build, actual WaveOut, real-time CPU load, long-term playback, listening and reference-hardware comparison are not tested. The initial short-block crash at 384 kHz was reproduced and the final 30 full-player cases pass after the correction; no sanitizer run is claimed. No C64 ROMs included.

## Reproduction

Build the same source list described in `SIDPLAYFP_INTEGRATION.md`. For the new tests use `-DHAVE_CONFIG_H` and include `third_party/sidplayfp/src`, `third_party/sidplayfp/src/builders/residfp-builder`, `third_party/sidplayfp/src/builders/residfp-builder/residfp`, and link the rebuilt static library. Run the direct-chip test without arguments and the full-player test with the same five paths as the adapter test. User RSID files are not redistributed in the ZIP.

## Later update

Single-PSID mono reference now includes virtual PlaySID PCM/Galway contributions, with corresponding right-channel side correction. See `SIDPLAYFP_PLAYSID_DIGI_UPDATE.md`.
