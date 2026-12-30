# Automatic startup configuration (1.4.1)

> The subsequent [playlist source persistence update](PLAYLIST_SOURCE_PERSISTENCE.md) adds automatic saving/restoration of folder/ZIP roots only. Other preferences remain manually saved.

Base: 1.4.0 Audio Engine Infos with the FFT long-run cursor fix.

## Behavior
- Use the existing executable-relative `ModS3MPlayer.conf` and version-1 parser. No current-directory lookup, file format change or automatic saving on exit.
- Restore all validated settings before first visible window and before processing a command-line track.
- No configuration file: silently retain defaults. Invalid or unreadable file: warn, retain defaults and do not overwrite or delete the file. Partial valid configuration uses default values for missing keys.
- After the HWND and default layered opacity are established, `InitializeStartup` calls the common `ReadPlayerConfig(true)` path. The saved opacity, scaling, themes, FFT, DSP, codec and other setters are reused; the normal manual audio restart path is suppressed during startup.
- Open the WaveOut device once, using the loaded sample rate/format and rendering preferences. Existing `WM_CREATE` layout and timer setup is unchanged; device opening is moved to the startup initializer. This avoids opening the default endpoint before reopening the configured one.
- Manual config read/write, active playback/paused handling, codec fallback and the FFT long-run fix are retained. Playback state such as playlist, position and current track is not persisted.
- Product version 1.4.1 and Windows file version 1.4.1.0; release notes/changelog updated. The existing 1.4.0 PDF references are unchanged; these notes supersede their manual-only config behavior.

## Verification
- Extended `player_config_ui_regression.py`: startup call order relative to layered opacity, ShowWindow and command-line playback; saved settings active before one endpoint initialization; valid complete/partial, missing and corrupt config; no accidental CWD lookup; failed endpoint; existing manual I/O, busy-state, scaled menu and restart checks.
- Extended `audio_float_waveout_regression.cpp`: directly configuring an unopened production WaveOutSink opens only the requested 48 kHz Float32 endpoint; prior output and format checks retained.
- Existing `player_config_regression.cpp`: round trips and malformed/range cases, unchanged format.
- Native Windows UI/audio and native Visual Studio builds still need verification.
