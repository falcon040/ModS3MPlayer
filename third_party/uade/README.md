# UADE Engine – native Windows-Portierung (UADE 2.13)

Portierungsstand mit statischer C/C++-Bibliothek, internem Emulator-Thread, zwei synchronisierten RAM-Nachrichtenkanälen und schreibgeschütztem virtuellem Dateisystem. Grundlage: bereitgestelltes uade(2).zip sowie score, uaerc, eagleplayer.conf und uade.conf. Die 171 Ressourcen (167 Player-/Hilfsdateien plus vier Laufzeitdateien) werden in einem einzigen, dateiweise komprimierten Archiv vollständig in die Bibliothek eingebettet. Keine separate Core-EXE, keine temporären Ressourcen, keine libao, keine zusätzlichen Drittanbieter-DLLs. Die Bibliothek spricht keine Audiohardware an.

## Visual Studio 2022

**Validierungsstatus:** Fix01 wurde laut Anwender mit VS 2022 kompiliert und spielte MOD-Dateien ab. Fix03 wurde unter Linux mit GCC/CMake gebaut und getestet. MSVC/Windows-SDK stehen in der Erstellungsumgebung nicht zur Verfügung; die neuen Änderungen und ReleaseSmall sind noch nicht nativ mit Visual Studio verifiziert. x64 und Win32 sind konfiguriert, Win32 wurde nicht getestet.

1. VS 2022 mit Workload „Desktopentwicklung mit C++“, MSVC v143 und Windows 10/11 SDK installieren.
2. Archiv vollständig entpacken. `UADE.sln` öffnen, `Release | x64` auswählen, Projektmappe erstellen.
3. Die drei Generatoren werden zuerst gebaut. MSBuild erzeugt CPU-Quellen und die Ressourcentabelle im jeweiligen Objektverzeichnis. Die vorab erzeugten Dateien unter `generated/` dienen dem alternativen CMake-Build.
4. Ausgabe: `bin/x64/Release/uadeengine.lib`, `uadeexample.exe`, `uadetest.exe` und die Build-Werkzeuge. Debug/Win32 analog. Für Größenoptimierung `ReleaseSmall | x64` auswählen (Ausgabe `bin/x64/ReleaseSmall/`).

Alternativ in der Developer Command Prompt for VS 2022 aus dem Projektstamm:

```bat
msbuild UADE.sln /m /p:Configuration=Release /p:Platform=x64
bin\x64\Release\uadetest.exe Songs 100
bin\x64\Release\uadeexample.exe "Songs\4mat - Madness.mod" --memory --seconds 10
bin\x64\Release\uadeexample.exe "Songs\4mat - Madness.mod" --wav test.wav --seconds 10
```

Das Beispiel verwendet Windows-WaveOut oder schreibt WAV. WaveOut ist **nur** im Beispiel, nicht in der Engine. Die Windows-Systembibliothek ws2_32.lib wird für Byteorder-Funktionen verwendet, nicht für Netzwerkkommunikation. Die statische CRT ist /MT bzw. /MTd; das aufrufende Projekt muss hinsichtlich Architektur, Toolset und Runtime kompatibel sein. Windows-System-DLLs sind natürlich weiterhin erforderlich.

## Fix03 – Einzeldatei-Archiv ohne Cache

