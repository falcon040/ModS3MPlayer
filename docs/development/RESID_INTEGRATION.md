# reSID 1.0-pre2 – SID-Codec

Basis des Upgrades auf reSID 1.0-pre2: ModS3MPlayer_VS2022_reSID_Afterburner_Fix.zip.
Die alte reSID-Version 0.16 wurde durch den bereitgestellten VICE-Quellcode
`resid.zip` ersetzt. Die neue Version wird in `configure.in` als 1.0-pre2
bezeichnet und ist eine Vorabversion. Lizenz und Originaldokumentation
liegen vollständig unter `third_party/resid`. Die statische Integration
verwendet den originalen Namensraum `reSID` und die laut configure.in
standardmäßig aktivierte experimentelle 8580-Filtervariante
(`NEW_8580_FILTER=1`). `filter.cc` bleibt als alternativer Originalquellcode
enthalten, wird aber nicht gleichzeitig kompiliert. Die Wellenformtabellen
werden nun als Header in wave.cc eingebunden.

Anpassungen: portable siddefs.h aus der Vorlage; Pegelskalierung analog
zum gepufferten Renderer des neuen Kerns (6581: 3/2, 8580: 5/2) und
Sättigung vor der PCM-Ausgabe; rein lesender Scope-Abgriff über PlayerSID.
Im neuen Filter werden Bias und Register pro Instanz initialisiert, statt
nur bei der erstmaligen Tabellenerzeugung. Ein lokaler deterministischer
19-Bit-Dither ersetzt die CRT-rand()-Tabelle (MSVC rand liefert nur 15 Bit).
Beim SID-Reset wird auch die ausstehende Registerschreibpipeline gelöscht.
Alle anderen Playerfunktionen bleiben unverändert.

- Zahnrad: `Intern` wird für SID/DAT zu `Sidplay`; für andere Formate bleibt
  die bisherige Beschriftung (`Intern` bzw. `FC intern`) bestehen. `reSID`
  ist nur bei SID-Formaten verfügbar. Die letzte Reihe enthält drei Knöpfe.
- Sidplay bleibt die automatische Standardwahl; eine manuelle reSID-Wahl
  wird wie jede andere Codec-Präferenz über Titelwechsel hinweg beibehalten.
- PSID v1/v2 und bisherige SIDPLAY DAT/SID-Paare, auch aus RAM; bestehende
  Subsong-, PAL/NTSC- und Laufzeitlogik (SID-Fallback 5:00) bleiben erhalten.
- MOS8580, wenn das Modul explizit 8580 verlangt; sonst MOS6581. Die reSID-
  Chipfilter und der externe Analogfilter sind aktiv. Ein einzelner realer
  SID hat einen Mono-Ausgang; die optionale räumliche Verteilung des
  Players wird im Stereo-Abschnitt unten beschrieben.
- Echte 2x/4x/8x-Sampleraten durch Abtastung des zyklusweise berechneten
  Chips, danach derselbe FIR-Downsampler; drei getrennte Waveforms, vierte
  Spur still. 44,1/48 kHz und gemeinsamer WaveOut-Pfad unverändert.
- 6510-Scheduler und SID-Dateilader bleiben aus der bestehenden Engine.
  Optionaler Thread-lokaler Hook führt Registerzugriffe in ihrer Reihenfolge
  aus und schaltet reSID mit den geschätzten Grundzyklen jedes Befehls weiter.
  PCM während PLAY-Aufrufen wird gepuffert und innerhalb des bestehenden
  Replay-Intervalls ausgegeben. Bei überlangen PLAY-Routinen wird Rest-PCM
  verworfen, um keinen anwachsenden Rückstau zu erzeugen.
- Grenzen: keine vollständig buszyklengenaue C64-Emulation, keine neuen
  RSID-/Multi-SID-Formate. Erweiterte PlaySID-Digi-Register werden seit
  dem Afterburner-Fix durch die vorhandene Software-Sample-Emulation
  unterstützt (siehe unten). Sidplay bleibt verfügbar. Keine Aussage
  über vollständige musikalische Korrektheit oder Echtzeitlast unter Windows.

## Geprüft unter Linux

- `tests/resid_playback_regression.cpp`: 30 Titel-/Audioeinstellungen
  (Commando, Lightforce, Wizball, PSID-DAT und gepaartes DAT/SID), jeweils
  mit und ohne Scope-Abgriff, fünf 2048-Frame-Blöcke pro Durchlauf, beide
  Chipmodelle bei allen sechs Audioeinstellungen verglichen, Wechsel zurück zu Sidplay, FIR-Ausgabe,
  PCM-Variation und Wizball-Kompatibilitätsmodus geprüft. Zusätzlich sechs
  MOS8580-Matrixfälle mit/ohne Scope, PCM-Gleichheit und Sidplay-Vergleich.
