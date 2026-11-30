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


**Retro music and chiptune player for Windows – Amiga, C64, Atari, MSX and PC trackers. 14 replay engines, Float32 audio, SoXR, advanced DSP and customizable FLAT-Glass GUI.**

Amiga · Commodore 64 · Atari ST/STE · Atari 8-bit · MSX · Consoles · PC trackers

![Windows x86 and x64](https://img.shields.io/badge/Windows-x86%20%7C%20x64-0078D4) ![C and C++](https://img.shields.io/badge/Language-C%20%2F%20C%2B%2B-00599C) ![Visual Studio 2022](https://img.shields.io/badge/Visual%20Studio-2022-5C2D91) ![Audio](https://img.shields.io/badge/Audio-Float32-27856B)

![ModS3MPlayer playing Amiga SoundMon music with its spectrum analyzer](docs/screenshots/player.png)

ModS3MPlayer brings 14 replay-engine families together in a lightweight C/C++ application. It combines the character of classic computer music with a shared Float32 audio pipeline, selectable Blackman FIR or SoXR resampling, optional DSP effects and a customizable FLAT-Glass interface.

Unlike a player with a single fixed decoder, ModS3MPlayer lets you select alternative compatible replay engines and compare their playback behavior and sound without converting the original music file.

> **Project status:** Version 1.3.1 — FFT color matrix update. The project is being prepared for an open-source release. Public source and binary distribution remain subject to third-party license and resource clearance. See [License and credits](#license-and-credits).

[Features](#key-features) · [Replay engines](#replay-engines) · [Audio and DSP](#audio-architecture) · [Screenshots](#screenshots) · [Documentation](#documentation) · [Build](#build-from-source)

## Downloads

Portable Windows x64 and x86 packages and an example-song archive are listed under [GitHub Releases](https://github.com/falcon040/ModS3MPlayer/releases). Availability depends on release publication and repository access.

## Key features

- **14 integrated replay-engine families**, including eight native Float32 decoder paths.
- **Selectable replay engines** for compatible tracker modules, C64 SID tunes and other shared formats.
- **High-precision audio:** 44.1/48 kHz stereo output, PCM16 or IEEE Float32 via Windows WaveOut.
- **2×, 4× and 8× oversampling** with Blackman FIR or SoXR 0.1.3; internal render rates up to 384 kHz where supported.
- **DSP suite:** 10-band equalizer, independent preamp, Crystalizer and Bauer BS2B headphone crossfeed.
- **Visualization:** up to four waveform groups or a 28-band logarithmic FFT spectrum with 44 color profiles in an interactive 11 × 4 palette.
- **Eight UI themes**, adjustable transparency and 50%, 70% or 100% window scaling.
- **Portable configuration:** explicitly save and restore audio, DSP and interface preferences beside the executable.
- **Playback convenience:** drag-and-drop, playlists of up to 5,000 tracks, subsongs and detailed metadata where supported.
- **Archive support:** ZIP and supported LHA/LZH entries in memory, including one LHA/LZH nesting level inside ZIP.
- **Native Windows application:** replay libraries are integrated into the solution; no separate codec plug-in DLLs are required.

## Compare replay engines

### Tracker modules

![Four compatible tracker replay engines: NSP MOD, OpenMPT, UADE and MikMod](docs/screenshots/tracker-codec-selection.png)

For compatible MOD files, the player can offer NSP MOD, OpenMPT, UADE and MikMod. The available engines depend on the actual file contents and supported variants. Incompatible options are disabled; the selected engine is highlighted. Switching a replay engine restarts the current track through the existing playback path.

### Commodore 64 SID music

![Four SID replay engines: SidplayFP, Sidplay, reSID and FastSID](docs/screenshots/sid-codec-selection.png)

Four SID replay engines provide different emulation approaches: classic Sidplay, cycle-based reSID, lightweight FastSID and SidplayFP with advanced C64 emulation. Modern RSID and multi-SID files require SidplayFP; not all engines support every SID variant.

## Replay engines

| Engine | Main formats / purpose | Native output |
| --- | --- | --- |
| NSP MOD | MOD, S3M | Float32 |
| OpenMPT 0.8.10 | MOD, S3M, XM, IT, STM, MTM, 669 and additional tracker formats | Float32 |
| UADE 2.13 | Historical Amiga replayers, UAE 68000 and Paula | PCM16 |
| Intern / FC intern | Future Composer, Hippel, TFMX, MCMD, Dynamic Synthesizer | PCM16 |
| Sidplay | Classic PSID and DAT/SID pairs | PCM16 |
| reSID 1.0-pre2 | Cycle-based SID chip emulation | Float32 |
| FastSID | Lightweight VICE SID core | PCM16 |
| SidplayFP 2.16.1 | PSID, RSID, reSIDfp, up to three SID chips | Float32 |
| StSound | YM2–6, YMT1/2, MIX1 | PCM16 |
| AtariAudio 1.31 | SNDH/SND, Atari ST/STE, YM | Float32 |
| Game Music Emu 0.6.5 | AY, GBS, GYM, HES, KSS, NSF/NSFE, SAP, SPC, VGM/VGZ | PCM16 |
| VGM (libvgm) | VGM, VGZ, GYM, S98, DRO | Float32 |
| ASAP 8.0.1 | SAP and native Atari 8-bit / POKEY tracker formats | Float32 |
| MikMod 3.3.16 | PC tracker modules, UMX, UNI, APUN | Float32 |

### Supported music families

| Platform / family | Examples |
| --- | --- |
| Amiga | MOD, MED, OKT, Future Composer, Hippel, TFMX, SoundMon, AHX/THX, SIDMon and more |
| PC trackers | S3M, XM, IT, STM, MTM, 669, AMF, ASY, DSM, FAR, GDM, IMF, STX, ULT, UMX, UNI, APUN |
| Commodore 64 | PSID, RSID, classic DAT/SID pairs |
| Atari ST/STE | SNDH, SND, YM, YMT, MIX1 |
| Atari 8-bit | SAP and native tracker formats |
| MSX and other computers | KSS, AY and supported GME formats |
| Consoles and sound logs | NSF, NSFE, SPC, GBS, HES, GYM, VGM, VGZ, S98, DRO |

UADE recognizes **154 replayer names and 333 distinct filename identifiers** in the documented development snapshot. These identifiers are not 333 independently verified music formats. MikMod includes 20 active loaders; UNI/APUN are exclusive to MikMod in this build. Compatibility depends on the file variant and content detection.

For the complete format matrix, default engine priorities and alternative engines, see the [technical reference manuals](#documentation).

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

The eight native Float32 paths avoid an intermediate PCM16 conversion before shared processing. The six remaining engines deliver PCM16, which is normalized to Float32 before resampling. Float32 samples do not imply 32 bits of linear integer precision or equivalent hardware resolution.

### Resampling and oversampling

| Setting | Blackman taps | Render rate at 44.1 kHz | Render rate at 48 kHz |
| --- | ---: | ---: | ---: |
| 2× Standard | 81 | 88.2 kHz | 96 kHz |
| 4× High | 321 | 176.4 kHz | 192 kHz |
| 8× Ultra | 1281 | 352.8 kHz | 384 kHz |
| UADE Ultra | 641 | 176.4 kHz | 192 kHz |

- **Blackman FIR:** linear-phase downsampling, Float32 samples and Float64 coefficients/accumulation.
- **SoXR 0.1.3:** alternative Float32-input/output resampler using the Float64 CR64 core; selectable 20/24/28/32-bit design precision and linear, intermediate or minimum phase.
- UADE uses effective 4× rendering in its 8× setting with either resampler. The extended 641-tap filter applies to Blackman only.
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
| Playlist counter | Open the playlist window |
| Close button — right click | Minimize while playback continues |

The main progress bar displays playback time; seeking is not implemented.

### Portable configuration and themes

The `Read Config` and `Write Config` buttons use `ModS3MPlayer.conf` in the executable's directory. Loading and saving are explicit operations: configuration is not automatically loaded on startup or saved on exit. Playlists, file paths and playback positions are not saved in this file.

Eight available themes: Flat Glas (default), Arctic Blue, Aqua Mint, Amiga Workbench, Graphite, Champagne, Emerald Glass and Slate Violet. The Amiga Workbench palette is inspired by the classic blue, white, black and orange interface; it is not an exact Workbench reproduction. FFT palettes remain independent.

## Screenshots

Additional views of the actual Windows interface. Images show earlier development snapshots; playback examples are illustrative. Example songs are available separately from GitHub Releases, subject to their own licensing terms.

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

The following 32-page technical reference manuals describe replay engines, format detection, compatibility, the Float32 audio path, visualization, regression results, Blackman/SoXR and the DSP suite:

| Language | PDF |
| --- | --- |
| English | [Codec and Format Overview (PDF)](docs/ModS3MPlayer_Reference_EN.pdf) |
| Deutsch | [Codec- und Formatübersicht (PDF)](docs/ModS3MPlayer_Reference_DE.pdf) |

The PDFs describe the **DSP Suite SoXR Controls Fix** snapshot. The later portable configuration and revised UI themes are documented in the current source tree's [Portable Config update](docs/development/PORTABLE_CONFIG_UPDATE.md) and [Palette revision](docs/development/UI_THEME_PALETTE_REVISION.md). The manuals have not been revised for those subsequent UI changes or the 44-profile FFT palette in version 1.3.1.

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

The original ModS3MPlayer project code is licensed under the **GNU General Public License, version 2 or later (GPL-2.0-or-later)**.

You are free to use, study, modify and redistribute this code in accordance with the terms of the GNU General Public License.

ModS3MPlayer incorporates several third-party replay engines, emulation cores and audio processing libraries. These components retain their respective original licenses, copyright notices and attribution requirements. Distribution of the combined application is subject to all applicable third-party license terms.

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
- libsidplayfp / reSIDfp
- StSound
- AtariAudio / Musashi
- Game Music Emu
- libvgm
- ASAP
- libmikmod
- SoXR
- Audacious Equalizer and Crystalizer
- Bauer Stereophonic-to-Binaural (BS2B)

This project would not have been possible without the work of the original developers and the open-source and retro-computing communities.

All original copyright and license notices remain applicable.

Music files, samples and other media are subject to their respective copyright and licensing terms and are not automatically covered by the software license.

For the complete GPL version 2 license text, see:
https://www.gnu.org/licenses/old-licenses/gpl-2.0.html

---

**Deutsch:** ModS3MPlayer ist ein kompakter nativer Windows-Player für Tracker-Musik, Chiptunes und klassische Computer-Musikformate. Er integriert 14 Replay-Engine-Familien, acht native Float32-Decoder, Blackman/SoXR-Resampling, eine DSP-Suite und acht GUI-Farbprofile. Die vollständige [deutsche technische Dokumentation](docs/ModS3MPlayer_Reference_DE.pdf) beschreibt Formate, Audiotechnik und bekannte Einschränkungen. Die öffentliche Freigabe von Quellcode und EXE steht noch unter dem Vorbehalt der Fremdlizenzprüfung.
