> Historical reference only: StereoWidener was removed in the DSP suite update. See DSP_SUITE_UPDATE.md.

# Menüreihenfolge StereoWidener (28.11.2026)

Basis: ModS3MPlayer_VS2022_StereoWidener.zip.

Reihenfolge: Deckkraft, Waveform-Tempo, Audiopuffer, Stereo / Mono, StereoWidener.
Nur src/main.cpp (Layout, Zeichen- und HitTest-Reihenfolge) und Dokumentation geändert.
Popup 360 × 228, 43 px Zeilenabstand, Wertebereiche, Setter, Maus-/Tastaturbedienung und Audio-DSP unverändert.

Statische Prüfung: fünf Layoutpositionen, Zeichnungsreihenfolge, HitTest-Zuordnung korrekt; 30 simulierte Zeilen-/Schieberklicks bei 50/70/100 % korrekt. Die bestehende 1-px-Überlappung der Trefferrechtecke wird weiterhin zugunsten der oberen Zeile aufgelöst.
Keine neuen Audiotests und kein nativer Windows-/MSVC-Build; tatsächliche GUI-Darstellung nicht geprüft.
