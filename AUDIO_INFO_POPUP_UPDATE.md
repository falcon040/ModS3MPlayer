# Technisches Audio-Infofenster

Basis: `ModS3MPlayer_VS2022_Float32_Zahnrad_Kompakt.zip`.

- Rechtsklick auf „i“ öffnet/schließt ein separates, nicht aktivierendes
  GDI+-Glass-Fenster. Linksklick auf „i“ behält die bisherige Modulinformation.
  Der vorhandene Rechtsklick auf den Subsong-Knopf bleibt unverändert.
- Zwei kompakte Textspalten ohne Steuerelemente: links Decoder, native
  Auflösung, Konvertierung, Render-Samplerate und FIR; rechts gemeinsamer
  Float32-Pfad, Stereo/Mono, Gain, Clipping, Dither und Puffer.
  Unten steht die tatsächlich geöffnete WaveOut-Konfiguration samt Datenrate.
- Beide Spalten werden unabhängig mit denselben GDI+-Schriften gemessen,
  die auch zum Zeichnen verwendet werden. Breite/Höhe richten sich nach dem
  Inhalt; GUI-Skalierung und Transparenz werden übernommen. Die Platzierung
  erfolgt bevorzugt rechts neben dem Player, bei Platzmangel links, darunter
  oder darüber und bleibt innerhalb des Monitor-Arbeitsbereichs.
- Automatische Aktualisierung über den vorhandenen UI-Timer, nur bei
  geändertem Anzeigeinhalt neues Layout. Keine Zugriffe auf Decoder-Interna
  vom GUI-Thread; Identität des laufenden Workers wird beim Start gespeichert.
  Bei Stop/Wechsel werden bis zum Abschluss die alten laufenden Einstellungen
  angezeigt, danach die neue Konfiguration. Ohne Wiedergabe ist dies markiert.
- Das Fenster bleibt bei der Bedienung des Zahnrad-/Slider-Menüs und bei
  Titelwechseln offen. Schließen: erneuter Rechtsklick auf „i“, Escape,
  Klick auf freie Playerfläche, Öffnen der Modulinfo/Playlist oder Deaktivierung
  der Anwendung.
- Keine Soundkarten-Featureabfrage. Ist WaveOut nicht geöffnet oder fehlgeschlagen,
  steht dies ausdrücklich im Fußbereich; die gewünschte Konfiguration wird
  nicht als tatsächlich geöffnetes Ausgabeformat ausgegeben.
- UADE: 8x gewählt, 4x effektiv, Ultra/641 Taps. Die native Auflösung von
  NSP MOD und OpenMPT bleibt Float32; andere Decoder PCM16 -> Float32.
- Audioverarbeitung, alle Codecs, die Standardwerte 44,1 kHz/16 Bit/4x und
  das kompakte Zahnrad-Menü bleiben unverändert.

## Änderungen

`src/main.cpp`: neues Popup, GDI+-Messung/Rendering, Mausereignisse und
Lebenszyklus. `src/audio_info_model.h`: portables Anzeigemodell.
`src/audio_waveout.h`: vorhandene Pufferkonstanten für Anzeige zugänglich
(keine Änderung der Werte oder der Audiologik). VS-Projekt/Filter ergänzt.

## Durchgeführte Prüfungen (Linux)

- `tests/audio_info_model_regression.cpp`: 108 Codec-/Audio-Konfigurationen,
  UADE-Cap, Anzeige der nativen Auflösung, FIR-Taps gegen den realen
  ConfigurableDownsampler, Ausgabeformat, Datenrate, Puffer, geänderte
  Mix/Gain-Einstellungen, Leerlauf und nicht geöffneter Endpunkt: bestanden.
- `tests/audio_float_fir_regression.cpp`: 12 Kombinationen bestanden.
- `tests/audio_float_waveout_regression.cpp`: 12 Mock-WinMM-Ausgabeformate,
  Float-Präzision, Mischung/Gain, Clipping und Fehlerfall: bestanden.
- VS-Projektdateien als XML und ZIP-Integrität geprüft.

Ein nativer MSVC-/Windows-Build und visuelle Laufzeitprüfung des neuen
GDI+-Fensters wurden in dieser Linux-Umgebung nicht durchgeführt.
