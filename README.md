# ModS3MPlayer

[![Windows Build](https://github.com/falcon040/ModS3MPlayer/actions/workflows/build.yml/badge.svg)](https://github.com/falcon040/ModS3MPlayer/actions/workflows/build.yml)

[![License: GPL v2+](https://img.shields.io/badge/License-GPL_v2%2B-blue.svg)](https://www.gnu.org/licenses/old-licenses/gpl-2.0.html)

<!-- DOWNLOAD BUTTONS -->

[![Release](https://img.shields.io/github/v/release/falcon040/ModS3MPlayer)](https://github.com/falcon040/ModS3MPlayer/releases)
[![Downloads](https://img.shields.io/github/downloads/falcon040/ModS3MPlayer/total)](https://github.com/falcon040/ModS3MPlayer/releases)

[![Download Windows x64](https://img.shields.io/badge/DOWNLOAD-WINDOWS_x64-238636?style=for-the-badge&logo=windows)](https://github.com/falcon040/ModS3MPlayer/releases/latest/download/ModS3MPlayer-Windows-x64.zip)
[![Download Windows x86](https://img.shields.io/badge/DOWNLOAD-WINDOWS_x86-0078D4?style=for-the-badge&logo=windows)](https://github.com/falcon040/ModS3MPlayer/releases/latest/download/ModS3MPlayer-Windows-x86.zip)
[![Example Songs](https://img.shields.io/badge/DOWNLOAD-EXAMPLE_SONGS-8957b5?style=for-the-badge&logo=musicbrainz)](https://github.com/falcon040/ModS3MPlayer/releases/latest/download/ModS3MPlayer-Example-Songs.zip)

**Latest release** | Portable | No installer required

[All releases](https://github.com/falcon040/ModS3MPlayer/releases) |
[SHA256 checksums](https://github.com/falcon040/ModS3MPlayer/releases/latest/download/SHA256SUMS-latest.txt)

Microsoft Visual C++ Runtime (if required):
[x64](https://aka.ms/vc14/vc_redist.x64.exe) |
[x86](https://aka.ms/vc14/vc_redist.x86.exe)

<!-- END DOWNLOAD BUTTONS -->


**Retro music and chiptune player for Windows – Amiga, C64, Atari, MSX and PC trackers. 16 replay engines, Float32 audio, SoXR, advanced DSP and customizable FLAT-Glass GUI.**

Amiga · Commodore 64 · Atari ST/STE · Atari 8-bit · MSX · Consoles · PC trackers

![Windows x86 and x64](https://img.shields.io/badge/Windows-x86%20%7C%20x64-0078D4) ![C and C++](https://img.shields.io/badge/Language-C%20%2F%20C%2B%2B-00599C) ![Visual Studio 2022](https://img.shields.io/badge/Visual%20Studio-2022-5C2D91) ![Audio](https://img.shields.io/badge/Audio-Float32-27856B)

![ModS3MPlayer playing Amiga SoundMon music with its spectrum analyzer](docs/screenshots/player.png)

ModS3MPlayer brings 16 replay-engine families together in a lightweight C/C++ application. It combines the character of classic computer music with a shared Float32 audio pipeline, selectable Blackman FIR or SoXR resampling, optional DSP effects and a customizable FLAT-Glass interface.

Unlike a player with a single fixed decoder, ModS3MPlayer lets you select alternative compatible replay engines and compare their playback behavior and sound without converting the original music file.

> **Project status:** Version 1.4.1 — maintenance release candidate with automatic configuration and playlist-source restoration and the FFT long-run cursor fix. Native Windows release builds, runtime checks and third-party redistribution clearance are required before publication. See [release checklist](docs/releases/RELEASE_CHECKLIST.md) and [License and credits](#license-and-credits).

[Features](#key-features) · [Replay engines](#replay-engines) · [Audio and DSP](#audio-architecture) · [Screenshots](#screenshots) · [Documentation](#documentation) · [Build](#build-from-source)

## Downloads

Portable Windows x64 and x86 packages and, when cleared for redistribution, an example-song archive are listed under [GitHub Releases](https://github.com/falcon040/ModS3MPlayer/releases). Availability depends on release publication and repository access.

## Key features

- **16 integrated replay-engine families**, including eleven native Float32 decoder paths.
- **Selectable replay engines** for compatible tracker modules, C64 SID tunes and other shared formats.
- **Automatic codec fallback:** on decoder failure, try each remaining compatible engine once before advancing; manual preferences remain unchanged. Shared audio output errors stop playback instead.
- **High-precision audio:** 44.1/48 kHz stereo output, PCM16 or IEEE Float32 via Windows WaveOut.
- **2×, 4× and 8× oversampling** with Blackman FIR or SoXR 0.1.3; internal render rates up to 384 kHz where supported.
- **DSP suite:** 10-band equalizer, independent preamp, Crystalizer and Bauer BS2B headphone crossfeed.
- **Visualization:** up to four waveform groups or a 28-band logarithmic FFT spectrum with 44 color profiles in an interactive 11 × 4 palette.
- **Eight UI themes**, adjustable transparency and 50%, 70% or 100% window scaling.
- **Portable configuration:** save audio, DSP and interface preferences beside the executable; restore them automatically at startup or manually; rebuild the last playlist from saved folder/ZIP sources.
- **Playback convenience:** drag-and-drop, playlists of up to 5,000 tracks, subsongs and detailed metadata where supported.
- **Archive support:** ZIP and supported LHA/LZH entries in memory, including one LHA/LZH nesting level inside ZIP.
- **Native Windows application:** replay libraries are integrated into the solution; no separate codec plug-in DLLs are required.

## Compare replay engines

### Tracker modules

![Four compatible tracker replay engines: NSP MOD, OpenMPT, UADE and MikMod](docs/screenshots/tracker-codec-selection.png)

For compatible MOD files, the player can offer NSP MOD, OpenMPT, UADE and MikMod. The available engines depend on the actual file contents and supported variants. Incompatible options are disabled; the selected engine is highlighted. Switching a replay engine restarts the current track through the existing playback path.

### Commodore 64 SID music

![Earlier four-SID-engine screenshot: SidplayFP, Sidplay, reSID and FastSID](docs/screenshots/sid-codec-selection.png)

Five SID replay engines provide different emulation approaches: classic Sidplay, cycle-based reSID, lightweight FastSID, Frodo 4.5 (sample-based with measured Float64 filters), and SidplayFP with advanced C64 emulation. Modern RSID and multi-SID files require SidplayFP; not all engines support every SID variant. Frodo is available for classic PSID v1/v2 and compatible DAT/SID pairs; it reuses the legacy 6510 scheduler. Its stereo mapping places voices 1/3 left and voice 2 right, preserving the original mono path in the stereo mean. See [Frodo integration](docs/development/FRODO_SID_INTEGRATION.md).

## Replay engines

| Engine | Main formats / purpose | Native output |
| --- | --- | --- |
| NSP MOD | MOD, S3M | Float32 |
| OpenMPT 0.8.10 | MOD, S3M, XM, IT, STM, MTM, 669 and additional tracker formats | Float32 |
| UADE 2.13 / 3.05 replayers | Historical Amiga replayers, UAE 68000 and Paula | Float32 |
| Intern / FC intern | Future Composer, Hippel, TFMX, MCMD, Dynamic Synthesizer | PCM16 |
| Sidplay | Classic PSID and DAT/SID pairs | PCM16 |
| reSID 1.0-pre2 | Cycle-based SID chip emulation | Float32 |
| FastSID | Lightweight VICE SID core | PCM16 |
| Frodo 4.5 | Classic PSID / DAT; PAL/NTSC, measured filters, stereo | Float32 |
| SidplayFP 2.16.1 | PSID, RSID, reSIDfp, up to three SID chips | Float32 |
| StSound | YM2–6, YMT1/2, MIX1 | PCM16 |
| AtariAudio 1.31 | SNDH/SND, Atari ST/STE, YM | Float32 |
| Game Music Emu 0.6.5 | AY, GBS, GYM, HES, KSS, NSF/NSFE, SAP, SPC, VGM/VGZ | PCM16 |
| VGM (libvgm) | VGM, VGZ, GYM, S98, DRO | Float32 |
| ASAP 8.0.1 | SAP and native Atari 8-bit / POKEY tracker formats | Float32 |
| MikMod 3.3.16 | PC tracker modules, UMX, UNI, APUN | Float32 |
| SC68 3.0.0a (Atari only) | SC68 v1/v2, SNDH/SND, compatible ICE and gzip files; YM2149 and STE DMA | Float32 |

### Supported music families

| Platform / family | Examples |
| --- | --- |
| Amiga | MOD, MED, OKT, Future Composer, Hippel, TFMX, SoundMon, AHX/THX, SIDMon and more |
| PC trackers | S3M, XM, IT, STM, MTM, 669, AMF, ASY, DSM, FAR, GDM, IMF, STX, ULT, UMX, UNI, APUN |
| Commodore 64 | PSID, RSID, classic DAT/SID pairs |
| Atari ST/STE | SC68, SC68.GZ, SNDH, SND, YM, YMT, MIX1 |
| Atari 8-bit | SAP and native tracker formats |
| MSX and other computers | KSS, AY and supported GME formats |
| Consoles and sound logs | NSF, NSFE, SPC, GBS, HES, GYM, VGM, VGZ, S98, DRO |

UADE recognizes **175 replayer names and 375 distinct filename identifiers** since version 1.4.0. These identifiers are not 375 independently verified music formats. MikMod includes 20 active loaders; UNI/APUN are exclusive to MikMod in this build. Compatibility depends on the file variant and content detection.

For the complete format matrix see the [technical reference manuals](#documentation). SC68 is the default for Atari SC68 containers; AtariAudio retains priority for compatible native SNDH/SND files, with SC68 as an alternative. Pure Amiga SC68 containers are not supported; mixed containers expose only Atari tracks.

## Audio architecture

```text
Replay engine (native Float32 or PCM16)
                  |
                  v
        Float32 normalization
                  |
                  v
       Blackman FIR or SoXR
                  |
                  v
            Float32 FIFO
                  |
                  v
          Stereo / Mono mix
                  |
                  v
      Preamp -> 10-band EQ
                  |
                  v
        Crystalizer -> BS2B
                  |
                  v
      Volume / final limiting
                  |
                  v
        PCM16 or IEEE Float32
                  |
                  v
         Windows WaveOut
                  |
                  +--> FFT spectrum (final output samples)
```

The eleven native Float32 paths avoid an intermediate PCM16 conversion before shared processing. The five remaining engines deliver PCM16, which is normalized to Float32 before resampling. Float32 samples do not imply 32 bits of linear integer precision or equivalent hardware resolution.

### Resampling and oversampling

| Setting | Blackman taps | Render rate at 44.1 kHz | Render rate at 48 kHz |
| --- | ---: | ---: | ---: |
| 2× Standard | 81 | 88.2 kHz | 96 kHz |
| 4× High | 321 | 176.4 kHz | 192 kHz |
| 8× Ultra | 1281 | 352.8 kHz | 384 kHz |

- **Blackman FIR:** linear-phase downsampling, Float32 samples and Float64 coefficients/accumulation.
- **SoXR 0.1.3:** alternative Float32-input/output resampler using the Float64 CR64 core; selectable 20/24/28/32-bit design precision and linear, intermediate or minimum phase.
- SC68 supports all three oversampling settings up to 384 kHz, with BLEP as the default synthesis engine. The player enables synthetic ABC stereo (A left, B center, C right), keeping the original mono mix and native STE DMA stereo. PULS remains internal and retains mono PSG; Paula emulation is excluded.
- UADE 2.13 renders natively in Float32 at all three oversampling settings, including 352.8/384 kHz at 8×. Four Paula scope lanes remain display-only PCM16. The 3.05 replayer library is active on our unchanged 2.13 core. The updated Hippel ST is the sole active ST replayer; all 167 old player resources are preserved in `third_party/uade/Backup/` and are not embedded. See [UADE Float32 / 8× update](docs/development/UADE_FLOAT32_8X_UPDATE.md).
- SoXR design precision is a filter design parameter, not the effective resolution of the audio output. Its buffering adds latency; changing resampler, quality or phase restarts the track.

Default audio settings: **44.1 kHz / PCM16 / 4× High / Blackman**.

### DSP suite

![DSP menu with SoXR, ten-band EQ, preamp, Crystalizer and Bauer BS2B](docs/screenshots/dsp-suite.png)

| Processor | Controls |
| --- | --- |
| 10-band EQ | 31 Hz–16 kHz, ±12 dB per band, On/Off and Flat reset |
| Preamp | −24 to +12 dB, independent of EQ enable state |
| Crystalizer | 0 (Off) to 3.0, in 0.1 steps |
| Bauer BS2B | Headphone crossfeed; 1–15 dB feed, 300–2000 Hz cutoff, three presets |
| Stereo / Mono | Existing adjustable stereo crossfeed, independent of BS2B |

Effects are neutral or disabled by default. The former StereoWidener is no longer part of the current DSP suite. Positive EQ or preamp gain can trigger final limiting; reduce preamp gain if additional headroom is needed. BS2B is headphone crossfeed, not a mono-to-stereo synthesizer.

## Interface and controls

| Control | Action |
| --- | --- |
| Open / drag-and-drop | Load music files and supported archives |
| Gear — left click | Audio format, oversampling and replay-engine selection |
| Gear — right click | Resampler and DSP controls |
| `i` — left click | Track metadata, instruments and sample information where available |
| `i` — right click | Audio Engine Infos |
| `...` — left click | Opacity, waveform speed, audio buffer, stereo/mono and configuration |
| `...` — right click | Select a UI color theme |
| Visualization — left click | Toggle waveform and FFT spectrum views |
| Spectrum — right click | Hold the right mouse button, move to a color in the 11 × 4 palette and release to select; Esc or release outside cancels |
| Double-click free window area | Cycle the 50%, 70% and 100% interface scales |
| Playlist counter | Open the compact right-side playlist (7/9/11 visible rows at 50/70/100%) |
| Close button — right click | Minimize while playback continues |

The main progress bar displays playback time; seeking is not implemented.

### Portable configuration and themes

The `Read Config` and `Write Config` buttons use `ModS3MPlayer.conf` in the executable's directory. Since 1.4.1, the player automatically loads and applies an existing file at startup, before opening audio or playing a command-line track. A missing file leaves the defaults in place without a warning; an invalid or unreadable file produces a warning and leaves the defaults unchanged. Manual loading and saving remain available. On clean exit, the player automatically saves only the current playlist’s original folder and ZIP paths (not individual songs, nested archives, current track or playback position). Next startup rebuilds the playlist from those sources, with playback stopped. An explicit command-line input takes precedence. Missing sources are skipped and retained for a future launch. Other preferences are still saved manually; the exit update preserves previously saved preferences.

Eight available themes: Flat Glas (default), Arctic Blue, Aqua Mint, Amiga Workbench, Graphite, Champagne, Emerald Glass and Slate Violet. The Amiga Workbench palette is inspired by the classic blue, white, black and orange interface; it is not an exact Workbench reproduction. FFT palettes remain independent.

## Screenshots

Additional views of the actual Windows interface. Images show earlier development snapshots; playback examples are illustrative. Example songs may be provided separately from GitHub Releases only after their redistribution rights are confirmed.

| Audio settings | Portable configuration |
| --- | --- |
| ![Output format, oversampling and UADE selection](docs/screenshots/audio-settings.png) | ![Opacity, visualization, buffer, stereo and configuration controls](docs/screenshots/configuration.png) |

### Audio Engine Infos

![Main player and detailed Audio Engine Infos](docs/screenshots/audio-engine-info.png)

### Playlist

![Player with playlist sidebar](docs/screenshots/playlist.png)

### Color themes

![Eight selectable color themes, including Amiga Workbench](docs/screenshots/color-themes.png)

## Documentation

The following 35-page technical reference manuals describe replay engines, format detection, compatibility, the Float32 audio path, visualization, regression results, Blackman/SoXR and the DSP suite:

| Language | PDF |
| --- | --- |
| English | [Codec and Format Overview (PDF)](docs/ModS3MPlayer_Reference_EN.pdf) |
| Deutsch | [Codec- und Formatübersicht (PDF)](docs/ModS3MPlayer_Reference_DE.pdf) |

The manuals cover version 1.4.0, including SC68, Frodo, the UADE 3.05 replayer library on our enhanced 2.13 core, native Float32 / full 8× UADE rendering, automatic codec fallback and 44 FFT colors. For the 1.4.1 startup configuration, playlist restoration and FFT maintenance changes, see [v1.4.1 release notes](docs/releases/v1.4.1.md) and the [changelog](CHANGELOG.md). The PDF manuals and historical test reports are retained from 1.4.0.

Additional development notes in the source tree: [DSP Suite](docs/development/DSP_SUITE_UPDATE.md), [DSP control ranges](docs/development/DSP_CONTROLS_RANGE_UPDATE.md), [Float32 audio](docs/development/AUDIO_FLOAT32_UPDATE.md) and [MikMod integration](docs/development/MIKMOD_INTEGRATION.md). Older StereoWidener notes are historical only.

## Build from source

These instructions describe the development solution. A cleared and complete source tree is required; the entire development archive is not yet approved for public redistribution.

### Requirements

- Visual Studio 2022 with **Desktop development with C++** workload.
- MSVC v143 toolset and Windows 10/11 SDK.
- C++17 for the player and C++20 for OpenMPT.

### Visual Studio

1. Open `ModS3MPlayer.sln` at the project root.
2. Select `Release | x64` or `Release | x86` (Win32 project platform).
3. Select **Build → Rebuild Solution**.
4. Run `build/x64/Release/ModS3MPlayer.exe` or `build/Win32/Release/ModS3MPlayer.exe`.

The solution builds the player, OpenMPT, UADE and SidplayFP projects. Other replay components are compiled into the main project. The dynamic MSVC runtime may require the matching Visual C++ Redistributable on the target system.

Alternatively, from a Visual Studio Developer Command Prompt:

```bat
msbuild ModS3MPlayer.sln /m /p:Configuration=Release /p:Platform=x64
msbuild ModS3MPlayer.sln /m /p:Configuration=Release /p:Platform=x86
```

WSL is suitable for Git management and the portable Linux regression tests. The native Windows player itself is built with MSVC, not with the Linux toolchain.

## Source layout

| Directory | Contents |
| --- | --- |
| `src/` | Windows interface, codec adapters, audio pipeline, DSP, FFT and configuration |
| `include/`, `nsp/`, `fc/`, `sid/` | Legacy replay and support code |
| `third_party/` | Integrated libraries, upstream notices and resources |
| `resources/` | Application resources |
| `tests/` | Regression sources, test generators and historical test results |
| `docs/` | Technical references and screenshots |

## Compatibility and limitations

- ModS3MPlayer is specialized in tracker music and classic computer audio; MP3, FLAC, OGG, AAC and ordinary WAV playback are outside its scope.
- Not every historic module, replayer, chip technique or format variant has been verified. MPTM and GT2 are not enabled. Some COSO titles remain incompatible.
- No C64 ROMs are bundled; some ROM-dependent RSID tunes may not work.
- Archive support is bounded and does not include every LHA/LZH header level or arbitrary nested archives.
- Historical Linux/GCC regression results include simulated WaveOut and GUI tests. They are not a substitute for native Windows/MSVC builds, real audio hardware tests, exhaustive music compatibility or a security audit.

## Issues and contributions

Once the project is publicly released, reproducible reports and contributions are welcome. Include the build identifier, Windows version, selected replay engine, audio settings, file format and steps to reproduce. Link to lawfully available test music rather than uploading copyrighted modules or samples without permission.

## License and credits

The original ModS3MPlayer project code is identified as licensed under the **GNU General Public License, version 2 or later (GPL-2.0-or-later)**.

You are free to use, study, modify and redistribute this code in accordance with the terms of the GNU General Public License.

ModS3MPlayer incorporates several third-party replay engines, emulation cores and audio processing libraries. These components retain their respective original licenses, copyright notices and attribution requirements. The existing [license review draft](docs/license-review-draft.md) still requires confirmation by the relevant rights holders. Distribution of the combined application is subject to all applicable third-party license terms. SC68 introduces GPL-3.0-or-later requirements; any distribution of the combined work must meet compatible terms, and the embedded replayer resource rights still need individual clearance.

The software is provided without warranty, including any implied warranty of merchantability or fitness for a particular purpose.

### Third-party components and acknowledgements

Special thanks to the original authors and contributors of:

- NSPmod
- OpenMPT
- UADE / UAE
- Internal Amiga replay engines
- Sidplay
- reSID
- FastSID / VICE
- Frodo 4.5 SID (Christian Bauer, GPL-2.0-or-later; see third_party/frodo/COPYING)
- libsidplayfp / reSIDfp
- StSound
- AtariAudio / Musashi
- Game Music Emu
- libvgm
- ASAP
- libmikmod
- SoXR
- SC68 (Atari-only derivative; GPL-3.0-or-later; see [COPYING](third_party/sc68/COPYING))
- Audacious Equalizer and Crystalizer
- Bauer Stereophonic-to-Binaural (BS2B)

This project would not have been possible without the work of the original developers and the open-source and retro-computing communities.

All original copyright and license notices remain applicable.

Music files, samples and other media are subject to their respective copyright and licensing terms and are not automatically covered by the software license.

For the complete GPL version 2 license text, see:
https://www.gnu.org/licenses/old-licenses/gpl-2.0.html

---

**Deutsch:** ModS3MPlayer ist ein kompakter nativer Windows-Player für Tracker-Musik, Chiptunes und klassische Computer-Musikformate. Er integriert 16 Replay-Engine-Familien, elf native Float32-Decoder, Blackman/SoXR-Resampling, eine DSP-Suite und acht GUI-Farbprofile. Die vollständige [deutsche technische Dokumentation](docs/ModS3MPlayer_Reference_DE.pdf) beschreibt Formate, Audiotechnik und bekannte Einschränkungen. Version 1.4.1 lädt die gespeicherte Konfiguration beim Start und enthält die FFT-Langzeitkorrektur. Sie ist als Release-Kandidat vorbereitet; die öffentliche Freigabe von Quellcode und EXE steht noch unter dem Vorbehalt der Fremdlizenzprüfung.
