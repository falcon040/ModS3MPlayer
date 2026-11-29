# FastSID integration

Base: ModS3MPlayer_VS2022_reSID_Startknacken_Fix.zip. FastSID is an additional
SID-only codec, not a replacement for Sidplay or reSID. Sidplay remains the
automatic default; explicit FastSID selection persists across compatible titles.
The gear popup retains its original dimensions with three buttons in each of
the two codec rows: NSP MOD / OpenMPT / UADE; Sidplay (Intern for non-SID) /
reSID / FastSID.

The supplied VICE FastSID synthesis source and waveform tables are adapted to
standalone C++17 in third_party/fastsid. Copyright notices and GPL v2 license
are retained. The VICE resource, snapshot, mixer and hardware interfaces are
not needed. There is one FastSID instance per playback worker; the lookup
storage is thread-local. The existing approximate MOS6510 replay scheduler
supplies ordered SID accesses and sample timing, not a full C64 emulator.
FastSID supports both chip models using the supplied waveform tables, with the
upstream approximate per-voice filters. It renders at the selected internal
2x/4x/8x sample rate and uses the existing FIR downsampler. There is no claim
of exact analog chip accuracy or measured CPU advantage.

The stereo path removes the DC offset of each voice (20 Hz DC blocker),
routes 1/3 left, 2 and PlaySID samples right, and limits the difference signal
symmetrically to prevent clipping of the stereo side. The common stereo/mono
slider applies unchanged. Scope taps use the three independent voice signals;
the fourth scope is silent. The 20 ms output fade also applies to FastSID.
The shared SID reset already restores $D418 and the RAM-under-ROM retry;
PlaySID samples use the existing sample decoder. No changes to old chip cores.

## Tests executed (Linux / simulated WaveOut)

- FastSID adapter: 18 cases (6 settings x disk, paired RAM, Sidplay return).
- FastSID playback: 36 model/title/settings cases, scope on/off PCM comparison;
  includes Commando, Lightforce, Wizball, PSID DAT and paired legacy DAT.
- FastSID stereo: 12 isolated voice/filter/model cases.
- Six synthetic PlaySID digi tests; 54 Afterburner subsong/settings cases
  (approximately one second per case), digi detected in subsong 1.
- 138 Rambo subsong/settings cases (approximately one second per case).
- All 38 PSID files in the supplied sound.SID.zip: default subsong, approximately
  one second at 176400 Hz, nonconstant PCM. This is not a full listening test.
- Existing reSID adapter: 18 cases; existing reSID start-fade/Sidplay PCM
  regression: 24 cases. Codec preference regression passed.
- Visual Studio XML, project GUID references, source entries and ZIP checked.

Native MSVC build, Windows audio output, GUI appearance, CPU performance and
complete listening tests have not been verified.
