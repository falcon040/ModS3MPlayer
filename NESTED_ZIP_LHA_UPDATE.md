# ZIP mit enthaltenen LHA-/LZH-Archiven

Basis: `ModS3MPlayer_VS2022_XM_Metadata_Fix.zip`.

## Ursache und Änderung

Der ZIP-Dateinamenfilter ließ bisher ausschließlich Musikdateien und Begleitdateien zu. Eingebettete `.lha`-/`.lzh`-Archive wurden vor der Dekompression übersprungen. Der neue portable Helfer `src/archive_playlist.h` akzeptiert diese Archivmitglieder zusätzlich und öffnet sie mit dem bestehenden LHA-Dekompressor vollständig im RAM. Die enthaltenen Musiktitel werden mit ihren ursprünglichen Dateikennungen als normale RAM-Playlist-Einträge übergeben. Das bisherige Codec-Routing und die Metadatenpfade (einschließlich XM) bleiben erhalten. Direkte ZIP-Musikdateien funktionieren weiterhin. TFMX-MDAT/SMPL und klassische SID-Begleitdateien werden nur innerhalb desselben Containers und Verzeichnisses zugeordnet; Begleitdateien werden nicht als Titel eingetragen. Fehlerhafte innere LHA-Archive werden übersprungen, ohne nachfolgende ZIP-Mitglieder zu verlieren.

Die Erweiterung beschränkt sich auf ZIP -> LHA/LZH (eine zusätzliche Archivebene). Keine zusätzliche Bibliothek und keine temporäre Musikdatei. Bestehende LHA-Grenzen: Header-Level 0, LH0/LH4/LH5/LH6/LH7, 8 MiB pro Eintrag, 32 MiB Gesamtentpackung je LHA, 256 LHA-Einträge. ZIP-Grenzen bleiben im bestehenden Entpacker erhalten. Playlist maximal 5000 Titel, 256 MiB gespeicherte RAM-Nutzdaten; zusätzlich begrenztes kumulatives LHA-Entpackbudget von maximal 256 MiB pro ZIP, abhängig von bereits gespeicherten Titeln. Auch fehlgeschlagene Dekodier-/CRC-Versuche verbrauchen dieses Budget. Die Limits sind Nutzdatenlimits, nicht eine harte Obergrenze des gesamten Prozessspeichers. Level 1/2/3, ZIP-in-ZIP und weitere rekursive Archivstufen werden hier nicht neu unterstützt.

## Prüfung

- `python3 tests/nested_archive_fixture.py /tmp/nested_fixture.zip`
- `g++ -std=c++17 -O2 -Wall -Wextra tests/nested_archive_regression.cpp src/zip_memory.cpp src/tfmx_lha.cpp -o /tmp/nested_test && /tmp/nested_test /tmp/nested_fixture.zip tests/fixtures/7rsi_rise_up_15sample.mod`
- Derselbe Test mit AddressSanitizer/UndefinedBehaviorSanitizer (`-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie`). Beide bestanden: ZIP Stored/Deflate, LHA LH0/4/5/6/7, reale MOD-Datei bytegenau, direkte und verschachtelte Musiktitel, gemischte Dateiendungen, Begleitdatei-Isolation, NUL-Annotation, kaputte CRC, Playlist- und Entpackbudget. TFMX-Packfunktion im Test gemockt; Produktionscode verwendet unverändertes `MakeTfmxPak`.
- `g++ -std=c++17 -O2 tests/uade_lha_registry_test.cpp src/tfmx_archive.cpp src/tfmx_lha.cpp -o /tmp/lha_registry_test && /tmp/lha_registry_test`: bestanden (bestehender LHA-Pfad, gemockter nativer Decoder).
- `g++ -std=c++17 -O2 -Isrc tests/playlist_popup_regression.cpp -o /tmp/nested_playlist_reg && /tmp/nested_playlist_reg`: bestanden.
- `g++ -std=c++17 -O2 src/instrument_names.cpp tests/xm_metadata_regression.cpp -o /tmp/nested_xm_metadata && /tmp/nested_xm_metadata /tmp`: bestanden.

Die Tests prüfen den produktiven Importhelfer und die echten Entpacker, nicht den Windows-Player-End-to-End. Kein neuer Windows/MSVC-Build, keine Audioausgabe oder Hörprüfung. Das konkrete problematische Archiv wurde nicht bereitgestellt; dessen Header-Level und Inhalt sind unbekannt. Die komprimierten LHA-Testeinträge sind synthetisch, die MOD-Datei stammt aus den vorhandenen Projektfixtures.

Geändert: `src/main.cpp`, `src/tfmx_lha.cpp`, `src/tfmx_archive.cpp`, `src/ym_codec.cpp` (gemeinsame LHA-Deklaration), `ModS3MPlayer.vcxproj`, `ModS3MPlayer.vcxproj.filters`. Neu: `src/archive_playlist.h`, `src/tfmx_lha.h`, zwei Regressionstestdateien, dieses Dokument. Keine Änderung an Audio-Rendering, Decoderpriorität oder GUI.
