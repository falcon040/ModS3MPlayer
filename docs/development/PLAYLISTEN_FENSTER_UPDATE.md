# Playlisten-Fenster rechts neben dem Player

> The later [Compact List update](PLAYLIST_COMPACT_LIST_UPDATE.md) replaces the fixed row height/font with adaptive compact geometry; the behavior and right-side positioning below are retained.

## Bedienung

- **Klick auf den Dateicounter** unten rechts (`aktuell / gesamt`): Öffnet oder schließt die Playliste.
- Die Playliste ist ein separates, abgerundetes Glasfenster **rechts neben dem Player**, mit demselben Farbverlauf, Rahmen und Verdana-Schriftbild wie das vorhandene `i`-Fenster.
- Das Fenster ist **genau so hoch wie das Playerfenster** (50%, 70%, 100%) und hat **keine Scrollbalken**.
- Mit dem **Mausrad** werden je Raste drei Titel gescrollt. Die Liste beginnt beim Öffnen in der Nähe des aktuellen Titels.
- **Klick auf einen Titel**: Das Fenster schließt sich und genau dieser Playlist-Eintrag wird sofort abgespielt (auch aus Pause bzw. Idle). Die bestehende Worker-Stopp-/Startlogik und die schnelle Audio-Vorpufferung bleiben erhalten.
- Aktueller Titel und Mauszeile werden dezent hervorgehoben. Zu lange Dateinamen werden mit Auslassungspunkten angezeigt.
- Erneuter Klick auf den Dateicounter, Escape, Klick auf eine andere Playerfunktion oder Deaktivieren des Players schließen die Liste.
- Funktioniert unverändert für normale Musikdateien, RAM-ZIP-Einträge, XM, SID/DAT und die übrigen eingebundenen Decoder.

## Technische Änderungen

- `src/main.cpp`: Neues `ModS3mPlaylistGlassPopup`, eigenes Win32-Fenster (GDI+, layered) und `UiAction::Playlist`; keine Veränderung an Abspiel-Decodern oder Wellenformen.
- `src/playlist_popup_model.h`: Separat testbare Fenster-/Scroll-/Trefferlogik; berücksichtigt bis zu 5000 Titel.
- `tests/playlist_popup_regression.cpp`: Native, portable Grenzfalltests.
- `ModS3MPlayer.vcxproj` und `.filters`: Neuer Header eingetragen.

## Prüfung

`c++ -std=c++17 -Wall -Wextra -Werror -Isrc tests/playlist_popup_regression.cpp -o playlist_popup_regression && ./playlist_popup_regression`

Die Win32-GUI muss zusätzlich in Visual Studio 2022 (Release | x64) erstellt und visuell geprüft werden; hier ist keine MSVC-/Windows-GUI-Laufzeit verfügbar.

## Korrektur: Dateinamen exakt untereinander

- Die Positionsnummern werden in einer **eigenen, rechtsbündigen Spalte** gezeichnet.
- Alle Dateinamen beginnen in einer **festen, linksbündigen Spalte**. Die Breite
  der Nummernspalte wird einmal anhand der höchsten Playlist-Nummer berechnet.
- Damit stehen die Namen auch beim Übergang von 9 auf 10 bzw. 99 auf 100 genau
  untereinander. Lange Namen behalten die Auslassungspunkte.
- Die Fensterabmessungen, Glasoptik, Hervorhebung, Mausrad- und Klickbedienung
  wurden nicht geändert.
- `tests/playlist_popup_regression.cpp` prüft jetzt zusätzlich Spaltengeometrie
  für mehrere Fensterbreiten und ein- bis vierstellige Nummern.

## Inhaltsabhängige Breite

- Statt der festen 240–370 Pixel wird die rechte Fensterkante anhand der
  tatsächlich sichtbaren Dateinamen (GDI+-Glyphenmessung) mit 12 Pixel
  rechtem Textabstand berechnet. Die Nummernspalte bleibt ausgerichtet.
- Die Breite folgt dem aktuellen sichtbaren Ausschnitt beim Scrollen und
  beim Titelwechsel; bei unverändertem Ausschnitt bleibt die Messung im Cache.
- Auf begrenzter Monitorbreite werden lange Namen weiterhin mit Ellipsen
  gekürzt. Position rechts, Fensterhöhe, Schriftgröße und Bedienung bleiben.
- Portable Tests decken die kompakte Fensterhöhe und Breitenberechnung ab;
  eine native Windows-/GDI+-Sichtprüfung ist weiterhin erforderlich.