- Das native Build-Werkzeug `uaderesgen` liest den gesamten Ressourcenbaum und erzeugt ein einziges `const unsigned char uade_resource_archive[]` samt Index (Name, Offset, komprimierte und Originalgröße, CRC32, Methode). 196 Einträge, davon 187 komprimiert, neun unverändert gespeichert, weil Kompression sie nicht verkleinert. Alle Player inklusive ENV/S und die vier Grunddateien sind enthalten. Die Daten sind von 1.721.657 auf 770.523 Bytes geschrumpft (rund 55,2 % weniger, ohne Index und Decoder).
- Jede Datei ist ein unabhängiger Raw-LZMA1-Strom mit Endmarkierung, lc=3, lp=0, pb=2, Dictionary 512 KiB. Das Projekt enthält einen eigenständigen Encoder und Decoder für diese festen Parameter, keine extern bezogene LZMA-SDK-Bibliothek. Nur der Decoder und CRC32 werden in die Engine gelinkt; der Encoder wird ausschließlich im Generator verwendet. Der Encoder ist bewusst einfach (Greedy-Match-Suche) und nicht auf maximale LZMA-Kompressionsrate optimiert.
- `uv_open()` sucht den Namen im Index und entpackt nur die angeforderte Datei, falls sie komprimiert ist. Unkomprimierte Dateien werden direkt referenziert. Prüfsumme, Größe und Archivgrenzen werden geprüft. `uv_close()` gibt den eigenen entpackten Puffer frei; offene Dateien werden auch auf dem kontrollierten Legacy-Abbruchpfad bereinigt. Bei Ganzdateizugriff kann der Puffer an den Aufrufer übertragen werden, der ihn dann freigibt. Kein Cache, keine LRU, keine globale Dekompression, keine Temp-Dateien. Wiederholtes Öffnen entpackt erneut. Die Dekompression läuft nur bei Dateizugriffen, nicht automatisch bei jeder PCM-Berechnung.
- Engine-API, CPU-/Audioemulation, bisheriges WaveOut-Beispiel und Datei-/RAM-Eingabe bleiben unverändert. Die Ressourcen werden nur zur Build-Zeit als Dateien benötigt.
- `ReleaseSmall | x64` bzw. `Win32`: /O1, /Os, /Gy, /Gw, keine Compiler-Debug-Informationen; EXE-Linker entfernt unreferenzierte Abschnitte und faltet identische COMDATs. Bewusst kein /GL/LTCG-Zwang für die statische LIB (bessere Toolset-Kompatibilität bei Integration). Release und Debug unverändert. Die endgültige Größenersparnis unter MSVC muss am nativen Build gemessen werden.

### Validierung Fix03

`validation/linux-test-fix03.log`: alle 171 Ressourcen gegen Originaldateien verglichen, VFS-Seek, zwei unabhängige offene Handles, CRC, abgeschnittene/ungültige Streams, alle sechs unterstützten Musikdateien, 100 Wiedergabezyklen ohne gemeldete Fehler. `validation/pcm-compare-fix03.log`: je zehn Sekunden WAV pro unterstütztem Song bitgenau identisch zu Fix02, bei 44,1 kHz. `validation/archive-independent-fix03.log`: unabhängige Prüfung aller Archivdaten mit Python-Standardbibliothek (LZMA/CRC32); zusätzlich wurde der integrierte Decoder mit Referenz-LZMA-Strömen aller 171 Originaldateien geprüft. `validation/codec-sanitizer-fix03.log`: standalone Codec unter ASan/UBSan, 180 Roundtrips, 180 abgeschnittene Streams, 8.600 manipulierte/zufällige Streams. Das ist kein vollständiger Sicherheitsnachweis für die Engine. `validation/size-fix03.log`: Linux/GCC Release (gleiche Compiler-Optimierungsflags) Fix02/Fix03: LIB 4.480.290 -> 3.623.292 Bytes; Beispiel-EXE 3.255.128 -> 2.394.464 Bytes. Keine neuen dynamischen Kompressionsbibliotheken. Linux `MinSizeRel` (GCC -Os): LIB 2.880.442 Bytes, Beispiel-EXE 2.021.440 Bytes; 100 Zyklen ohne Fehler, alle sechs 10-s-WAVs identisch zu Release. Dies ist eine zusätzliche Linux-Größenmessung, kein nativer Test von MSVC ReleaseSmall. Die MSVC-Buildgröße ist noch unbekannt.

Optional unabhängige Prüfung mit `python validation/check_archive.py`. Python wird weder zum normalen Build noch zur Laufzeit benötigt. Reproduzierbarer Sanitizer-Test unter Linux:

```sh
clang -std=c17 -O1 -g -fsanitize=address,undefined -Iengine -c engine/resource_lzma.c -o /tmp/codec.o
clang++ -std=c++17 -O1 -g -fsanitize=address,undefined -Iengine -Itools validation/codec-check.cpp tools/resource_lzma_encode.cpp /tmp/codec.o -o /tmp/codec-check
/tmp/codec-check
```

## Fix05 – Songlänge und Endloswiederholung

Nur `example/main.cpp` wurde geändert (plus Dokumentation und Validierung). Vor der Ausgabe rendert der Beispielplayer den standardmäßig ausgewählten Subsong ohne Audioausgabe bis zum vom Core gemeldeten Ende. Die Länge wird aus der tatsächlichen Anzahl der PCM-Frames bei 44.100 Hz als Minuten:Sekunden.Millisekunden ermittelt. Anschließend startet `UADE_Reset()` denselben Song von vorn. Der Scan ist auf 512 Sekunden **emulierter** Musikdauer begrenzt, entsprechend dem vorhandenen Standard-Sicherheitslimit der Engine; ein Erreichen dieser Grenze gilt nicht als bestätigtes natürliches Liedende. Die Ausgabe lautet dann `Song length: unknown`. Das gilt auch bei einem kürzeren, selbst gesetzten Scanlimit. Die Angabe ist das vom Player gemeldete Ende, keine allgemeine musikalische Längengarantie. Der Scan benötigt je nach CPU und Build-Konfiguration etwas Zeit.

