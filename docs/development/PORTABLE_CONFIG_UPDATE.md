# Portable player configuration (2026-11-29)

> Historical 1.4.0 behavior below: as of 1.4.1, loading is automatic on startup. See [startup config update](STARTUP_CONFIG_UPDATE.md). Manual read/write and the file format are unchanged.

Base: `ModS3MPlayer_VS2022_Intern_FC_Memory_Leak_Fix.zip`.

## Controls

The existing left-click `...` popup retains its 360 x 228 logical size and all
four slider rows. Two flat buttons occupy the unused row below Stereo / Mono:
`Read Config` and `Write Config`. Main window and gear/DSP menus unchanged.
The file `ModS3MPlayer.conf` is created beside the running executable, located
via GetModuleFileNameW, not the current working directory. Read and write are
explicit actions; no automatic loading at launch or saving at exit. If the
executable directory is not writable, the UI reports the error. A same-directory
temporary file is flushed and closed before replacing the configuration. The
previous file is left intact on write/replacement failure. A stale temporary
file with the same process ID may need to be deleted before retrying a save.

## Contents

Version 1, plain ASCII/UTF-8 text, one integer key=value per line; comments
explain enum values and tenths units. The persisted field set is defined
in `src/player_config.h` and includes every user-adjustable audio and DSP
parameter, preferred codec and manual/automatic flag, Atari filter, volume,
opacity, visualization refresh, stereo/mono, FIFO limit, window scale, repeat,
waveform/FFT selection and FFT color profile. The codec preference is retained
even if incompatible with the current song; existing compatibility fallback
still applies. UADE's effective FIR override is derived, not user-configurable.
No playlist/music data, file paths, current subsong, playback position, window
position, popup state or transient playback state is persisted.

The parser accepts LF/CRLF and optional UTF-8 BOM, skips full-line #/; comments,
requires format_version=1, rejects duplicates, unknown keys, malformed numbers,
invalid settings and files over 32 KiB. Missing keys retain current values.
Invalid files never partially apply. Read during a pending stop/switch is
rejected to avoid conflicting asynchronous restarts. Read applies live DSP,
volume, crossfeed, queue, UI and visualization settings through existing setters.
A changed audio configuration uses the existing asynchronous restart path;
a codec-only change uses the existing codec-switch path. If neither changes,
there is no title restart. Paused state is retained by those existing paths.
Windows endpoint errors remain subject to the existing audio error handling.

## Validation

See `tests/config_testlogs/` and the two new standalone tests. Linux GCC C++17:
2,000 randomized complete config round trips, 79 malformed/range rejections
(no partial updates), 10 spectrum profile restores, also ASan/UBSan with leak
checking; 21 scaled menu hit checks and real temporary-file I/O using simulated
Win32 functions, including failed write/replacement, missing/malformed file,
busy state, no duplicate restart and codec-only change. Existing DSP menu test:
123 checks. No native Windows GUI, MSVC build, real audio-device or filesystem
permission test was performed. No new decoder rendering tests were run.
Only main.cpp, spectrum_colors.h, new header and main project include lists
are modified; decoder/DSP and audio sink implementations remain byte-identical.
