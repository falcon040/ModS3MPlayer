# Audio-Update: durchgehender 32-Bit-Float-Signalweg

Basis: `ModS3MPlayer_VS2022_StSound_YMT_YM4.zip`. Die bestehenden Decoder,
Formate und Playlist-Funktionen bleiben enthalten. Keine neue Bibliothek.

## Einstellungen

- Standard: 44.100 Hz, 16 Bit PCM, 4x Oversampling / FIR High.
- 44.100 / 48.000 Hz und 16 Bit PCM / 32 Bit IEEE Float frei kombinierbar.
- Beide Bit-Tiefen-Knöpfe sind immer aktiv. Keine Abfrage der vom Gerät
  unterstützten Formate (kein WAVE_FORMAT_QUERY), keine automatische
  Deaktivierung, kein automatischer Wechsel der gewählten Bit-Tiefe.
  Das gewählte Format wird direkt mit waveOutOpen geöffnet. Wenn der Treiber
  es ablehnt, kann der Benutzer wieder 16 Bit wählen; der Fehler wird gemeldet.
- Der Zahnrad-Popup bleibt 420 x 228 logische Pixel groß, die fünf Zeilen
  passen mit 36 Pixel hohen Knöpfen hinein. Keine zusätzlichen FIR-Knöpfe.
- Im vorhandenen i-Fenster wird das tatsächlich geöffnete WaveOut-Format
  angezeigt, nicht eine Aussage über die DAC-Auflösung der Soundkarte.
- Audiopuffer: 4–20 Softwarepakete, Standard 12, Startschwelle 2.
  Sechs Gerätepuffer, maximal 2048 Stereo-Frames je Paket/Block.
  Die maximale Gerätepuffergröße beträgt bei PCM16 8192 Byte, bei Float32
  16384 Byte. Die Framezahl und damit die nominelle Pufferzeit bleiben gleich.
  Einige Decoder liefern wie zuvor kleinere Pakete.

## Signalweg

```
NSP MOD: 32-Bit-Mischakkumulator -> Float32 (direkt, keine PCM16-Zwischenstufe)
OpenMPT: interner 5.27-Mixer bzw. Float-Mixer -> Float32 (direkt)
Andere:  PCM16-Decoder -> normierte Float32-Eingangswerte
                                |
                 Blackman-FIR / integer Decimation
            Float32 Samples, Double-Koeffizienten und Akkumulation
                                |
                          Float32 FIFO
                                |
                 Float32 Stereo-/Mono-Crossfeed
                                |
                    Float32 Lautstärke 0–120 %
                                |
                 Endbegrenzung und Formatkonvertierung
                      /                         \
            16-Bit PCM Integer          32-Bit IEEE Float
                      \                         /
                      WaveOut 44,1 / 48 kHz
```

NSP behält seine bisherige Headroom-/Limiter-Charakteristik. OpenMPTs
interne Filter-/DSP-Einstellungen bleiben unverändert. UADE, alle drei
SID-Backends, interne Amiga-Decoder und StSound liefern weiterhin nativ
PCM16. Die Float-Konvertierung geschieht beim Eintritt in den FIR-Pfad.
Die Scope-Daten bleiben davon getrennt (16 Bit, nur für die Visualisierung).
Der gemeinsame PCM-Pfad vermeidet Zwischenquantisierung und Zwischenclipping.
Die SID-Startblende und YM-Ein-/Ausblendung werden mit Float multipliziert.
Eine 16-Bit-Quantisierung (Rundung und Sättigung) erfolgt erst für PCM16
am Ausgabepuffer. Bei Float32 werden die Samples endlich und auf den
nominalen Bereich [-1,+1] begrenzt. Kein Dithering neu hinzugefügt.
Float32 besitzt etwa 24 Bit Signifikandengenauigkeit, nicht 32 Bit lineare
Integer-Präzision. Die 16-Bit-Ausgabe ist aufgrund der neuen Filter und
Rundung nicht als bitidentisch zur alten Player-Version zu verstehen.

## FIR