Windows-WaveOut wiederholt standardmäßig ohne Zeitlimit. Beim Ende wird die Engine zurückgesetzt, ohne die WaveOut-Puffer zu leeren; die vorhandene Pufferwarteschlange bleibt aktiv. Die Wiedergabe endet mit Ctrl+C (kooperativer Abbruch) oder bei einem Fehler. Module ohne gemeldetes Ende werden weiter abgespielt und beim vorhandenen Engine-Timeout neu gestartet. WAV-Export bleibt bewusst begrenzt (standardmäßig maximal 60 Sekunden) und wiederholt nur bei explizitem `--repeat`. `--seconds N` begrenzt die gesamte gerenderte Audiomenge, nicht die Dauer des vorgelagerten Scans. Gain 0.5 bleibt Standard.

```bat
uadeexample.exe "Songs\4mat - Madness.mod"
uadeexample.exe "Songs\4mat - Madness.mod" --once
uadeexample.exe "Songs\4mat - Madness.mod" --no-scan
uadeexample.exe "Songs\4mat - Madness.mod" --scan-seconds 120
uadeexample.exe "Songs\Dr.Awesome - Intromusic3.mod" --wav repeat.wav --seconds 130 --repeat --gain 1
```

Linux-Validierung: alle sechs unterstützten Beispielsongs mit gemeldetem Ende, PCM vor/nach Scan identisch, Wiederholung über zwei vollständige Zyklen plus Teil des dritten bitgenau geprüft. Native Windows-WaveOut- und MSVC-Tests weiterhin ausstehend. Eine absolut lückenlose Echtzeitwiederholung hängt davon ab, ob der Neustart schnell genug für die vorhandenen gepufferten Audiodaten ist. Siehe `validation/repeat-test-fix05.log`.

## Fix04 – Ausgangspegel und Diagnose

Nur `example/main.cpp` wurde geändert. Standardpegel 0.5 (-6.02 dB) für WaveOut und WAV. `--gain 1` liefert unveränderte Engine-PCM; `--gain 0.7` entspricht ca. -3.10 dB. Der Pegel liegt zwischen 0 und 1. Die Bibliothek, API und CPU-/Audioemulation bleiben unverändert. Der Beispielplayer meldet Spitzenpegel und Anzahl der Samples am digitalen Anschlag vor und nach der Pegelanpassung. Diese Messung kann nicht alle Verzerrungen erkennen; eine bereits in der Engine entstandene Übersteuerung wird durch nachträgliche Absenkung nicht repariert.

```bat
uadeexample.exe "Songs\4mat - Madness.mod" --gain 0.5
uadeexample.exe "Songs\4mat - Madness.mod" --wav raw.wav --gain 1 --seconds 30
```

Linux-Test: sechs unterstützte Songs, jeweils 30 Sekunden, bei Gain 1 byteidentische PCM zu Fix03, bei Gain 0.5 exakte gerundete Halbierung. Keine Samples am digitalen Anschlag in den unskalierten Testdaten. Native Windows-Audioausgabe und MSVC-Build noch nicht getestet. Siehe `validation/level-test-fix04.log`.

## Fix02 – unterbrechungsfreie WaveOut-Ausgabe

Fix01 wurde laut Anwender unter Visual Studio kompiliert und spielte MOD-Dateien ab; die Wiedergabe war jedoch abgehackt und zu langsam. Der bisherige Beispielplayer wartete nach jedem 1024-Frame-Puffer auf dessen vollständige Wiedergabe. Die nachfolgende Berechnung konnte dadurch nicht mit der Audioausgabe überlappen.

Fix02 ändert ausschließlich `example/main.cpp` (plus Dokumentation/Validierung): sechs persistente WaveOut-Puffer mit je 2048 Stereo-Frames, initiales Vorfüllen bei pausierter Ausgabe, Wiederverwendung erst nach WHDR_DONE, vollständiges Drain am Ende. PCM-Format und Emulator bleiben unverändert. Bei 44,1 kHz beträgt der maximale vorgepufferte Audiovorrat ca. 279 ms. Für den Beispielplayer ist diese Latenz bewusst großzügig gewählt; eigene Echtzeit-Player können einen anderen Pufferansatz verwenden.

