# SidplayFP: classic PlaySID digital sample extension

Base: `ModS3MPlayer_VS2022_AtariAudio_Reference_Fix.zip`. All other codecs, the AtariAudio reference path, both 68k cores, menu and common audio pipeline are unchanged.

## Implementation

`playsid-digi.h` adapts the existing `sid/samples.cpp` virtual PlaySID decoder to instance-local state, with two sample channels, 4-bit PCM, nibble ordering, scaling, repeat address/count, start/stop, and Galway noise on the first channel. RAM reads go through the existing SidplayFP `sidmemory` interface; no duplicate CPU, RAM, SID engine or DLL. A valid command and parameters are required. Invalid periods/scales and out-of-range sample ends are guarded; sample mixing saturates rather than wrapping. The Galway generator is based on the legacy algorithm, not a physical SID noise model. The virtual writes flush preceding chip audio before updating the decoder; actual physical SID bus writes still take place. At the native PCM render rate the virtual contribution is added with the same gain and right-side placement as the legacy reSID adapter (digi * 32 in mid, minus the same value in side). Symmetric side limiting preserves the arithmetic mono reference. The final FIR, stereo/mono slider and WaveOut remain unchanged. Three DAC scopes remain separate from virtual samples, as in the legacy reSID backend.

The new `SidConfig::playSidDigi` switch defaults on and is available for diagnostic comparisons, not an additional GUI control. Only single-chip PSID playback is eligible (including PSID v2 files without the PSID-specific flag, e.g. Afterburner); RSID and native multi-SID mappings are excluded. Classic separate DAT/description pairs still use legacy codecs. Recognition is based on virtual-register writes and validated parameters, not an exhaustive identification of every historical tune; rare PSID files using unused mirrored registers could need the diagnostic switch. Virtual samples are mixed after chip SINC and before shared FIR, not at physical SID DAC level. It is not guaranteed that all historical PlaySID techniques, Galway edge cases, CPU timing, or all tunes sound identical to the legacy decoder.

## Tests performed on Linux

- Full static library rebuilt with GCC C++17. No native MSVC or WaveOut runtime test here.
- Standalone `sidfp_playsid_digi_regression.cpp` passed with ASan/UBSan: nibble order, repeat, both channels, stop, scale/gain, Galway sequence, invalid scale, reset/disable.
- `sidfp_digi_player_regression.cpp`: 36 one-second comparisons across six internal rates, using equal filter noise position and uneven 1009-frame requests. Bad Cat and Afterburner start subsongs: left channel and three scopes identical with extension disabled/enabled, right channel gains virtual samples. Echoes and Echofied_6581 RSIDs and dual/triple synthetic PSIDs: entire PCM and scopes identical. All 36 passed.
- `sidfp_stereo_player_regression.cpp`: 36 comparisons of mono reference and stereo presentation passed in the first build of this change, before adding the diagnostic config switch; unchanged stereo arithmetic. Six files as above.
- Adapter capture test (shared FIR and Float32 handoff): 43 completed cases passed, including all 24 combinations for Bad Cat and Afterburner; the longer run stopped at the execution time limit. Remaining cases not claimed as passed in this revision. The sink is mocked, not a Windows driver.
- These tests establish sample contribution and compatibility of the tested signals, not audible equivalence or absence of clicks. Listening under Windows, all subsongs, extensive Galway tune corpus and CPU load remain unverified.

## Reproduction

Build the source list as in `SIDPLAYFP_INTEGRATION.md`. For the unit test use C++17 and include `third_party/sidplayfp/src` and `third_party/sidplayfp/src/builders/residfp-builder`. For `sidfp_digi_player_regression.cpp`, also include the `residfp` subdirectory and use `-DHAVE_CONFIG_H -include third_party/sidplayfp/src/config.h`, link the rebuilt static library. Supply in order `badcat_i.dat afterbur.dat Echoes.sid Echofied_6581.sid` and the two synthetic multi-SID fixtures. User-provided music files are not bundled. Results are in `tests/SIDPLAYFP_DIGI_*_RESULTS.txt`.
