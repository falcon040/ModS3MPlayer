# DSP Suite / SoXR — ModS3MPlayer

Basis: ModS3MPlayer_VS2022_StereoWidener_Compact_Audio_Info.zip.
The previous StereoWidener implementation, coefficient files and live tests
are removed. Its earlier reports are historical and not current instructions.
All 14 codec families, their decoder cores and format priorities are retained.

## Bedienung

Rechtsklick auf das Zahnrad öffnet/schließt das neue DSP-Menü. Linksklick
öffnet weiterhin das bisherige Codec-/Audio-Menü. Das Hauptfenster bleibt
800 × 240 logische Pixel (50/70/100 %). Das separate DSP-Overlay nutzt den
linken Bereich, ohne die Kopfzeilen-Schaltflächen zu überdecken. Escape oder
Klick außerhalb schließt das Menü. Regler lassen sich ziehen; nach Anwahl
mit den Pfeiltasten fein verstellen. Einstellungen gelten für die Sitzung.

* Blackman / SoXR: Umschaltung der Downsampling-Engine. Blackman ist Standard.
* SoXR-Qualität: zyklisch 20/24/28/32 Bit Entwurfspräzision, Standard 28 Bit.
  Das ist keine effektive Audioauflösung. Ein-/Ausgabe Float32, Rechenkern Float64.
* SoXR-Phase: Linear / Intermediate (25 %) / Minimum (0 %); Standard Linear.
  SoXR-Qualität und Phase sind bei Blackman ausgegraut und gesperrt.
  Die zuletzt gewählten SoXR-Werte bleiben beim Umschalten erhalten.
* EQ: On/Off, zehn Frequenzbänder ±12 dB, Flat setzt die Bandwerte auf null.
* Preamp: unabhängig von EQ On/Off, −24 bis +12 dB, Standard 0 dB.
* Crystalizer: 0 (aus) bis 3 in 0,1-Schritten. Originale Audacious-Formel.
* Bauer BS2B: On/Off, Feed 1–15 dB, Cutoff 300–2000 Hz; kleinere Feed-dB-Werte
  bedeuten stärkeres Crossfeed. Presets Default 700 Hz/4,5 dB, C. Moy
  700 Hz/6 dB, J. Meier 650 Hz/9,5 dB. Kein Mono-zu-Stereo-Synthesizer.
* EQ, Crystalizer, Bauer und Preamp starten im neutralen/ausgeschalteten Zustand.
  Bei hohen positiven Verstärkungen kann die vorhandene Ausgangsbegrenzung
  eingreifen; Preamp zur Pegelreserve absenken. Kein automatischer Kompressor.
* Die Effektregler wirken während der Wiedergabe auf neu verarbeitete Blöcke.
  Parameteränderungen werden pro Paket über bis zu 20 ms geglättet. Bereits
  an WaveOut übergebene Blöcke können noch die alten Einstellungen enthalten.
* Resampler-/SoXR-Qualitäts-/Phasenwechsel startet den aktuellen Titel über
  den bestehenden Audio-Konfigurationspfad neu. Keine Seek-Funktion.
* Das ...-Menü hat wieder vier Regler: Deckkraft, Waveform-Tempo, Audiopuffer,
  Stereo/Mono. Rechtsklick auf i zeigt die neuen DSP-/Resampler-Einstellungen.

## Signalpfad

Decoder → ausgewählter Downsampler → Float32-FIFO → vorhandener Stereo/Mono-Mix
→ DSP Preamp → 10-Band EQ → Crystalizer → BS2B → Lautstärke/Begrenzung →
PCM16 oder IEEE Float32 WaveOut. FFT liest weiterhin den wirklichen finalen
Ausgabestrom. Alle Effekte sind bei neutralen Einstellungen bitgenau umgangen.
Blackman 81/321/1281 Taps und UADE Ultra 641 Taps bleiben erhalten.

SoXR 0.1.3: statischer, reduzierter CR64-Kern aus dem gelieferten Originalarchiv,
sieben C-Übersetzungseinheiten, ein Thread, keine zusätzlichen SIMD-/AVX-Kerne,
keine DLL. SoXR-Passband endet bei 19,4 bzw. 21 kHz, Stopband beginnt bei
22,05 bzw. 24 kHz. Oversampling und UADE 4x-Cap bleiben wie bisher. Kein
automatischer Rückfall auf Blackman bei Fehler.

