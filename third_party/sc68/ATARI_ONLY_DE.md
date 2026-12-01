# SC68 – Atari-only Minimal Source

Abgeleitet aus dem gelieferten `sc68-master(1).zip` (SC68 3.0.0a, Quellstand 2016). Dies ist eine eigenständige vorbereitete Bibliothek, noch keine Integration in ModS3MPlayer.

## Build

- Statische C-Bibliothek `sc68_minimal` mit CMake, zlib (statisch bevorzugt) und unter Unix libm. Keine Plugin-SDKs, keine cURL-/libao-Abhängigkeit, keine Paula-Emulation.
- `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`
- `cmake --build build --config Release`
- `ctest --test-dir build -C Release --output-on-failure`
- Für Visual Studio 2022: `cmake -S . -B build-vs -G "Visual Studio 17 2022" -A x64` (installierte, passende statische zlib bereitstellen). Win32 analog. MSVC wurde hier nicht ausgeführt; mögliche Portierungsarbeit bleibt offen.
- Generierte 68000-Instruktionsquellen und TOS-Trap-Header liegen bei; keine Assembler-/Codegenerierung im normalen Build. Der mitgelieferte Assembler, Generator, verbliebene Original-Replayerquellen und Lizenzhinweise dienen der Nachvollziehbarkeit und werden nicht in die Bibliothek eingebaut. Keine vorkompilierten Bibliotheken enthalten.

## Änderungen

- `paula_io.c/.h` und `paulaemul.c/.h` entfernt, Initialisierung, Hardware-Plug-in, PCM-Mix und Amiga-Blend-Konfiguration entfernt. Hardware-Kennungen im Containerparser/öffentlichen Metadaten bleiben bewusst bestehen, um Amiga-Tracks zu erkennen und abzulehnen.
- 13 Amiga-bezogene eingebettete Replayer entfernt: chipmon2, deltamusic1, deltamusic2, dmu, dwaga, fc13_14, fred, jamcrackerpro, protracker, puma, sidmon1, sidmon2, soundfx. Verbliebene 44 Ressourcen byteidentisch zum Ausgangsarchiv; 117175 statt 135502 komprimierte Bytes. Nicht eingebettete Deli-Wrapper, eindeutig Amiga-bezogene zusätzliche Ressourcen und doppelte eingebettete Binärkopien entfernt. Die 31 übrigen optionalen Replay-Binärdateien sind nicht Bestandteil des statischen Builds. Unklar zuordenbare Ressourcen bleiben vorsorglich erhalten; keine vollständige musikalische Klassifikation aller historischen Wrapper.
- Atari-TFMX (tfmx, tfmx_st), COSO und ninjatfmx ausdrücklich erhalten, da die Atari-Versionen nicht mit Amiga-Versionen gleichgesetzt werden dürfen.
- M68000, MFP, Shifter, YM2149 BLEP/PULS, STE DMA/MicroWire, aSIDifier, TOS-Traps, Zeit-/Hardware-Datenbank, SC68 v1/v2, SNDH, ICE- und Gzip-Loader erhalten. Die YM-Dump-Diagnoseengine wurde entfernt; beide Audio-Synthese-Engines bleiben unverändert. cURL/libao durch die bereits vorhandenen deaktivierten Stubs ersetzt. Dateizugriff und RAM-API bleiben verfügbar.
- Reine Paula-Container werden beim Öffnen abgelehnt. Bei gemischten SC68-Containern wählt der Default-Start den ersten Atari-Track, falls der ursprüngliche Default ein Paula-Track ist. Explizite Wahl eines Paula-Tracks wird abgelehnt; automatischer Wechsel überspringt Paula-Tracks. Originale Subsong-Nummern und Metadaten bleiben bestehen. Fehlerpfad beim Laden korrigiert, damit bei Ablehnung kein dangling disk und keine doppelte Freigabe auftreten.
- Optional ausgelagerte Atari-Replayer können bei Bedarf über `rsc68_set_share()` auf `file68/data68` gefunden werden; noch nicht alle in RAM-ROM eingebettet. Für spätere Integration ohne externe Replay-Dateien sind Bedarf und Lizenz dieser zusätzlichen Ressourcen zu klären. Der Player selbst bleibt unverändert.

## Vergleich UADE

Vergleich der 95 originalen SC68-`.bin`-Replayer mit 167 unterschiedlichen SHA-256-Werten aus `third_party/uade/resources/players/` des Codec_Fallback-ZIPs: keine byteidentischen Treffer. Unterschiedliche Wrapper-/Eintrittsschnittstellen (SC68 gegen UADE/EaglePlayer). Formatüberschneidungen sind belegt z.B. bei DeltaMusic, Future Composer, Fred, JamCracker, PumaTracker, SIDMon, Sound-FX, DavidWhittaker; MOD wird bereits von den vorhandenen Player-Engines unterstützt. ChipMon2 ist in der UADE-Registry nicht ausdrücklich unter diesem Namen aufgeführt, daher keine pauschale Garantie für dessen Originaldateien. Ein Amiga-SC68-Container ist kein natives Amiga-Modul und wird nicht automatisch von UADE geladen. Eine spätere Extraktion/Weiterleitung wäre eine separate Erweiterung.

## Tests

Linux Release-Build und CTest bestanden. Synthetische YM-Ton-Testdaten: SC68 v1, v2, Gzip, SNDH bei 44100/48000/88200/96000 Hz, je BLEP und PULS. Nichtnull-PCM; FNV-artige 64-Bit-Prüfsummen für alle 32 Format-/Rate-/Engine-Kombinationen identisch zum Vergleichsbuild mit originalem SC68-API-, Paula- und Replay-Code (gleiche Build-Portierungsanpassungen). Reine Amiga-Container, fehlerfreie Besitzverwaltung beim Ablehnen sowie gemischte Container mit expliziter Ablehnung und automatischem Überspringen geprüft. 44 verbleibende ROM-Blöcke auf Bytegleichheit und Gzip-Dekompression geprüft. Keine echten Musik-Hörtests, keine umfassende STE-DMA-/ICE-Regression, kein MSVC-Build. Die Quelle allein belegt keine vollständige Kompatibilität aller historischen Tunes. Historischer Stand vor dem Oversampling-Update: native PCM16-Ausgabe; Samplinggrenzen siehe jetzt OVERSAMPLING_384K_DE.md.

Linux Release .a: Vergleichsbuild 1026698 Bytes, Atari-only 989068 Bytes (ohne verlinktes zlib; Objektarchiv, nicht Windows-EXE-Größe). Die starke ZIP-Ersparnis kommt hauptsächlich vom Ausschluss unbenötigter SDKs, Plugins, Tools und Binärduplikate.

## Lizenz

GPL v3 oder neuer gemäß den ursprünglichen SC68-Quellen; alle vorhandenen relevanten Lizenzhinweise wurden beibehalten. Die ursprüngliche README der Replay-Binärdateien weist auf nicht vollständig geklärte individuelle Urheberrechte hin. Vor Weitergabe eines statisch verbundenen Players sind die Lizenzkompatibilität und Rechte an Replayer-Binärressourcen zu prüfen.
