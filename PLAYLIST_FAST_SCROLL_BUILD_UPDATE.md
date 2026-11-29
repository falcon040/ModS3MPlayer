# Playlist-Schnellscrollen und Buildnummer

Basis: ModS3MPlayer_VS2022_GME_KSS_Y8950_4Scopes.zip.

- Normales Mausrad: unverändert 3 Titel pro Rastung.
- Rechte Maustaste halten + Mausrad: 30 Titel pro Rastung (10x). Beide Richtungen; Begrenzung am Listenanfang/-ende. Die Windows-Tastenmaske MK_RBUTTON wird bei jeder WM_MOUSEWHEEL-Nachricht ausgewertet, auch bei der vorhandenen Weiterleitung vom Hauptfenster. Kein rastender Modus. Teilimpulse hochauflösender Mausräder werden wie bisher gesammelt. Die beim vollständigen Impuls gemeldete Tastenmaske bestimmt den Schritt.
- Die gewählte Musik wird nicht verändert. Linksklick, dynamische Listenbreite und alle anderen Mausfunktionen bleiben erhalten.
- Audio Engine Infos: kleinerer dezenter Zusatz „· Build JJMMTT.HHMM“, aus __DATE__ und __TIME__ beim Kompilieren von main.cpp. GDI+-Breitenberechnung berücksichtigt Titel, Buildnummer und Status. Beispiel: Build 261127.2048. Ein vollständiger Rebuild aktualisiert den Zeitstempel; inkrementelle Builds ohne Neukompilierung von main.cpp behalten ihn. Builds in derselben Minute können dieselbe Kennung tragen.
- Keine Änderungen an Audiopfad, GME/KSS, Decodern, Ressourcen, Compileroptionen oder Projektstruktur.

## Geänderte Dateien
src/main.cpp, src/playlist_popup_model.h, src/audio_info_model.h,
tests/playlist_popup_regression.cpp, tests/audio_info_model_regression.cpp.

## Prüfungen
Portable C++17-Regressionen unter Linux, jeweils mit -Wall -Wextra -Werror:
- Playlist: bestehende Navigation, Breitenberechnung, Schnellmodus in beiden Richtungen, Rückkehr zum Normalmodus, Listenbegrenzungen (bis 5000 Titel), Teilimpulse: bestanden.
- Audio-Info: Datumsformatierung aller zwölf Monate, einstellige Tage, Jahreswechsel, ungültiger Zeitstempel, 156 Codec-/Audiokonfigurationen und 36 weitere SidplayFP-Chipkonfigurationen: bestanden.
- SLN: vier Projekte, übereinstimmende GUIDs, XML-Namespaces, Dateireferenzen und vorhandene Filters geprüft. Das SidplayFP-Projekt besitzt bereits in der Ausgangsversion keine eigene .filters-Datei (optional für Visual Studio); unverändert belassen.
- Alle nicht ausdrücklich geänderten Archiveinträge werden byteidentisch übernommen. ZIP-CRC-Prüfung nach Erstellung.

Nicht ausgeführt: nativer Windows-/MSVC-Build, tatsächliche Mausbedienung und visuelle GDI+-Prüfung. Keine neuen Audio-Hörtests; Audioquellen unverändert.
