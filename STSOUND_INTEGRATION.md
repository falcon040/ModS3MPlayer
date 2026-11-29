# StSound / YM2149

Basis: ModS3MPlayer_VS2022_Slider_Menue_Flat_Kompakt.zip. Die neue
Soundchip-Implementierung stammt aus dem bereitgestellten ym2149_player.zip
(ST-Sound, Copyright 1995–1999 Arnaud Carré, GPL-2.0-or-later). Die
Original-Lizenzhinweise stehen in third_party/stsound; COPYING enthält die
GPL v2. Der Linux-Player, das XMMS-Plugin und die Binärdateien wurden nicht
übernommen. Die drei vorhandenen VS2022-Projekte bleiben erhalten.

## Wiedergabe

- YM2, YM3, YM3b, YM5, YM6; YM5/6 mit interleavten oder frameweisen Registern.
- Unkomprimiert und LHA/LH5 Level 0; vorhandene CRC-Prüfung und RAM-Limits.
  ZIP-/LHA-Playlist: erkannte YM-Mitglieder laufen im RAM. Die Dateierkennung
  prüft den Inhalt, damit UADE-YMST nicht mit StSound-YM verwechselt wird.
- Der native Menüplatz heißt bei validem YM-Modul „StSound“. Alle bisherigen
  Codecs, ihre Auswahl und GUI-Geometrie bleiben erhalten. Bei YMST bleibt
  UADE zuständig; kein Ersatz für den bestehenden UADE-Replayer.
- Yamaha-Kanäle A links, B mittig, C rechts; originaler vollständiger Mix als
  Mitte, mit begrenzter Seitendifferenz zur Vermeidung von Clipping.
  Der gemeinsame Stereo/Mono-Regler wirkt wie bei den anderen Codecs.
- 44,1/48 kHz und 2x/4x/8x; gemeinsamer FIR-Downsampler statt des alten
  internen Dreitap-Tiefpasses. DC-Entfernung bleibt erhalten; Zeitfenster
  wird auf die interne Samplerate skaliert. 20 ms Ein-/Ausblendung an den
  natürlichen Titelgrenzen; kein zusätzlicher Leerlauf.
- Drei unabhängige Waveforms aus den berechneten Stimmen, vierte stumm.
- Laufzeit aus Registerframes / Framerate, kein Schätzwert. Die rationale
  Zeitsteuerung vermeidet Drift auch bei nicht ganzzahliger Frameperiode.
- Hauptfenster: Dateigröße · 3 CH · tatsächliche YM-Version. i-Fenster:
  Format, Decoder, Kanalzahl, Takt, Registerrate, Laufzeit und vorhandene
  Titel-/Autor-/Kommentarfelder. Kein neues Popup-Layout.
- YM2-MadMax-DigiDrums sowie YM5/6-DigiDrums und SID-artige Effekte werden
  über den gelieferten Klangkern verarbeitet. Sinus-SID und Sync-Buzzer
  sind in dem gelieferten Klangkern nicht vollständig implementiert; keine
  Zusicherung ihrer korrekten Wiedergabe. YM4 und YMT1/2 wurden später ergänzt (siehe unten). MIX1 wurde mit dem Xenon-2-Fix ergänzt. Der Fortschrittsbalken bleibt wie beim
  bisherigen Hauptfenster eine Anzeige (keine neue Seek-Funktion).
  Loop-Informationen werden eingelesen; Wiedergabe endet am Dateiende,
  Wiederholung wie bisher über den Loop-Knopf des Players.
- Grenzen: max. 32 MiB YM-Eingang, bestehende LHA-Grenzen (8 MiB pro
  Eintrag), max. 128 DigiDrums, 131071 Bytes pro Drum, Chip-Takt 100 kHz
  bis 4 MHz, Registerrate 1–1000 Hz. Kein unbeschränkter Original-Parser.

## Portable Tests

Von der Projektwurzel:

```
g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc \
  tests/ym_playback_regression.cpp src/ym_codec.cpp src/tfmx_lha.cpp \
  src/zip_memory.cpp third_party/stsound/Ym2149Ex.cpp \
  third_party/stsound/digidrum.cpp -o ym_test
./ym_test [weitere YM-Dateien ...]
```

- 144 PCM-Testfälle (18 echte Dateien + 6 synthetische Testfälle, je 6
  Audiokonfigurationen): variable PCM-Samples, Stereo-Differenz, echte
  Scope-Daten, exakte Gesamtframes, Dateipfad/RAM und Abbruch bzw. natürliches
  Ende. ZIP-Filter und RAM-Import separat getestet. Reale Dateien: ROFM2_1.YM
  plus 17 der 19 gelieferten TUNES, jeweils mindestens etwa zwei Sekunden
  bzw. bis zum früheren Ende. Die zwei anderen sind Ace 2 Digital (YMT2)
  und Xenon2_digi (MIX1), beide außerhalb des vereinbarten YM2/3/3b/5/6-Scopes.
- ROFM2_1.YM: LH5, YM2, 27300 Frames bei 50 Hz = 546 Sekunden (9:06).
- AddressSanitizer/UndefinedBehaviorSanitizer: 5 synthetische YM-Dateien,
  ROFM2_1.YM und Rofm_Title.ym, alle 6 Einstellungen, ohne Fehler.
- Codec-Priorität, bestehender LHA-Registry-Test und ZIP-Regressions-Test bestanden.
- MSBuild-Projektdateien statisch geprüft. Kein nativer Windows-/MSVC-Build,
  GUI-Laufzeittest oder Hörvergleich durchgeführt. Die Tests weisen Audio-
  Rendering nach, nicht die vollständige musikalische Korrektheit.

