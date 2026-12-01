# Frodo: Afterburner ring modulation correction

Base: user-supplied ModS3MPlayer_1.3.1_Frodo_SID_Korrigiert_Complete(1).zip.
Input: afterbur(2).dat (PSID v2, Afterburner, Maniacs of Noise, 9 subsongs, default 1). The supplied music file is not added to the archive.

## Cause and change
The noise waveform case masked the voice accumulator to 20 bits each time a random noise value was produced. Its MSB therefore ceased to behave like a 24-bit SID oscillator. Afterburner uses voice 2 as a noise oscillator and as the ring modulation source for voice 3 (triangle/ring/gate, control 0x15, frequency 0xad00). The missing MSB modulation caused a narrow stationary tone at about 2601 Hz. Keep the full 24-bit phase and clock the existing per-instance noise generator at rising edges of accumulator bit 19, including multiple crossings in a sample. This also preserves oscillator wrap for synchronization. No equalizer, notch filter, fade or tune-specific workaround is used. Noise remains an approximate sample-based model, not a cycle-exact SID LFSR.

## Measurement
Linux, real PlaySidMemory adapter with mocked WaveOut; 44.1 kHz output, Blackman, native Float32, default subsong; 927744 output frames (~21.04 s) per render. Median of the peak sinusoidal amplitudes (Hann-corrected, mono average, bins 2598–2604 Hz, eighteen consecutive 1 s windows):

| Engine | OS | dBFS |
|---|---:|---:|
| Original Frodo | 4x | -40.27 |
| reSID reference | 4x | -71.75 |
| Corrected Frodo | 2x | -72.41 |
| Corrected Frodo | 4x | -72.69 |
| Corrected Frodo | 8x | -72.71 |

These are spectral measurements, not a subjective listening test. The noise phase fix intentionally affects other tunes using noise as a modulation source.

## Regression
Added synthetic noise-source ring modulation test to frodo_core_regression.cpp. Both polarities of voice 3 must appear, across all 32 model/clock/rate combinations. Existing runner passed: 960000 randomized synthesis steps, 84 native stereo/capture/digi cases, 59 adapter cases (including 7 example songs). No change to other SID cores, audio/DSP settings, or VS project files.

Reproduce the song measurement from project root on Linux:

```sh
g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isid -DVERSION='"1.0-pre2"' tests/afterburner_probe.cpp src/{sid_engine,resid_backend,fastsid_backend,frodo_backend}.cpp third_party/fastsid/fastsid_core.cpp third_party/frodo/frodo_sid.cpp sid/{6510_,6581_,eeconfig,envelope,fformat_,info_,mixing,mus_,player,pp_,psid_,samples,sid_,sidtune}.cpp third_party/resid/{sid,voice,wave,envelope,filter8580new,dac,extfilt,pot,version}.cc -o /tmp/after_probe
/tmp/after_probe /path/to/afterbur.dat /tmp/after.raw frodo 4
```

Raw output: little-endian interleaved stereo Float32 on x86 Linux. Windows MSVC build and listening tests not performed.