Bitte `Release | x64` verwenden. Der Beispielplayer meldet nun Audio duration, Render time, Elapsed time, Render speed, Max render block, Slow render blocks und (WaveOut) Queue-empty-Ereignisse vor dem Einreihen eines neuen Puffers. Dieser letzte Zähler ist eine Näherung, kein exakter Hardware-Underrun-Zähler. Bei anhaltendem Ruckeln WAV-Export prüfen und die Diagnosedaten vergleichen.

Fix02 wurde unter Linux gebaut und getestet: 100 Zyklen ohne gemeldete Fehler, 10-s-WAV im Vergleich zu Fix01 byteidentisch. Ein simuliertes WinMM-Gerät prüfte Vorfüllen, Pufferbesitz, FIFO-Ausgabe, kurze und teilweise gefüllte Blöcke sowie Queue-empty-Erkennung. Native Windows-WaveOut-Ausgabe und MSVC-Build von Fix02 sind nicht verifiziert. Siehe `validation/*fix02.log`.

## Integration

`engine/uadeengine.h` einbinden, `uadeengine.lib` aus dem passenden Build linken. Die Musikdateien selbst sind nicht eingebettet; sie werden von der Anwendung bereitgestellt. Das Produkt benötigt keinen `resources/`-Ordner zur Laufzeit.

```cpp
#include "uadeengine.h"

// Daten gehören der Anwendung. Die Engine kopiert sie standardmäßig.
int decode(const void* data, size_t size, const char* filename) {
    UADE_Engine* e = UADE_Create(44100);
    if (!e) return UADE_ERROR;
    int rc = UADE_LoadMemory(e, data, size, filename);
    if (rc == UADE_OK) {
        int16_t pcm[1024 * 2];
        for (;;) {
            int n = UADE_Render(e, pcm, 1024);
            if (n <= 0) { rc = n; break; }
            // Hier n Stereo-Frames an den eigenen Audio-Puffer übergeben.
        }
    }
    UADE_Destroy(e);
    return rc;
}
```

Alternativ `UADE_LoadFile(e, L"D:\\Music\\Song.mod")`. Die Datei wird in RAM geladen. Der virtuelle Dateiname bei Memory-Load ist ein UTF-8-Basisname ohne Verzeichnistrennzeichen; die Formaterkennung benötigt ihn möglicherweise. `UADE_LoadMemoryEx(..., UADE_MEMORY_REFERENCE)` vermeidet eine zusätzliche Kopie der Quelldaten. Der Speicher muss bis zum erfolgreichen Stop/Entladen bzw. regulären Destroy unverändert gültig bleiben. Im Fall eines nicht beendbaren Workers gibt es keine sichere Freigabegarantie – für fremde/unsichere Daten Copy verwenden.

Mehrdatei-Formate: vor dem Laden eines neuen Songs (nach Stop) Begleitdateien per `UADE_AddMemoryFile` mit dem vom Amiga-Player erwarteten Basisnamen registrieren. Die Engine kopiert diese Daten. `LoadFile` liest nicht automatisch benachbarte Sample-Dateien. Stop löscht die Registrierungen. Diese Schnittstelle ist implementiert; ein konkretes Mehrdatei-Testmodul war nicht vorhanden.

`UADE_Render` liefert die Anzahl erzeugter Stereo-Frames, 0 bei Ende, negative Werte bei Fehlern. Der Puffer muss Platz für 2*frames `int16_t` haben. Format signed 16-bit, Stereo interleaved, auf Windows little endian. 8–384 kHz als API-Eingabebereich. `UADE_RenderFloat` und `UADE_RenderFloatWithScopes` liefern native Float32-Stereoframes vor PCM16-Quantisierung und den alten Frontend-Effekten. Vier Scope-Kanäle bleiben PCM16. Modul-Eingabe maximal 64 MiB, zusätzliche Grenzen durch den emulierten Amiga-Speicher. `UADE_GetInfo` liefert Player/Format/Modul und Subsong-Bereich; `UADE_SetSubsong` nimmt die tatsächliche Nummer, nicht einen nullbasierten Index. Ein Subsong wird pro Load wiedergegeben; `UADE_Reset` startet den Standardsubsong erneut. `UADE_GetLastError` liefert einen bibliothekseigenen String, der durch den nächsten Aufruf geändert werden kann.

