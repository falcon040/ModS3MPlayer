# Intern / FC – detection memory leak fix (2026-11-29)

Base: `ModS3MPlayer_VS2022_DSP_Suite_SoXR_Controls_Fix.zip`.

## Change

In `fc/DecoderProxy.cpp`, `DecoderProxy::maybeOurs()`, release the rejected
HippelDecoder with `delete pd;` before allocating the DNSDecoder. The virtual
Decoder destructor ensures the derived destructor is called. Successful Hippel
recognition still jumps to the common cleanup. Detection order, return values,
format names, mixer, playback, UI, DSP and project configurations are unchanged.
Only one production source line is added. No other suspected leak is addressed.

## Regression

`tests/fc_detection_leak_regression.cpp` exercises the actual bundled decoder
through its public C API; it is a standalone test, not part of the player build.
See the build command in the test and `tests/FC_DETECTION_MEMORY_LEAK_RESULTS.txt`.
GCC C++17, Linux, AddressSanitizer + LeakSanitizer, 35 FC translation units:

* Original: 2,000 rejected probes, 17,408,000 bytes leaked in 4,000 allocations
  (8,704 bytes per rejection on this platform). Exit 23.
* Fixed: same 2,000 rejected probes plus 1,000 successful FC probes and 24 short
  render cases; exit 0, no sanitizer diagnostics.
* PCM fingerprints and nonzero sample counts match the original in all 24 cases
  (four included FC songs, six render rates). The original was also run with
  leak reporting disabled to obtain comparable stdout. This is a fingerprint
  comparison, not an exhaustive test of all Amiga formats.

Native MSVC/Windows build and full-player long-duration RAM testing remain open.
The inherited absent SidplayFP .vcxproj.filters file is unchanged; all four
solution project GUIDs and literal file references checked, all project XML parsed.
