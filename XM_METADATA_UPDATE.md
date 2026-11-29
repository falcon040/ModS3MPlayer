# XM-Metadaten im i-Fenster

Basis: `ModS3MPlayer_VS2022_Playlist_FastScroll_BuildInfo.zip`.

## Ursache und Korrektur

- `HasInstrumentMetadata()` ließ `.xm` nicht zu. Der unabhängige Metadatenleser unterstützte zuvor ausschließlich MOD und S3M.
- XM ist nun für den Linksklick auf i freigegeben. Das vorhandene Popup (automatische Breite, Scrollen, tatsächliches Audioausgabeformat) bleibt unverändert.
- XM-Leser: Titel, Tracker, Dateiformatversion, Kanalzahl, Pattern- und Instrumentenzahl, nichtleere Instrumenten- und Samplenamen mit Slotnummern. Leere Namen werden übersprungen; grundlegende Headerinformationen bleiben sichtbar. CP437-Textkonvertierung und Kontrollzeichenfilter wie für MOD/S3M.
- Dateipfad und RAM-/Archivpfad verwenden denselben Parser, unabhängig von Groß-/Kleinschreibung der XM-Endung.
- XM 1.02/1.03: Instrumenten- und Sampleheader vor Patterns/Sampledaten; XM 1.04: Patterns vor Instrumenten, Sampledaten je Instrument. Die Samplegröße ist eine Bytezahl, auch bei 16-Bit-/Stereo-Samples. ModPlug-ADPCM wird beim Überspringen der Daten berücksichtigt. Feste 40-Byte-Sampleheader und die Nullgröße-Kompatibilität des Instrumentenheaders entsprechen dem mitgelieferten OpenMPT-Lader. Der Reader ist kein vollständiger XM-Validator; bei ungültigen oder abgeschnittenen Strukturen bleiben nur bis dahin sicher gelesene Metadaten, bei ungültigem Hauptheader keine Metadaten.
- Kein zweiter OpenMPT-Decoder; keine Audiodaten werden dekodiert oder verändert. Keine Änderungen an Codec-Priorität, FIR, WaveOut, GUI-Geometrie, Buildnummer, Playlist oder anderen Decodern.

## Tests

`g++ -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer src/instrument_names.cpp tests/xm_metadata_regression.cpp -o /tmp/xm_metadata_test && /tmp/xm_metadata_test /tmp`

Ergebnis: XM 1.02/1.03/1.04, Datei und RAM, Endungsvarianten, Instrumente mit/ohne Samples, 16-Bit, Stereo, ADPCM, leere Namen und 3.197 abgeschnittene Dateipräfixe, fehlerhafte Header sowie MOD/S3M-Metadaten erfolgreich. Synthetische Testdateien, keine vom Nutzer bereitgestellte XM-Datei. Linux-Textkonvertierung nutzt vorhandenen portablen ASCII-Fallback; Windows-CP437 und tatsächliche Popup-Bedienung nicht nativ geprüft. Kein neuer Windows/MSVC-Build oder Hörtest.

Geändert: `src/main.cpp`, `src/instrument_names.cpp`, `src/instrument_names.h`. Neu: `tests/xm_metadata_regression.cpp`, dieses Dokument. Keine Projektdateien geändert.
