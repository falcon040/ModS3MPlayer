# SC68 – MSVC C4996 fix

Basis: ModS3MPlayer_VS2022_SC68_Float32.zip.

Alle 15 im Screenshot gemeldeten CRT-Aufrufe in api68.c wurden ersetzt (begrenztes snprintf, memcpy/memmove mit bekannter Länge, vorhandenes strdup68 und strerror_s unter MSVC). Weitere alte CRT-Aufrufe in neun SC68-Dateien wurden ebenfalls bereinigt, einschließlich der Dateideskriptorfunktionen mit MSVC-Namen. Nur die beiden getenv-Aufrufe behalten eine einzelne lokale C4996-Ausnahme, um die Semantik der CRT-eigenen Rückgabepointer beizubehalten. Keine globalen Warnungsabschaltungen oder Projektoptionen geändert. Der zlib-spezifische gzip68-Pfad ist im eingebetteten Player weiterhin deaktiviert.

Linux CMake Release: sc68_smoke, sc68_high_rates, sc68_float32 jeweils erfolgreich. Vollständige Standard-/Fehlerausgaben aller drei Testprogramme sind bytegleich mit den Ausgaben der unveränderten Ausgangsbasis (196, 31, 97 Zeilen). Der native MSVC-Build konnte hier nicht ausgeführt werden. Die 75 im Screenshot ausgeblendeten Warnungen sind nicht einzeln bekannt.

Keine Änderungen an Synthese, Oversampling, Float32-Audiopfad, Codec-Prioritäten, UI oder DSP.
