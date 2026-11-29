# SidplayFP 2.16.1 — reduced static integration

Base: ModS3MPlayer_VS2022_Float32_Audio_Info.zip. The supplied libsidplayfp-2.16.1 source archive is the upstream basis. The new static VS2022 v143 project supports Debug/Release Win32/x64, with no new codec DLL. Existing legacy SID, reSID and FastSID source paths remain unchanged.

## Menu and compatibility

- The gear remains 420 × 228 logical pixels; existing audio row (44.1/48 kHz and 16/32 Bit) and oversampling row are unchanged. No new codec slot is added.
- SID tracks reuse the NSP MOD position for SidplayFP. All 13 buttons remain visible; incompatible codec buttons are dimmed and cannot be hit-tested. The legacy SID row always shows Sidplay/reSID/FastSID for SID tracks. For modern RSID/PSID v3/v4 accepted by SidplayFP only that button is enabled. For classic PSID accepted by both parsers, all four SID choices are enabled. For legacy DAT+description pairs only the original three engines are enabled. For non-SID tracks the first codec slot reverts to NSP MOD. No geometry or audio changes.
- Selection is based on a content probe, not solely extension, for SID/DAT on disk or in the existing RAM archive path. Classic SID defaults to Sidplay. Modern SID defaults to SidplayFP; manual preference is retained across temporary format fallback. Existing format-family candidate rules for other codecs are unchanged; detection does not guarantee playback of every individual variant.
- The selected SID metadata supplies title, subsong count, actual PSID/RSID version and number of SID chips; the technical audio info popup includes SidplayFP and its chip resampler.

## Reduced library

Retained: C64 6510/CIA/VIC-II/MMU, PSID/RSID loader, internal playback driver, reSIDfp 6581/8580, multi-SID mixing, metadata and the necessary internal helper code (including the upstream tune parser's MD5 support, not a song-length database). 51 C++ compilation units, statically linked. Removed from this build: separate upstream reSID builder, external SID hardware drivers, STIL/song-length database components, frontends, tests and examples from upstream, and external dependency on libgcrypt. Upstream license notices and driver assembly sources retained.

No C64 ROM images are bundled. RSID BASIC requiring real BASIC/KERNAL ROMs is deliberately not offered as playable; other ROM-dependent RSID tunes may also remain incompatible. This is not a full C64 application emulator. The initial upstream mixer duplicated single-chip mono into stereo. This is superseded by the custom single-SID voice stereo and three DAC scopes documented in `SIDPLAYFP_STEREO_UPDATE.md`. Multi-SID keeps its upstream mixing and two mixed scopes. Legacy three-voice visualization and PlaySID compatibility remain unchanged.

## Audio

SidplayFP/reSIDfp -> PCM16 at 88.2/96, 176.4/192 or 352.8/384 kHz -> normalized Float32 in the shared Blackman FIR -> Float32 FIFO/mixer/gain/clipping -> final 16-bit PCM or 32-bit IEEE float WaveOut. Shared FIR settings remain 81/321/1281 taps, 64-bit coefficients and accumulation. Defaults remain 44.1 kHz, 16 bit, 4x/High. No device capability query or fallback added. Upstream chip-level SINC resampling is separate from the common FIR; the latter's displayed group delay does not include chip resampling delay. Final quantizer dithering remains off (upstream may dither its PCM16). Playback uses the existing SID 300-second fallback without a song-length database.

Upstream changes: portable C++17 config and generated headers, scalar build (no runtime SIMD dispatch); player frequency guard increased to 384000. At 352800/384000 reSIDfp uses its existing single-pass SincResampler directly from the SID clock instead of the two-pass resampler whose intermediate frequency is too low. At <=192000 the upstream two-pass SINC is unchanged. See third_party/sidplayfp/src/player.cpp and src/builders/residfp-builder/residfp/SID.cpp. The upstream defaultFileNameExt array in src/sidplayfp/SidTune.cpp is made file-local to prevent a duplicate external symbol with the legacy SID library. No other emulation algorithms changed.

## Verified here

- Compiled all 51 retained library sources on Linux with g++ C++17, static archive about 874 KiB (not the Windows EXE size).
- Actual playback adapter with capture sink: 60 cases, two seconds each (or the next whole audio block), across 2 output rates, 3 oversampling levels, 2 output bit settings, five files: the two user RSIDs, existing Commando PSID, and self-generated dual/triple SID test fragments. Valid finite nonzero PCM, expected frame count/duration and cancellation. Capture tests validate the Float32 handoff, not Windows driver output or audible fidelity. See tests/SIDPLAYFP_PCM_TEST_RESULTS.txt.
- Joint Linux link test of the legacy SID library and the new static library passed after localizing defaultFileNameExt.
- Existing codec-priority test expanded to verify modern/legacy menu routing and preference restoration. Audio-info model: 120 configurations pass.
- VS project XML and source reference existence verified. Native Windows MSVC build, actual WaveOut playback, real-time CPU performance, GUI rendering and listening comparison not tested here.

## Reproduce the portable capture test

From project root (Linux, bash):

```sh
root=$PWD/third_party/sidplayfp
mkdir -p /tmp/modsidfp-obj
while IFS= read -r file; do
  g++ -std=c++17 -O2 -DHAVE_CONFIG_H -I"$root/src" -I"$root/src/sidtune" -I"$root/src/builders/residfp-builder" -I"$root/src/builders/residfp-builder/residfp" -c "$root/$file" -o "/tmp/modsidfp-obj/${file//\//_}.o" || exit 1
done < "$root/sources.txt"
ar rcs /tmp/modsidfp-obj/libsidplayfp.a /tmp/modsidfp-obj/*.o
g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc -I"$root/src" -I"$root/src/builders/residfp-builder" tests/sidfp_playback_regression.cpp src/sidfp_backend.cpp /tmp/modsidfp-obj/libsidplayfp.a -o /tmp/sidfp-test
/tmp/sidfp-test /path/to/Echoes.sid /path/to/Echofied_6581.sid examples/Commando.sid tests/fixtures/sidfp_psid3_dual.sid tests/fixtures/sidfp_psid4_triple.sid
```

The user-provided RSID files are not copied into the project ZIP. The two synthetic multi-SID fixtures are included. GPL license text in third_party/sidplayfp/COPYING and reSIDfp COPYING must be observed when distributing a statically linked application.

## Later update

The single-PSID virtual PlaySID digi extension is documented in `SIDPLAYFP_PLAYSID_DIGI_UPDATE.md`. This supersedes the earlier absence of virtual sample decoding in SidplayFP.