## Threading / Fehlerverhalten

- Nur eine aktive Engine pro Prozess. Alle API-Aufrufe müssen durch den Aufrufer serialisiert werden. `Render` ist blockierend und gehört nicht direkt in einen Echtzeit-Audio-Callback. Verwende einen Anwendungs-Ringpuffer.
- Der Worker rendert auf Anforderung. Der ursprüngliche UADE-Nachrichtenfluss bleibt erhalten. Keine Socket-/Prozesskommunikation; kein `TerminateThread`.
- Legacy-exit/abort/assert werden in den eingebetteten Übersetzungseinheiten über einen Fehlerpfad abgefangen; Abbruchprüfungen in CPU-Schleifen, zeitbegrenztes Warten an den RAM-Kanälen (10 s), Stop-/Join-Logik und Windows-SEH an den geschützten Einstiegen. Das sind Schutzmechanismen, keine vollständige Sandbox. Bei irreparablen Fehlern kann die Engine den Zustand für den restlichen Prozess sperren. Ein blockierter nativer Thread kann nach Timeout weiterlaufen; es ist kein sicherer Neustart garantiert.
- Ein interner Thread teilt den Adressraum des Hosts. **Native Speicherbeschädigung, Fail-fast, Deadlocks und sonstige schwere Fehler können den Hauptprozess weiterhin beeinträchtigen oder beenden.** Absolute Absturzisolation erfordert einen getrennten Prozess. Keine Zusicherung für untrusted input. Nach einem schwerwiegenden Fehler den Host kontrolliert beenden statt blind neu initialisieren.

## Projekte

- `tools/build68k`, `tools/gencpu`: Original-CPU-Generatoren.
- `tools/uaderesgen`: natives C++17-Werkzeug zur Einbettung aller Dateien in `resources/`. ASCII-Ressourcennamen verwenden.
- `engine`: öffentliche API, Thread, RAM-Kanäle, VFS, native Kompatibilität; Core und Common werden direkt in dieselbe statische Bibliothek kompiliert.
- `example`: WaveOut/WAV-Beispiel, Datei- und RAM-Eingabe.
- `tests`: automatisierte Smoke-/Regressionstests.
- `uadecore`, `common`: ursprüngliche, für den Bibliotheksbuild angepasste Quellen. `uade123`, `uadesimple2` und alte Makefiles sind Referenzmaterial, nicht Teil der neuen Projektmappe. Nicht verwendete Linux-Hilfskomponenten bleiben als Referenz erhalten. Songdatenbank/Persistenz und alte CLI-Funktionen wurden nicht portiert.

## Reproduzierbarer Linux-Test (optional)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/uadetest Songs 100
./build/uadeexample 'Songs/4mat - Madness.mod' --memory --wav test.wav --seconds 3
```

CMake verwendet die beigefügten generierten C-Dateien; nach Ressourcenänderung `./build/uaderesgen resources generated/uade_resources.c` ausführen und neu bauen. Der VS-Build führt die Generatoren automatisch aus. Python ist nicht notwendig.

## Tatsächlich ausgeführte Tests

Siehe `validation/`. Linux GCC: sechs der sieben bereitgestellten Songs liefern nicht-stille PCM-Daten; jeweils 22050 Frames bei Datei- und RAM-Eingabe identisch. S3M wird als nicht unterstützt abgelehnt (keine Zuordnung in eagleplayer.conf). Reference-Load, Reset, Hippel-Subsong, 128 zufällige unbekannte Eingaben, 100 Lade-/Render-/Stopp-Zyklen und drei Neuerstellungen bei 48 kHz: keine gemeldeten Testfehler. WAV-Export: 132300 Frames bei 44100 Hz. Tests aus /tmp, nicht aus dem Ressourcenverzeichnis. Keine Windows-Tests, kein Vergleich mit originalem Linux-Frontend, keine vollständige Formatabdeckung, kein ASan-/Langzeit-/gezielter Fuzz-Test. Die TFMX-Namensabweichung TFMX-1.5-TFHD vs. TFMX-TFHD wurde nicht durch eine unbestätigte Zuordnung verändert.

## Lizenz

Siehe `LICENSES/README.md` und Originalhinweise in den Quellen. Vor Weitergabe, insbesondere statischer Integration in einen proprietären Player, sind GPL-Bedingungen und Rechte an Player-Binärdateien und Songs zu klären.
