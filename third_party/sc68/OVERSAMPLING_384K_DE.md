# SC68 Atari Only – Renderfrequenz bis 384 kHz

Ausgangsbasis: SC68_Atari_Only_Minimal_Source.zip. Keine Integration in den ModS3MPlayer, keine neuen Replayer oder Bibliotheken. Paula bleibt entfernt, native Ausgabe bleibt Stereo PCM16.

## Umsetzung

- Gemeinsames Samplinglimit in `file68_features.h` und Vorlage: 384000 Hz, historische Grenze 125166 Hz als Umschaltpunkt für den Hochfrequenzpfad. Konfigurationsgrenzen folgen der gemeinsamen Definition.
- BLEP: Die bislang fest reservierten 2048 Frames werden durch eine vom Chip-Takt, der Renderfrequenz und der Länge des Wiedergabeschritts abgeleitete Kapazität ersetzt (mindestens 2048). Oberhalb 125166 Hz exakte rationale Samplephase über Registerereignisse und Blockgrenzen; vorhandene BLEP-Tabelle und Chip-Takte unverändert. Fraktionale Position wird wie bisher auf die 8-Bit-Interpolation der BLEP-Tabelle abgebildet. Der DC-Blocker wird oberhalb des alten Limits mit einer rateabhängigen Double-Rechnung auf die physische Polfrequenz an der alten Obergrenze abgestimmt; die alte Integer-Rechnung bleibt bei niedrigeren Raten bestehen. Dies erhält nicht dieselbe physische DC-Filtergrenze wie beispielsweise die historische 48-kHz-Einstellung, deren Pol bereits frequenzabhängig war.
- PULS: Die Synthese bleibt auf ihrem ursprünglichen Chip/8-Raster (ca. 250,33 kHz), ausgewählte Filter behalten ihren jeweiligen internen Raster und Koeffizienten. Oberhalb 125166 Hz rationale, kontinuierliche lineare Interpolation der intern gefilterten Samples, mit einer Quell-Sample-Verzögerung; kein nachträgliches Hochrechnen eines fertigen 44,1/48-kHz-Streams. Der Arbeitspuffer umfasst native und Ausgabe-Samples; der reine Roh-DAC-Diagnosemodus `dacout` wird bei den höheren Frequenzen ausdrücklich nicht unterstützt. Fünf reguläre PULS-Filter bleiben verfügbar. 8x bedeutet hier nicht achtfache Chip-Taktung oder zusätzliche Quellinformation.
- STE-DMA: Rationale Restphase pro Ausgabeframe über Blockgrenzen; Berechnung des Festkomma-Schritts ohne überlaufenden Zwischenwert auch bei 32-Bit-Zählertypen. DMA-only-Pfad mit fractional frame count pro CPU-Pass (statt immer abzurunden). Die vorhandene Sample-Hold-/LMC-Mischcharakteristik wird nicht neu implementiert. DMA-Neustart und Reset löschen die Restphase. Verwerfen von PCM verwendet bei hohen Raten dieselbe DMA-Zählerlogik.
- Sampleratenwechsel über die öffentliche API während eines aktiven Tracks wird abgewiesen, sofern sich die Rate tatsächlich ändern würde; für den Player beim Wechsel der Audio-Konfiguration den Track stoppen bzw. Instanz neu erzeugen. Das verhindert Weiterverwendung zu kleiner Puffer oder inkompatibler Phasen. Der Host muss die tatsächlich akzeptierte Frequenz (`create.sampling_rate` oder `SC68_GET_SPR`) prüfen.

## Regressionen

CMake Release Linux GCC, Release mit `-DINT68_BITS=32` (32-Bit-interne Typen, kein nativer Windows-/x86-Build), Debug mit AddressSanitizer und Leak-Erkennung: jeweils beide CTest-Tests erfolgreich.

- `tests/smoke.c`: 64 synthetische Kombinationen (SC68 v1/v2, Gzip, SNDH, zwei Engines, acht Raten). Die bisherigen 32 Format-/Engine-/Rate-Kombinationen bei 44100/48000/88200/96000 sind in der PCM-Prüfsumme identisch zum unveränderten Atari-only-Build auf demselben Linux-System. Amiga-Ablehnung und gemischte Container weiter geprüft. Zusätzlich 16 synthetische STE-Track-Durchläufe (DMA-only und PSG+DMA, zwei Engines, vier höhere Raten), tatsächliche Stereo-Daten, exakte Framezahl, Ablehnung von aktivem Rate-Wechsel.
- `tests/high_rates.c`: 30 YM-Konfigurationen (BLEP und fünf reguläre PULS-Filter, fünf Raten inklusive 125167 als Grenztest); Guard-Wörter, erwartete rationale Framezahl, bitgleiche Ergebnisse bei verschiedenen Blockaufteilungen, Tonhöhenmessung (Toleranz 3 Hz zum Sollton ca. 1955,72 Hz). 40 DMA-Konfigurationen (vier Frequenzmodi, Mono/Stereo, fünf Raten); Vergleich Ausgabe/Verwerfen und rationale Zählerfortschritte.
- Statische Linux-Release-Bibliothek: vorher 989068 Byte, jetzt 992380 Byte (+3312 Byte). Kein Rückschluss auf die Windows-EXE-Größe.

Keine realen Tune-Hörtests, kein MSVC-Build, keine Messung der Gesamtplayer-CPU-Last oder Alias-/Frequenzgangmessung. Die alte PCM16-Quantisierung bleibt bestehen; der nachgelagerte gemeinsame Float32-Downsampler im Player ist nicht Bestandteil dieses Pakets. BLEP ist die direkte Hochfrequenz-Synthese, PULS arbeitet auf seinen ursprünglichen internen Rastern. Für die spätere Integration beide Engines und Blackman/SoXR mit echten SNDH-/SC68-Dateien prüfen; bestehende AtariAudio-Priorität unverändert lassen.

## Build

`cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`

`cmake --build build --config Release`

`ctest --test-dir build -C Release --output-on-failure`

Zlib wie im bisherigen Paket erforderlich. Keine zusätzlichen Abhängigkeiten.
