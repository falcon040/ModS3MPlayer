# UADE-Integration und automatische Codec-Priorität

Dieses vollständige VS2022-Projekt basiert auf dem bisherigen ModS3MPlayer
mit vier Wave-Balken, XM, NSP, SID/DAT, interner Amiga-Wiedergabe, Glas-GUI,
Audiopuffer-Regler und `/O1`-Größenoptimierung. Die vom Nutzer bereitgestellte
**UADE Engine 2.13 Windows-Portierung Fix05** wurde als drittes statisches
Projekt `uadeengine` hinzugefügt. Im normalen Programm ist keine zweite
Audiohardware-Ausgabe und keine zusätzliche UADE-EXE erforderlich.

## Automatische Decoderwahl (für jeden neuen Playlist-Titel)

Priorität: **NSP MOD → reduziertes OpenMPT → interne FC-/Amiga-Engine → UADE**.
Eine manuelle Wahl bleibt während der laufenden Player-Sitzung auch beim
Titelwechsel erhalten, sofern der gewählte Decoder den jeweiligen Dateityp
unterstützt. Bei inkompatiblen Titeln gilt vorübergehend die automatische
Priorität, ohne die manuelle Wahl zu verwerfen. Ein Wechsel im Zahnrad-Menü
startet einen laufenden Titel wie bisher mit dem gewählten Decoder neu.
Das Zahnrad-Menü zeigt nur die beschrifteten Knöpfe, ohne Abschnittsüberschriften;
die Knöpfe sind bei unveränderter Popup-Größe nun 44 statt 30 Pixel hoch.

| Datei | Aktivierte Codec-Knöpfe | Automatischer Decoder |
|---|---|---|
| MOD | NSP MOD, OpenMPT, UADE | NSP MOD |
| S3M | NSP MOD, OpenMPT | NSP MOD |
| XM | OpenMPT | OpenMPT |
| FC/FC3/FC4/FC13/FC14 | FC intern, UADE | FC intern |
| Hippel/SMOD/DNS und andere erkannte Amiga-Typen | Intern, UADE, soweit vom Dateityp unterstützt | Intern |
| TFMX/MDAT-SMPL | Intern, UADE, soweit unterstützt | Intern |
| SID/DAT | Intern (SID) | Intern |

Die vier Knopfpositionen sind `NSP MOD`, `OpenMPT`, `FC intern` bzw. `Intern`
und `UADE`. Unverträgliche Decoder sind ausgegraut und nicht anklickbar.
Bei MOD sind technisch nur *drei* Decoder verfügbar, da der interne
FC-Decoder keine MOD-Dateien decodiert. Die minimierte OpenMPT-Version
kann **kein** Future Composer decodieren, deshalb ist OpenMPT bei FC deaktiviert.

## Dateizugriff

UADE bekommt normale Dateien und ZIP-Einträge als RAM-Bytes. Für TFMX-Paare
werden MDAT und die SMPL-Begleitdatei separat in UADEs RAM-VFS geladen –
auch bei den bestehenden synthetischen LHA-Titeln `{TFMX}:...`.
UADE-Formatkandidaten werden aus den 333 verschiedenen Tags der eingebetteten
`eagleplayer.conf` abgeleitet. Die zentrale Liste in `codec_support.h` wird
im Regressionstest gegen die tatsächlich eingebettete Ressource geprüft.
Sie gilt für Präfixe und Suffixe, ohne Beachtung der Groß-/Kleinschreibung,
und für ZIP, Ordner, Dateiauswahldialog sowie den bestehenden LHA-Pfad.
Dateinamen sind Kandidaten, keine Wiedergabegarantie. Bei normalen Dateien
und ZIP behalten die bisherigen Decoder ihre Priorität; für zusätzliche
UADE-only-Titel im bisherigen LHA-Pfad gilt UADE statt des internen Decoders.
Ein gültiges SID/DAT hat Vorrang vor UADE-DAT (Paul Robotham).

## Audio und Waveforms