| Auswahl | Qualität | Taps | UADE effektiver Faktor / Taps |
|---|---|---:|---|
| 2x | Standard | 81 | 2x / 81 |
| 4x | High | 321 | 4x / 321 |
| 8x | Ultra | 1281 | 4x / 641 |

Die Grenzfrequenz des Blackman-Fenster-Sinc bleibt 19,4 kHz (44,1 kHz)
bzw. 21 kHz (48 kHz). Der Filter wird kontinuierlich über alle Decoderblöcke
geführt. UADE bleibt bei maximal 192 kHz Mixerfrequenz; der 8x-Knopf nutzt
dort trotzdem den längeren Ultra-Filter. Die Kern-Emulation bleibt PCM16.
Ultra benötigt deutlich mehr FIR-Rechenleistung. Der tatsächliche Klang
und die Systemlast unter Windows sind noch zu überprüfen.

## Zusätzliche Korrektur

NSP hatte für das alte 176,4-kHz-Maximum dimensionierte Tick-Puffer.
`MAX_OUTRATE` wurde auf 384000 erhöht, damit auch 32 BPM bei 8x/48 kHz
sicher in den Puffer passen. Das Mixer-/Effektverhalten bleibt ansonsten erhalten.

## Aktuelle Prüfungen (Linux, portable Tests / WinMM-Mocks)

- Alle 65 CPP-Dateien des reduzierten OpenMPT-Projekts mit Clang C++20 kompiliert;
  statische Bibliothek und Linktest erfolgreich.
- 42 echte Tracker-Adapterfälle (MOD, S3M, XM und historische 15-Sample-MODs),
  zusätzlich 18 native OpenMPT-Float-/Scope-Fälle. Sub-PCM16-Detail vor dem FIR
  nachgewiesen; Scope-Abgriff verändert PCM nicht. NSP-Signal unter 1 PCM16-LSB
  und maximaler Tick-Puffer bei 384 kHz/32 BPM geprüft.
- 12 Float-FIR-Konfigurationen: Teilblockkontinuität, identische Normierung von
  PCM16 und Float32, Signal unterhalb PCM16-LSB, Tracker-Paketierung, UADE Ultra.
- 12 WaveOut-Konfigurationen: echtes Float-/PCM16-Paketformat im Mock,
  Formatumschaltung, Crossfeed, Gain, Endbegrenzung, Teilpakete und TIME_BYTES-
  Wiedergabezeit, keine Formatabfrage, manuelle 16-Bit-Rückkehr nach Ablehnung.
- Bisherige FIR-, Audio-Konfigurations-, Lautstärke-, Queue- und Fast-Switch-Tests
  erfolgreich; alle 17 Pufferstufen geprüft.
- 36 SID-Adapterfälle (reSID/FastSID/Sidplay, RAM und Datei), 24 Startblendenfälle.
- 174 YM-Konfigurationen (inkl. ROFM2_1.YM und synthetischer Formatfixtures).
- UADE-Dauer-/Scope-Mock und 12 echte UADE-Fälle (MOD und FC4, beide Frequenzen,
  alle drei Qualitätsstufen), Linux-UADE-Kern erfolgreich kompiliert.
- Future Composer: sechs reale Decoder-/FIR-Konfigurationen und
  C++-Syntaxprüfung des Player-Adapters erfolgreich.
- VS2022-Solution, Hauptprojektverweise, GUIDs, XML, Filterdateien und vorhandene
  Quellcodepfade statisch geprüft. Alle ursprünglichen Archiveinträge erhalten.

Kein nativer Windows-/MSVC-Build, kein reales WaveOut-Gerät, kein Hörtest und
keine Messung der CPU-Last unter Windows. Die Tests prüfen PCM-Daten und
simulierte Treiberschnittstellen, nicht die Hardware-Unterstützung.

Neue portable Regressionstests: `tests/audio_float_fir_regression.cpp`,
`tests/audio_float_waveout_regression.cpp`, `tests/tracker_float_render_regression.cpp`.

```
g++ -std=c++17 -O2 tests/audio_float_fir_regression.cpp -o float_fir
./float_fir
g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc \
  tests/audio_float_waveout_regression.cpp src/audio_waveout.cpp -o float_waveout
./float_waveout
```
