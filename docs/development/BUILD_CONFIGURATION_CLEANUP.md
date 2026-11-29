# Build-Konfigurationen – Rückkehr zu Debug und Release

Basis: ModS3MPlayer_VS2022_OpenMPT_Extended_Tracker.zip.
Auf Nutzerwunsch wurde RELEASE-OPT entfernt (kein beobachteter Nutzen, EXE laut Nutzer mehr als 1 MB größer).

- Haupt-Solution und vier VCXPROJ-Dateien: ursprüngliche Debug-/Release-Konfigurationen aus MikMod_MSVC_C4703_Fix wiederhergestellt.
- OpenMPT-Projekt: alle neun zusätzlichen Übersetzungseinheiten des Extended-Tracker-Updates erhalten (78 C++-Dateien insgesamt).
- Win32 (Solution x86) und x64 bleiben verfügbar. Keine neuen Compilerflags oder Änderungen an Toolset, Audio- oder Decoderquellcode.
- RELEASE_OPT_BUILD.md entfernt; aktuelle Build-Angabe in OPENMPT_EXTENDED_TRACKER_UPDATE.md berichtigt. Historische Basisangabe bleibt erhalten.

Prüfung: ZIP-CRC, XML, Solution-GUIDs und Konfigurationszuordnungen, Projektverweise, OpenMPT-Quelldateiliste und bytegenaue Übereinstimmung aller nicht geänderten Dateien. Kein nativer MSVC-Build, keine neuen Audiotests oder EXE-Größenmessungen. Die vorher fehlende optionale SidplayFP-Filterdatei wurde nicht verändert.