UADE schreibt 16-Bit-Stereo-PCM in den **bestehenden WaveOutSink**; Lautstärke,
Pause, Vorpufferung und schneller Wechsel bleiben gemeinsam. Die UADE-Engine
rendert mit der gewählten Ausgaberate mal effektivem Oversampling-Faktor:
2× oder 4×, bei 8× automatisch 4× (UADE-Grenze 192 kHz). Die globale
8×-Einstellung bleibt für andere Decoder erhalten. Der vorhandene zustandsbehaftete
FIR-Downsampler liefert 44,1/48 kHz an WaveOut; die vier Stimmen werden
getrennt auf dieselbe Rate dezimiert. Die vorhandenen Audio-Knöpfe starten
auch bei UADE den aktuellen Titel mit der neuen Einstellung neu.
Die vier Wave-Balken kommen
direkt aus den vier UADE-Paula-Stimmen während der regulären Mischung.
Der vorhandene Mixer und dessen Stereo-PCM werden vom Wave-Abgriff nicht
beeinflusst. Anzeigepegel und Klang sind getrennt.

## UADE-Laufzeitanzeige

Vor dem UADE-Start wird die Dauer ohne Audioausgabe ermittelt:
OpenMPT für MOD (erster Subsong), danach bei Bedarf der interne Amiga-Decoder.
Für Amiga-Formate und TFMX/MDAT/SMPL (auch LHA) wird der interne Decoder
mit dem gewählten Subsong verwendet. NSP MOD wird niemals dafür aufgerufen.
Normale Dateien und RAM-Titel verwenden dieselben Prüfungen. Eine fehlende
oder ungültige Dauer fällt auf 4:00 zurück. Die Dauer ist eine Schätzung
in Frames der tatsächlichen Ausgaberate (44,1 oder 48 kHz); sie begrenzt
nicht die UADE-Wiedergabe. Bei Überschreiten bleibt der Balken voll und die
Zeit läuft weiter. Nach erfolgreichem natürlichem Ende wird die tatsächliche
Dauer übernommen. Die anderen Decoder bleiben unverändert. Die vorhandenen synchronen Längenberechnungen können den
Titelstart verzögern; ein Abbruch wird vor/nach der Berechnung geprüft.

## Build und Tests

- `.sln` mit drei Projekten, alle `.vcxproj` und `.filters` enthalten.
- UADE verwendet die mitgelieferten `generated/*`-CPU- und Ressourcendateien;
  keine Zusatzgeneratoren beim VS2022-Build erforderlich.
- Die ursprüngliche Compiler-Optimierung für den Player und OpenMPT wurde
  **nicht verändert**; UADE ist für geringe Größe mit `/O1` konfiguriert.
- Linux/GCC: UADE-Engine erfolgreich gebaut und mit CTest getestet.
- Linux/GCC: echter RAM-Wiedergabetest für MOD, FC3, FC4, HIP und HP, mit
  getrennten Wave-Daten; ein früherer direkter PCM-A/B-Vergleich der UADE-
  Scope-Änderung blieb bitgenau.
- Oversampling-Regression: `tests/uade_duration_regression.cpp` prüft alle sechs
  Kombinationen aus Ausgaberate und Faktor, FIR-Blockkontinuität, Scope-Synchronität,
  Laufzeit und Abbruch. `tests/uade_oversampling_real_test.cpp` rendert MOD und FC4
  mit der echten UADE-Engine und simulierter WaveOut-Ausgabe; 4× und 8× sind
  bei beiden Ausgaberaten PCM-identisch. Beide Tests und der WaveOut-Umschalttest
  wurden unter Linux erfolgreich ausgeführt. Kein Windows-Laufzeittest.
- Standalone Codec-Prioritäts-Regressionstest: `tests/codec_priority_test.cpp`
  (ohne Windows-Abhängigkeiten).
- Ein **vollständiger nativer Windows-/MSVC-Build** kann in dieser Umgebung
  nicht durchgeführt werden. Projektpfade und XML werden separat geprüft.

**Wichtig:** UADE enthält einen Amiga-CPU-Emulator und eingebaute Player-
ressourcen. Damit steigt die EXE-Größe unvermeidlich gegenüber der Version
ohne UADE. Der exakte Windows-Zuwachs ist noch nicht gemessen.
MDAT/SMPL-Wiedergabe in UADE benötigt für exotische TFMX-Dateien weitere
praktische Windows-Tests; die interne TFMX-Wiedergabe bleibt Standard.
MDAT/SMPL-Paare im ZIP werden als TFMXPAK im RAM zusammengefasst; für UADE
wird dieser Wrapper wieder in die Originalpuffer aufgeteilt. Keine temporären
Musikdateien. Die bisherigen LHA-Header- und Kompressionsgrenzen gelten weiter.

