# Playlist source persistence (1.4.1)

## Behavior

- A successful new playlist replaces its previous source list. Record only the top-level folders and ZIP files passed to the existing loader that contributed songs; do not infer a folder from an individual song, or persist expanded/nested archive members. Preserve the order of multiple supplied sources. An unsuccessful new load leaves the prior playlist and sources alone.
- Clean window close (button, Alt+F4, Escape) saves those roots in the existing executable-relative `ModS3MPlayer.conf`, using the existing atomic temporary-file replacement. Other previously saved settings are retained; they are still saved explicitly by Write Config. If a config does not exist and there are roots, create it with default preferences. Unchanged roots do not rewrite the file. If the config is invalid or cannot be written, preserve it and warn. Forced termination cannot save.
- At startup, load config and initialize audio as before. Rebuild the playlist from available saved folders/ZIPs with the existing recursive folder/ZIP loader, select the first item, and leave playback stopped. Skip unavailable sources without deleting their saved paths, so removable drives may be retried next time. Explicit command-line input overrides startup restoration.
- Single-song input creates no restorable roots; closing after a successful single-song-only replacement clears previously saved roots. No current track, playback position, individual file list or extracted music is persisted. Manual Read Config restores settings only, not the current playlist.

## File format

The existing `format_version=1` integer keys remain unchanged. Optional consecutive keys represent ordered UTF-8 absolute paths:
```ini
playlist_source_0=folder|D:\Music\Amiga
playlist_source_1=zip|D:\Music\C64%20Collection.zip
```
Spaces are encoded as `%20`, literal percent signs as `%25`. An empty source list has no playlist_source keys. The parser rejects invalid source kinds, indexes, escapes, control characters, duplicates and oversized configurations (32 KiB). Relative or unavailable paths are skipped at restore; a ZIP path must still be a regular .zip file. Existing configs without source keys are fully supported; older builds with the strict integer-only reader cannot interpret new source keys.

## Verification

Extended portable config parser and UI tests cover source round trips including Unicode and escaping, malformed sources, existing configs, successful/failed input replacement, mixed folder/ZIP/single-song inputs, nested archive exclusion, saving roots alone, first-run config creation, old preference retention, missing removable sources, command-line priority, no autoplay, and error-safe writes. The playlist UI harness executes the actual config and top-level loading methods with real temporary paths and stubbed Win32/archive expansion. The existing nested-archive regression independently exercises the real ZIP/LHA expansion. Native Windows compilation and end-to-end close/relaunch on Windows remain outstanding. Version 1.4.1 retained.
