> Historischer Stand: StereoWidener wurde durch die DSP-Suite ersetzt. Siehe DSP_SUITE_UPDATE.md.

# Audio Engine Infos – kompakte Spalten (28.11.2026)

Basis: ModS3MPlayer_VS2022_StereoWidener_Audio_Info.zip.

Die gesamte Rubrik AUDIO BUFFER (Überschrift und drei Wertezeilen) steht nun links unter FIR DOWNSAMPLING. Rechts stehen PROCESSING und STEREOWIDENER. Die Reihenfolge innerhalb der Rubriken, alle Texte und Werte, Kopf- und Fußzeile, Schriftgrößen, Abstände, Farben und die automatische GDI+-Vermessung bleiben unverändert. Keine Änderung an DSP, Decoder, Hauptfenster oder Menü.

Bei 100 % UI-Skalierung beträgt die berechnete Höhe der Inhaltszeilen ohne Titel links 375 und rechts 394 logische Pixel statt 279 und 495. Damit reduziert sich die Gesamthöhe bei offenem WaveOut-Gerät rechnerisch von 617 auf 516 logische Pixel. Decoderabhängig ergeben sich 24–101 logische Pixel weniger Höhe; die Breite wird weiterhin anhand der tatsächlichen Texte ermittelt.

Portable Modelltests mit GCC C++17: 2.880 StereoWidener-Fälle, 192 Codec-/Audioeinstellungen, 36 SidplayFP-Chipkonfigurationen sowie ein gesonderter Vergleich mit dem unveränderten Basismodell über 11.016 Kombinationen (alle Felder und Werte identisch, geringere maximale Spaltenhöhe). Kein neuer Audiotest, kein nativer MSVC-Build und keine tatsächliche GDI+-Darstellungsprüfung unter Windows.

Geändert: src/audio_info_model.h, tests/audio_info_model_regression.cpp; neue Änderungsnotiz und Testprotokoll. Alle vier Solution-Projekte samt GUIDs und Quelldateiverweisen geprüft und unverändert übernommen. Die bereits in der Basis fehlende optionale sidplayfp.vcxproj.filters wurde nicht ergänzt.