## Erweiterte Formaterkennung – Sammlung Amiga_unsorted.zip

- 231 von 249 Dateien werden mit dem tatsächlichen ZIP-Extraktor importiert
  (vorher 42). 18 AY-Dateien (.emul/.amad) bleiben ausgeschlossen.
- 228 von 231 Kandidaten liefern im neuen UADE-Adapter bei 176400 Hz
  mindestens fünf, praktisch rund sechs Sekunden wechselnde PCM-Samples.
  Drei Ablehnungen: ackerlight.st, bubble_bobble.dw, prince.hp.
- HPC wird virtuell als HIPC übergeben; SOC/SOG versuchen zunächst den
  Original-Replayer (stille Vorprüfung bis zwei Sekunden), dann HST bei
  Fehler oder fehlender Signalvariation. Kein Umbenennen der Musikdateien.
  Ein Titel mit absichtlich langem stummen Beginn könnte dadurch auf HST
  fallen. PCM-Tests ersetzen keinen vollständigen Hörtest.
- UADE-Core: eine alte READ-Anforderung wird beim Neustart zurückgesetzt,
  damit ein fehlgeschlagener Replayer den nächsten Start nicht blockiert.
  Auch die in der Konfiguration vorkommenden Tags mit Punkten werden erkannt.
- Tests: eingebettete Tag-Liste und ZIP-Import, LHA-Registry (mit Native-Mock),
  Codec-Priorität, ZIP-Regression, Laufzeit/FIR/Scope-Regressionsmatrix,
  echte UADE-MOD/FC4-Oversampling-Matrix sowie CMake/CTest erfolgreich.
  Kein nativer Windows-/MSVC-Build oder vollständiger Hörtest.


## UADE-Metadaten in Hauptfenster und Infofenster

- UADE_GetInfo wird nach dem Laden/der Subsong-Auswahl und vor dem Öffnen
  der Audioausgabe ausgewertet. Später eintreffende Metadaten werden nur bei
  Änderungen veröffentlicht. Pro Wiedergabe gibt es einen getrennten,
  synchronisierten Datenübergabepuffer; keine alten Titelinformationen beim Wechsel.
- Zweite Zeile: vorhandene Dateigröße, logische Kanalzahl (aus expliziter
  UADE-Kennung bzw. bekanntem Format/Trackerheader), echter Formatname ohne
  `type:`. Wenn der Replayer keinen separaten Formatnamen meldet, wird sein
  Name verwendet. Ist die logische Kanalzahl unbekannt, steht dort `4 Paula`
  statt einer unbelegten Modul-Kanalzahl. Sehr lange Namen werden im bestehenden
  Hauptfenster gekürzt und im Infofenster umgebrochen.
- Infofenster: Modulname, Format, Replayer, Kanalinformation, Subsong-Bereich
  und aktuelle Subsong-Nummer sofern bekannt; sichere RAM-Auswertung ausgewählter
  songinfo.c-Felder (Custom-Version/Credits, DM2-Kommentar, AHX-Titel/Instrumente).
  Vorhandene native Metadaten bleiben erhalten. Kein neuer Subsong-Umschalter.
- Keine MD5-/contentdb-Datenbank. Unverändert: OpenMPT bzw. interner Decoder
  zur Laufzeitermittlung, kein NSP MOD, andernfalls 240 Sekunden. Keine Änderung
  am FIR, UADE-Core, Codec-Priorität oder Hauptfenster-Geometrie.
- Linux/GCC: Adapter-Regression (Metadaten vor Audio.Open, keine redundanten
  Updates, Abbruch, Formatfallback, 4/7/8 Kanäle, Custom-Grenzprüfungen), echte
  MOD-/FC4-Wiedergabe mit UADE und simulierter WaveOut-Ausgabe (RAM/Datei,
  44,1/48 kHz, 2/4/8x) und Codec-Priorität erfolgreich. Kein Windows/MSVC-Build
  und kein visueller GUI-Test durchgeführt.