- `tests/resid_adapter_regression.cpp`: 18 Fälle mit echten Player-Einstiegs-
  funktionen und simulierter WaveOut-Schnittstelle, einschließlich RAM-
  Wiedergabe, Abbruch, Dauer und drei Scope-Spuren.
- Bestehender `sid_formats_audio_matrix_regression`: 24/24 bestanden.
- Codec-Priorität und VS2022-Dateiverweise geprüft.
- Kein nativer Windows-/MSVC-Build, kein Hörtest oder GUI-Laufzeittest.

## Afterburner: PlaySID-Sample-Kompatibilität

Die bereitgestellte Datei `afterbur.dat` ist PSID v2 mit neun Subsongs.
Beim ersten Subsong wurden zur Laufzeit Zugriffe auf die erweiterten
PlaySID-Register (u.a. D41D, D41E/F, D43D/F, D45D/F, D47D) nachgewiesen.
Diese werden nicht von einem physischen SID implementiert. Bisher wurde
`sampleEmuCheckForInit()` ausschließlich im Sidplay-Pfad aufgerufen und
reSID mischte keine Software-Samples. Jetzt wird die gemeinsame
Sample-Emulation auch nach reSID-PLAY-Aufrufen aktualisiert und ihr
Signal pro internem PCM-Frame mit dem bisherigen Pegel (32 pro
8-Bit-Sampleeinheit) auf beide Kanäle gemischt. Die Summe wird gesättigt.
Die drei SID-Oszillator-Scopes bleiben unverändert, der vierte bleibt
leer. Die Sample-Kommandos werden wie bei Sidplay pro Replay-Intervall
ausgewertet, nicht auf Buszyklus-Ebene.

Linux-Tests: `tests/resid_playsid_digi_regression.cpp` (6 synthetische
Sample-Tests und optional 54 Afterburner-Konfigurationen: neun Subsongs
bei sechs Audiokonfigurationen, je knapp vier Sekunden PCM, Sample-
Aktivität beim ersten Subsong), bestehender reSID-Matrix-Test (30),
Adapter-Test (18), Sidplay-Matrix-Test (24). Alle erfolgreich. Das
Originalmodul ist nicht im Projektarchiv enthalten. Kein Windows-Build
und kein Hörvergleich; vollständige musikalische Korrektheit nicht
nachgewiesen.


## reSID Stereo (Basis: reSID_Knopfposition.zip)

- Stimme 1 und 3 bevorzugt links, Stimme 2 und PlaySID-Digi-Samples
  bevorzugt rechts; die Verteilung entspricht Sidplay. Es handelt sich
  um eine Stereoaufbereitung eines einzelnen SID, nicht um Multi-SID.
- Der vollständige unmaskierte SID bleibt die Referenz für PCM-Mitte,
  Registerlesezugriffe und Scopes. Zwei synchron getaktete zusätzliche
  reSID-Instanzen (Masken 0x5 und 0x2) liefern das Differenzsignal, ohne
  die Oszillatorsynchronisation, Ringmodulation oder Filterregister der
  Referenz zu verändern. Die Digi-Emulation wird weiterhin genau einmal
  pro internem PCM-Frame aufgerufen. Digi trägt zur Mitte und zur rechten
  Seite bei. Aufgrund des nichtlinearen Filters ist die Trennung nicht
  ideal; bei Pegelspitzen wird die Stereobreite symmetrisch begrenzt.
- Die FIR-Entzerrung/Dezimierung erfolgt bei reSID getrennt für Mitte
  und Seite; die Rundung und Sättigung der Mitte bleiben unverändert.
  Der gemeinsame Stereo/Mono-Slider ist weiterhin 0% volle Breite,
  50% Standard-Crossfeed und 100% Mono. Keine neue GUI-Einstellung.
  Die anderen Decoder verwenden unverändert den normalen FIR-Pfad.
- Bei Wizball wurde zusätzlich eine falsche Erkennung des Einschalt-DC-
  Pegels als Audiosignal behoben. Damit kann die vorhandene RAM-unter-ROM-
  Kompatibilitätsprüfung auch beim neuen reSID tatsächlich greifen.
- Zusätzliche SID-Instanzen erhöhen CPU-Aufwand; Windows-Echtzeitlast
  wurde nicht gemessen. Keine Änderung der externen reSID-Quellen,
  Projektdateien, WaveOut-Konfiguration, Knöpfe oder übrigen Decoder.

