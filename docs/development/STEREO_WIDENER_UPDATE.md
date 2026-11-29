> Historical reference only: StereoWidener was removed in the DSP suite update. See DSP_SUITE_UPDATE.md.

# StereoWidener – ModS3MPlayer (28.11.2026)

Basis: `ModS3MPlayer_VS2022_OpenMPT_Extended_Tracker_Release.zip`.

## Bedienung

Im vorhandenen „...“-Menü lautet die Reihenfolge von oben nach unten:

1. Deckkraft
2. Waveform-Tempo
3. Audiopuffer
4. Stereo / Mono
5. StereoWidener

Die beiden Stereo-Regler stehen direkt untereinander am Ende des Menüs.
Die Anzeige des StereoWideners lautet bei 0 % „Aus“, sonst 1–100 %.
Mausklick, Ziehen, Loslassen, Capture-Verlust und Pfeiltasten nach Auswahl
verwenden dieselbe Bedienlogik wie die anderen Regler. Der Startwert ist 0 %;
der Wert bleibt bei Titel-, Codec- und Audioformatwechseln während derselben
Programmsitzung erhalten. Keine neue Persistenz auf Datenträger. Hauptfenster,
360 × 228 logische Pixel des Menüs, Skalierung und Zahnradmenü bleiben gleich.

- 0 %: echter Bypass. Der bisherige Ausgabepfad einschließlich eingestelltem
  Stereo/Mono-Crossfeed und Lautstärke ist unverändert. Kein Sample wird durch
  den neuen DSP geschrieben und keine Dekorrelation wird berechnet.
- 1–100 %: kontinuierliche räumliche Erweiterung; zunächst dominiert die
  Velvet-Noise-Dekorrelation, mit steigender Stärke nehmen Allpass-Anteil und
  Erweiterung des vorhandenen Seitensignals zu. 100 % ist die maximal vorgesehene
  Kombination, kein Wechsel zwischen abrupten Presets.
- Der Stereo/Mono-Regler bleibt unabhängig. Bei 100 % Mono hat er Vorrang;
  der Widener wird umgangen. Bei höherem Crossfeed wird die zusätzliche Breite
  entsprechend reduziert. Für maximale Breite Stereo/Mono auf 0 % stellen.

## Herkunft und eigenständige Anpassung

Benutzervorlage: StereoWidener 0.0.2 von Orchisama Das (CC0-1.0).
`third_party/stereowidener/` enthält die Original-Lizenz, README und die
optimierten Filterkoeffizienten. Die eigenständige C++17-Implementierung in
`src/stereo_widener.h` adaptiert die sparse convolution aus VelvetNoise.cpp /
DelayLine.cpp, das Allpass-Poldesign aus AllpassBiquadCascade.cpp und die
Butterworth-Hochpassformel aus ButterworthFilter.cpp. Die bereitgestellten
Filterkoeffizienten werden auf 14 verzögerte Taps pro Kanal reduziert (direkten
gegenphasigen Tap entfernt), energienormiert und bei 44,1 kHz zeitlich skaliert.
Allpass: 8 Biquads pro Kanal (Original: 200), unabhängige deterministische
Seeds, Anpassung der Pole von 48 auf 44,1 kHz über die bilineare Transformation.
Die zwei Dekorrelationen werden kombiniert, nicht als VST geladen.

Eigene Ergänzungen: einseitig ausschließlich in das Differenzsignal eingreifende
Addition D (L+D / R-D), 180-Hz-Butterworth-Hochpass zweiter Ordnung im neuen
Seitensignal, kontinuierliche Transientenabschwächung (schnelle und langsame
Hüllkurve, 1-ms-Attack/70-ms-Release der Effektabsenkung), 20-ms-Stärkeglättung
bei aktiven Einstellungen, Begrenzung nur des Zusatzsignals anhand des
verfügbaren Headrooms einschließlich Lautstärke bis 120 %. Der 0-%-Bypass
und der 100-%-Mono-Bypass sind sofort wirksam ab dem nächsten verarbeiteten
Block, ohne Ausblendung; bereits an WaveOut übergebene Blöcke werden wie bisher
abgespielt. Der trockene Mono-Anteil bleibt bis auf Float32-Rundung erhalten;
der bestehende Limiter / PCM16-Quantisierung kann ihn wie bisher beeinflussen.
Es wird kein Rauschsignal zur Musik addiert.

Nicht bitidentisch zum Original-Plug-in: keine JUCE- oder VST-Abhängigkeit,
keine getrennten Benutzerparameter für zwei Frequenzbänder, keine umschaltbare
Linkwitz-Riley-/Butterworth-Frequenzweiche, kein HRTF oder Raumhall. Stattdessen
auf kompakten CPU-Aufwand, Mono-Kompatibilität und einen Regler ausgelegte
Kombination der beiden im C++-Plug-in vorhandenen Dekorrelationsverfahren.

## Audiointegration

Decoder -> bestehender FIR -> Float32 FIFO -> bestehender Stereo/Mono-Mixer ->
StereoWidener -> Lautstärke -> bestehende Endbegrenzung -> PCM16/Float32 WaveOut.
FFT zeichnet wie bisher die tatsächlich ausgegebenen Samples auf, jetzt
inklusive Effekt; die vier Decoder-Waveforms bleiben unverändert. DSP arbeitet
bei 44,1 / 48 kHz, unabhängig von Decoder-OS. Kein zusätzlicher Thread und keine
Heap-Allokation im DSP. Alle Zustände werden unter dem bestehenden Pump-Mutex
bei PrepareForPlayback sowie bei Geräte-Neukonfiguration zurückgesetzt; Pause
behält den Zustand. Idle-Audio wird nicht bearbeitet. Keine Änderungen an
Decoderquellen, FIR, FIFO-Größen, WinMM-Format oder Compileroptionen.

## Neue Prüfungen (Linux/GCC)

- `tests/stereo_widener_regression.cpp`: beide Ausgaberaten, fünf aktive
  Reglerwerte, bitgenauer Bypass, Mono-Summe, Bassschonung (40 Hz), Headroom
  bis 120 % Lautstärke, Blockgrenzen, Impulsabklingen, Reset und NaN-Eingabe.
  Auch mit AddressSanitizer und UndefinedBehaviorSanitizer ausgeführt.
- `tests/stereo_widener_waveout_regression.cpp`: 108 Kombinationen aus 12
  Audioeinstellungen, 3 Widener-Werten (0/50/100) und 3 Mono-Werten (0/50/100).
  Vergleich der finalen Samples im FFT-Ring mit DSP-Referenz, Pause/Stop/Reset.
- Bestehende `spectrum_waveout_regression.cpp` (12 Einstellungen) und
  `pcm_volume_waveout_mock.cpp` erneut erfolgreich.
- Protokolle: `tests/stereo_widener_testlogs/`.

Beispiel 997-Hz-Monosinus bei 48 kHz, 0 % Crossfeed: Korrelation 1.0 im
Bypass, 0.977 bei 50 % und 0.822 bei 100 % nach Einschwingen. Kein Maß für
eine allgemeine subjektive Klangverbesserung; abhängig von Frequenz und Musik.
Bei 40 Hz liegt der gemessene zusätzliche Seiten-RMS bei 100 % deutlich
unter dem 997-Hz-Test (0.00395 statt 0.14291 bei gleichen Eingangspegeln).

Nativer VS2022-/MSVC-Build, tatsächliche GUI-Darstellung, Hörvergleich und
CPU-Messung auf alter Hardware wurden nicht durchgeführt. Die Tests belegen
Signalverarbeitung und den simulierten WaveOut-Pfad, keine Hardwarevalidierung.