## MIX1 / Xenon 2 Digi-Mix

- Xenon2_digi.ym enthält nach LH5-Dekompression MIX1/LeOnArD!, 12
  Sample-Blöcke mit 7825 Hz, Titel Xenon 2 (intro), Autor Samples by David
  Whittaker, Kommentar Converted by Oedipus. Nominale Laufzeit 26,84575 s.
- MIX1 spielt vorgefertigte 8-Bit-Samples mit blockweiser Wiederholungszahl
  und Wiedergabefrequenz ab. Vorzeichenbehandlung und lineare Interpolation
  nach dem gelieferten StSound-Digi-Mix-Code, gemeinsame FIR-Ausgabe bei
  allen sechs Einstellungen. Mono (beide PCM-Kanäle identisch), eine
  Waveform, Format MIX1, Laufzeit und Metadaten im bestehenden i-Fenster.
- Die Originaldatei enthält einen Block, der drei Bytes über das Ende des
  Samplepuffers hinausreicht. Fehlende Endbytes bis maximal drei werden
  als Stille ausgegeben; größere Überschreitungen sowie abgeschnittene
  Daten, ungültige Blockanzahlen und Nullfrequenzen werden abgelehnt.
  Begrenzung der Gesamtdauer auf 24 Stunden. Keine Änderung an Musikdateien.
- Aktualisierter portabler Regressionstest: 162 Audiokonfigurationen
  erfolgreich (19 reale Dateien, 8 synthetische/Archiv-Tests, je 6).
  Xenon 2 vollständig gerendert, andere reale YM-Dateien jeweils mindestens
  zwei Sekunden bzw. bis zum früheren Ende. Zusätzlich entpacktes Xenon
  bei allen sechs Einstellungen getestet. Kein nativer Windows-Build
  oder Hörvergleich durchgeführt.


## YM-Tracker YMT1/YMT2 und historisches YM4

- YMT1 und YMT2 verwenden den Sample-Tracker aus dem gelieferten StSound
  (Ymload.cpp, YmMusic.cpp). Der neue begrenzte Loader unterstützt bis zu
  acht Stimmen, 255 Sample-Slots, 8-Bit-PCM (signed/unsigned), Note-On,
  Lautstärke, Frequenz, Schleifen und YMT2-Frequenzshift sowie Interleave.
  Sample-Schleifen werden auch bei großen Schritten sicher eingehalten.
  Der Mixer verwendet lineare Interpolation und die tatsächliche Frame-Rate,
  nicht die alte feste 50-Hz-Annahme. YMT2-Sample-Flags werden wie im Original
  eingelesen, aber nicht separat interpretiert. Ein Kanal ist mono; mehrere
  Stimmen werden abwechselnd links/rechts angeordnet, um den normalisierten
  Mono-Mix herum. Bis vier Waveforms; fünf bis acht Stimmen gruppiert.
- Ace 2 Digital.ym aus den gelieferten TUNES: YMT2, LH5, 3 Stimmen,
  24000 Frames / 50 Hz = 480 Sekunden, 7 Samples, Frequenzshift 3.
- YM4 wurde vom Originalautor in dieser StSound-Version ausdrücklich
  entfernt. Neuer Kompatibilitätsloader nach der historischen Beschreibung
  https://github.com/FlorentFlament/ym2149-sndh/blob/master/ym-file-format.txt
  (Abschnitt YM4, nicht der fehlerhaft beschriftete YM5-Abschnitt).
  2 MHz / 50 Hz, 16 Register, Metadaten, DigiDrums, interleaved und
  frameweise Daten, Timer-Synth mit Lautstärke aus Register 5, Timer-Reset.
  Wegen widersprüchlicher Angabe zur Drumanzahl (16/32 Bit) werden beide
  kurzen Header-Layouts mit exakter Streamlänge und End!-Kennung akzeptiert.
  Keine echten historischen YM4- oder YMT1-Testdateien verfügbar.
- Die üblichen .ym-Dateinamen sowie .ym4/.ymt/.ymt1/.ymt2 und entsprechende
  Präfixe werden im gemeinsamen Datei-, ZIP- und LHA-Import erkannt.
  Die Inhaltsprüfung entscheidet über StSound; die UADE-YMST-Unterstützung
  bleibt erhalten. Titel, Autor, Kommentar, tatsächliche Kanalzahl und
  Frame-Rate erscheinen in der bisherigen GUI. Keine Layoutänderung.
- Loop-Positionen werden gelesen, der Titel endet weiterhin nach einem
  Durchlauf; der vorhandene Loop-Knopf bleibt unverändert. Kein neues Seek.
- Test: 288 Audio-Konfigurationen (20 reale Dateien, 28 synthetische
  bzw. Archiv-Fälle, je 6 Kombinationen). Die neuen synthetischen Fälle
  decken YM4-Header und Registerlayouts mit Timer-Effekten, YMT1/2 mit
  1/3/4/8 Stimmen, beiden Layouts, 60 Hz und Sample-Schleifen ab.
  Ace 2 Digital und andere Register-/Tracker-Dateien jeweils mindestens
  rund zwei Sekunden oder bis Dateiende; MIX1 Xenon vollständig.
  ASan/UBSan: 174 Konfigurationen einschließlich Ace 2 Digital, ohne
  gemeldete Speicherfehler. Codec-Priorität, ZIP, UADE-Registry und LHA
  geprüft. Keine vollständige historische YM4-/YMT1-Wiedergabevalidierung,
  kein Windows-MSVC-Build und kein Hörvergleich.