SoXR liefert blockweise variable Ausgabemengen. Der gemeinsame Adapter stellt
für bestehende Decoder den bisherigen nominellen Frame-Vertrag mittels
4096 internen Transportframes sicher. WaveOut verwirft diese Transportframes,
nicht die echten Musikdaten; die restlichen Samples werden bei Drain geflusht.
Die Transportframes sind NICHT hörbare Nullsamples. Der Decoder hat damit
zusätzlichen Vorlauf (4096 Outputframes, ca. 85–93 ms), dazu kommt die vorhandene
FIFO-/WaveOut-Pufferung. Das ist keine Messung der tatsächlichen Gerätelatenz.
Die endgültige Ausgabeframezahl ist floor(inputFrames/OS). Bereits vorhandene
Ausgabefades bei SID, AtariAudio, StSound und GME werden im SoXR-Pfad auf die
tatsächliche Ausgabeposition angewandt. Bei SidplayFP Multi-SID werden die zwei
Mischscopes aus dem echten SoXR-Ausgang abgegriffen. Nur diese fünf
Wiedergabeadapter enthalten dazu kleine Anpassungen; keine Emulations- oder
Formatloader-Änderung. Andere Stimmenscopes behalten den bisherigen Quellabgriff.

## Prüfungen

Linux GCC/G++, portable Tests und WinMM-Mock. Keine native Windows-/MSVC- oder
GDI+-Prüfung, keine neuen vollständigen Musik-/Hörtests sämtlicher Codecs und
keine neue CPU-Messung auf alten Rechnern. Protokolle: tests/dsp_suite_testlogs/.

* SoXR: 72 Kombinationen (2 Raten × 3 OS × 4 Präzisionen × 3 Phasen),
  variable Eingabeblockgrößen, endliche Samples und korrekte Framezahl nach Flush.
* SoXR/WaveOut: 48 Kombinationen (2 Raten × 3 OS × 2 Bits × 2 Längen × 2
  Effektzustände), vollständige Ausgabe ohne Transportpräfix, Zeit und direkter
  SoXR-Referenzvergleich (Float-Toleranz 1e-6; PCM16 maximal 1 LSB).
* DSP: 114 Referenzfälle (Originalformeln für EQ/Crystalizer; BS2B gegen die
  installierte libbs2b, Toleranz 1e-6; neutraler Bypass, Blockgrenzen), ebenfalls
  unter ASan/UBSan bestanden.
* 12 bisherige Float-FIR-, 12 WaveOut- und 12 FFT/WaveOut-Konfigurationen.
* Info-Modell: 3456 neue DSP-/Resampler-Konfigurationen, 192 bisherige
  Codec-Konfigurationen, 36 SidplayFP-Chip-Konfigurationen.

## Reproduktion (Linux)

    mkdir -p /tmp/soxr-build
    for f in soxr data-io dbesi0 filter fft4g64 cr cr64; do
      gcc -std=gnu99 -O2 -DSOXR_LIB -c third_party/libsoxr/$f.c -o /tmp/soxr-build/$f.o
    done
    ar rcs /tmp/soxr-build/libsoxr.a /tmp/soxr-build/*.o
    g++ -std=c++17 -O2 -Isrc -DMODS3M_ENABLE_SOXR tests/soxr_stream_regression.cpp /tmp/soxr-build/libsoxr.a -o /tmp/soxr_stream
    /tmp/soxr_stream
    g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc -DMODS3M_ENABLE_SOXR tests/soxr_waveout_regression.cpp src/audio_waveout.cpp /tmp/soxr-build/libsoxr.a -o /tmp/soxr_waveout
    /tmp/soxr_waveout
    g++ -std=c++17 -O2 -Isrc -DTEST_REFERENCE_BS2B tests/audio_dsp_regression.cpp -l:libbs2b.so.0 -o /tmp/dsp_ref
    /tmp/dsp_ref

## Lizenzen

SoXR LGPL-2.1-or-later, Originaltexte im third_party/libsoxr-Verzeichnis.
Bei statischer Distribution LGPL-Quellcode-/Relinking-Anforderungen beachten.
Audacious EQ und Crystalizer sowie BS2B: Originalhinweise und Herkunft unter
third_party/audacious_dsp. Die bereits bekannten Fremdrechte des bisherigen
Gesamtprojekts (UADE-Replayer, Musikdateien, VGM-Kerne) sind damit nicht geklärt.
