# MikMod 3.3.16 – reduzierte Float32-Integration

Basis: UADE_Hippel_ST_Tail_Fix. 14 Codec-Familien, davon acht mit nativer Float32-Ausgabe. Der bestehende Audio- und GUI-Pfad bleibt erhalten; MikMod ist ein zusätzlicher Trackerdecoder und ersetzt keine bisherige Standardzuordnung.

## Umfang

Aus dem gelieferten libmikmod-3.3.16-Archiv: 102 C-Dateien im Original, 37 im eingebauten Kern (20 Loader, beide VC-Mixer, Sequencer, Speicher-/Datei-I/O und Nosound-Treiber). Keine zusätzlichen Geräte-/Plattformtreiber, kein GT2, keine optionalen Modulpacker, keine WAV-Sample-Importfunktionen, keine Fremdbibliothek oder zusätzliche DLL. Original-Lizenztexte, AUTHORS, README und NEWS sind unter `third_party/libmikmod` erhalten. Die C-Dateien werden statisch im bestehenden Hauptprojekt kompiliert.

- Alternative: MOD (inkl. 15-Sample), S3M, XM, IT, STM, MTM, 669; MED (MMD0/MMD1, keine vollständige Synth-Unterstützung) und OKT neben UADE.
- Neu: DSMI AMF, ASYLUM AMF/ASY, DSM, FAR, GDM, IMF, STX, ULT, UMX (eingebettete MOD/S3M/XM/IT), UNI/APUN. Inhaltserkennung durch die Loader, keine Zusicherung für alle Varianten. GT2 ist nicht enthalten.
- RAM-Import, Dateidialog, Drag-and-drop und bestehende ZIP/LHA-Pfade; ZIP mit eingebettetem LHA. Keine neuen Archiv-Ebenen. MikMod belegt einen kompatibilitätsabhängigen vorhandenen Codec-Menüplatz. Standardprioritäten bleiben erhalten.
- Titel, Kanäle, Modulart und Instrument-/Samplenamen über MikMod. Laufzeit über begrenzte Tick-Simulation (100.000 Ticks), bei nicht bestimmbarer Laufzeit Anzeige --:--; kein Seek. Globaler MikMod-Zustand durch Mutex serialisiert.

## Audiopfad

HQ VC2 (lineare Interpolation, 28-Bit-Positionsbruchteile, internes 4x) liefert Float32 vor PCM16-Quantisierung direkt an den gemeinsamen FIR. Rate 32 Bit statt 16 Bit; kritische Multiplikationen/Positionsrechnung erweitert. 88,2–384 kHz am FIR-Eingang, intern 352,8–1536 kHz. Beide Mixer bleiben für die originale Dispatch-Schnittstelle eingebaut. Der interne Mixer bleibt integerbasiert mit bestehender Begrenzung; Float32 ist keine Garantie für 24 effektive Bits oder Clipping-Freiheit. Vier Waveforms über tatsächliche Stimmenbeiträge (Mixer-Stimmen in bis zu vier Gruppen), kein zusätzlicher Decoder. FFT und dessen Farbprofile/Tempo über bisherigen gemeinsamen Ausgabepfad.

Weitere Anpassungen: 669 prüft nur tatsächlich verwendete Tempoeinträge; fehlerhafte Tabellenwerte werden weiterhin abgelehnt. Titel-NUL-Terminierung, ASY-Notengrenzen, Vermeidung problematischer Signed-Shifts/Multiplikationen sowie korrektes Sequencer-Ende ohne Wrap. Details im integrierten Quellcode.

## Prüfung (Linux GCC/G++, kein nativer Windows-Build)

- `tests/mikmod_adapter_regression.cpp`: 144 Kurzrender (12 Dateien × 12 Einstellungen), auch ASan/UBSan mit Leak-Erkennung erfolgreich. MOD/15-Sample MOD, S3M, XM (FT2_four_channels_test), IT, STM, MTM, zwei 669-Varianten, ASY, FAR, ULT. Nicht alle 20 Loader einzeln musikalisch geprüft.
- `tests/mikmod_native_regression.cpp`: sechs Render-Raten, Float32-Werte zwischen PCM16-Stufen, vier aktive Stimmen-Gruppen; mit/ohne Scope bitidentische Audiosamples (IT-Testfixture).
- `tests/mikmod_waveout_regression.cpp`: zwölf Einstellungen bis zum natürlichen Ende (short.asy), vorhandener WaveOut-Code mit simuliertem WinMM; keine reale Audiohardware.
- `tests/mikmod_archive_regression.cpp`: ASY/FAR/ULT bytegenau aus LHA und ZIP mit LHA; bestehende Extra-Tracker-/Nested-Archive-Regressionen erfolgreich. Audio-Info- und Codec-Prioritäts-Tests erfolgreich.
- Bekannte offene XM-Kompatibilität: `examples/test.xm` lädt, bleibt bei 44,1 kHz/2x/PCM16 über die gesamte ca. 8,64 s lange Wiedergabe stumm. Ursache nicht abschließend geklärt. Der andere XM-Test liefert gültiges Audio. OpenMPT bleibt Standard für XM; keine allgemeine XM-Kompatibilitätszusage.
- Noch offen: nativer MSVC Win32/x64-Build, reale GUI- und Audiogerätetests, CPU-Last (besonders HQ 8x), weitere Loader-/Hörtests, systematische Clipping-/Dauerprüfung. Keine umfassende Sicherheitsprüfung.

## Lizenz

Die mitgelieferten LGPL-Texte und individuellen Quellcodehinweise sind zu beachten. Bei Weitergabe eines statisch gelinkten Programms sind insbesondere die einschlägigen Quellcode-, Hinweis- und Relinking-Pflichten zu erfüllen. Dieses Archiv enthält den geänderten Bibliotheksquellcode, aber keine fertig gebauten EXE-/Objektdateien.
