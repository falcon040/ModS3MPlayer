# SID / Frodo 4.5 – Fehlerkorrekturen (2026-12-01)

Basis: ModS3MPlayer_1.3.1_Frodo_SID_Hardened_Complete. Versionsnummer und Projektstruktur bleiben unverändert. Dieses Archiv enthielt bereits erste Schutzmaßnahmen gegen die sechs in `errors.png` gemeldeten Probleme; diese wurden überprüft und ergänzt.

## Änderungen

1. `sid/info_.cpp`: Begrenztes Lesen des DiskObject-Headers, beider optionaler Render-Objekte, Bitmap-Daten und Tooltype-Felder. Disk-Strukturen werden erst nach Größenprüfung in lokale Objekte kopiert. Prüfung auf Nullzeiger und mindestens zwei Bytes für die DAT-Ladeadresse. Größenrechnung für Bitmap-Daten erfolgt mit 64 Bit. Tooltype-Präfixe werden nur bei ausreichender Länge verglichen.
2. `sid/info_.cpp`: Bitmap-Tiefe vor beiden Render-Pfaden auf die acht Bits von PlanePick begrenzt; ausschließlich vorzeichenlose Verschiebungen. `sid/fformat_.cpp`: Zeichen vor toupper als unsigned char behandeln.
3. `sid/samples.cpp`: Register Scale vor der Verschiebung anhand der Bitbreite des Periodentyps prüfen. Zu große Werte ergeben eine Nullperiode und deaktivieren den betroffenen Digi-Kanal; gültige Werte bleiben unverändert.
4. `sid/6581_.cpp`: Fehler/Abbruch unmittelbar vor und nach Render-Aufrufen, nach CPU-Ausführung und an den Digi-Initialisierungsgrenzen prüfen. Interpreter-Rückgabewert auswerten, Replay-Hooks auch bei Fehler paarweise abschließen; bei Fehler keinen weiteren Audioabschnitt erzeugen.
5. `sid/6510_.cpp`, `sid/resid_hooks.h`: Abbruch vor CPU-Initialisierung, vor Opcode-Verarbeitung, nach dem CPU-Zeit-Hook und nach jedem Opcode prüfen, auch beim letzten Opcode. Vorhandenes Budget von 2.000.000 Instruktionen pro Aufruf bleibt erhalten. Abbruch wird dauerhaft im Guard vermerkt. `sid/player.cpp` propagiert INIT- und Scan-Fehler, `src/sid_engine.cpp` erhält dabei die Frodo-spezifische Fehlermeldung. Guard bleibt auf Frodo beschränkt.
6. `src/frodo_backend.cpp`: PCM/Float-Capture-Deskriptoren, Adressarithmetik, Ausrichtung, Stereo-Frame-Grenzen, gemeinsame Sample-Kapazität und Digi-Funktionszeiger prüfen. Abbruch während der Sample-Ausgabe oder CPU-Synthese beachten. Float32-Stereo-Mischung und Frodo-Synthesekern unverändert.

## Tests (Linux)

- `bash tests/run_sid_input_hardening.sh` – Clang, AddressSanitizer und UndefinedBehaviorSanitizer, 86.335 Eingabefälle sowie gültige Fixtures, Capture-Guard und fünf gezielt injizierte CPU-/Scheduler-Abbrüche: bestanden.
- `bash tests/run_frodo_buffer_regression.sh` – Clang, ASan/UBSan, 18 isolierte Puffer-/Guard-Tests mit den echten Projekt-Headern: bestanden.
- `bash tests/run_frodo_regressions.sh` – GCC, 32 Modell-/Takt-/Raten-Kombinationen und 960.000 randomisierte Sample-Schritte; 84 native Stereo-/Capture-/Digi-Fälle; 59 Adapterfälle einschließlich sieben mitgelieferter Musikstücke: bestanden. Adapter verwendet einen WaveOut-Testersatz, keine echte Windows-Audioausgabe.
- `python verify_repaired.py` – Solution-/Projektdateien und referenzierte Dateien: bestanden.

## Grenzen

Kein vollständiger Windows/MSVC-GUI-Build und keine Prüfung einer realen WaveOut-Ausgabe in dieser Linux-Umgebung. Die Tests bestätigen die konkret gemeldeten Schutzpfade, nicht die generelle Abwesenheit weiterer Fehler. Ohne Float-Capture kennt die alte render-Schnittstelle die tatsächliche PCM-Allokationsgröße nicht; sie prüft dann nur Zeiger, Ausrichtung und arithmetische Grenzen. Im regulären Frodo-Playerpfad ist Float-Capture aktiv und die gemeinsame Kapazität wird geprüft. Kein Anspruch auf vollständige Isolation beliebiger SID-Treiber.