Linux-Prüfungen: 36 Titel-/Modell-/Audiofälle mit Stereo- und Mono-
Vergleich (100% Mono samplegenau zur ungeteilten Referenz), davon
Wizball bei allen sechs Einstellungen im Transparent-ROM-Modus. 48
PCM-Prüfsummen gegen die unveränderte vorige Mono-Version (ohne den
korrigierten Wizball-Fall), identisch. Zwölf synthetische Einzelstimmen-
Tests (beide Chipmodelle, Filter ein/aus, drei Stimmen), richtige
Stereorichtung. Sechs synthetische Digi-Fälle und 54 Afterburner-
Konfigurationen erfolgreich gerendert, 18 Adapter- und 24 bisherige
Sidplay-Fälle bestanden. FIR-Mitte/Seite wurde anschließend für die
identische ganzzahlige Darstellung im FIR-Verlauf optimiert; der
Stereo-/Mono-Matrix- und Adaptertest wurden damit erneut bestanden.
Kein nativer Windows-/MSVC-Build, kein vollständiger Hörtest.

## Rambo / Ocean Loader: initialer SID-Lautstärkewert

Die PSID-Umgebung der vorhandenen 6510-Emulation setzt beim MPU-Reset
D418 auf 0x0f (volle Masterlautstärke, kein Filter). Die bisherige
reSID-Anbindung setzte nur den Chip zurück, ohne diesen Registerwert
zu übernehmen. Rambo (Subsong 1) und oceanloa.dat blieben dadurch
stumm, obwohl die Musikroutinen Stimmen programmieren. Nach dem
reSID-Reset übernimmt sidEmuReset nun den D418-Wert der vorhandenen
Emulation. Das gilt für den Hauptchip und beide Stereo-Instanzen;
spätere Registerschreibzugriffe funktionieren wie bisher. Kein
Dateinamen-Sonderfall, kein Wechsel auf Sidplay. Sidplay unverändert.

Linux-Tests: 24 synthetische Startlautstärke-Fälle (beide Chipmodelle,
Mono/Stereo, alle sechs Audioeinstellungen), vorheriger Code scheitert
am neuen Test. Alle 23 Rambo-Subsongs und oceanloa.dat bei sechs
Audioeinstellungen (144 Fälle, je knapp eine Sekunde PCM nach FIR).
Alle 38 PSID-Dateien der bereitgestellten Sammlung lieferten im
jeweiligen Standard-Subsong bei 44,1 kHz/4x ein wechselndes Signal
(vorher 36/38). 36 reSID-Matrixfälle, 12 Stereo-Einzelstimmenfälle,
24 Sidplay-Fälle, 18 Adapterfälle und 6 synthetische Digi-Fälle bestanden.
Der längere Afterburner-Matrixtest wurde wegen Zeitlimit nicht vollständig
verifiziert. Keine vollständigen Hörtests, kein nativer Windows-Build.
Die bereitgestellten Musikdateien sind nicht zusätzlich im ZIP enthalten.

## reSID: Sanfter Titelstart gegen Einschaltknacken

Der reSID-Analogpfad kann beim Start einen starken Einschwingtransienten
liefern. Nur im reSID-Playerpfad werden die ersten 20 ms des fertig
heruntergerechneten Stereo-PCM mit einer Smoothstep-Huellkurve von 0 auf
100 Prozent eingeblendet (882 Frames bei 44,1 kHz, 960 bei 48 kHz).
Mitte und Seite erhalten denselben Faktor. Kein Preroll, keine zusaetzliche
Pufferung, keine ausgelassenen Samples, keine Aenderung am Chipmodell,
FIR oder an der Lautstaerkeinitialisierung. Der Fade beginnt bei jedem
neuen Titel/Subsong erneut; Pause/Fortsetzen startet ihn nicht erneut.
Sidplay und die anderen Decoder bleiben unveraendert. Kein Fade-out bei
Abbruch; die WaveOut-Uebergangslogik bleibt unveraendert.

Linux: tests/resid_start_fade_regression.cpp vergleicht den echten
Playeradapter mit dem unveraenderten Decoder/FIR-Referenzpfad. 48 Faelle
(Commando, Lightforce, Rambo, Afterburner; 6 Audioeinstellungen, beide
SID-Decoder), erster PCM-Frame bei reSID null, nach 20 ms bitgleich;
Sidplay durchgehend bitgleich. Groesster Absolutpegel in den ersten
2 ms ueber diese Faelle: 12567 -> 315. 18 bisherige Adapterfaelle
ebenfalls bestanden. Native Windows-Ausgabe und Hoertest nicht geprueft.
