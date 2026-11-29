# Wiedergabefehler `7rsi rise up.mod` – Analyse und Korrektur

**Ursache:** Das Modul ist ein historisches 15-Sample-SoundTracker-MOD (STK/M15).
Es enthält **keine** ProTracker-Kennung `M.K.` an Byte 1080. Die bisherige
minimale Engine registrierte nur `Load_mod.cpp` für spätere 31-Sample-MODs;
ältere 15-Sample-MODs wurden deshalb verworfen.

**Änderung:** Der Originaldecoder `soundlib/Load_stk.cpp` aus dem
mitgelieferten OpenMPT 0.8.10 wurde wieder aufgenommen; die Formatliste in
`soundlib/Sndfile.cpp` lautet nun S3M, MOD, STK. STK gehört zur MOD-Familie
und meldet `MOD_TYPE_MOD` zurück. Die reduzierte Bibliothek verwendet weiterhin
keinen XM-, IT- oder sonstigen fremden Moduldecoder.

**Regression:** `tests/fixtures/7rsi_rise_up_15sample.mod` entspricht der
vom Benutzer hochgeladenen Beispieldatei. `tests/openmpt_lite_regression.cpp`
prüft bei Angabe eines dritten Modulpfads auch M15. Die Datei wird als MOD,
nicht als S3M erkannt. Audioausgabe und Dauer wurden geprüft.

**Native Prüfungen:** 63/63 CPP-Dateien kompiliert, Link erfolgreich,
31-Sample-MOD, S3M und M15 bei 88.200, 176.400, 352.800, 96.000, 192.000
und 384.000 Hz getestet. M15 erzeugt bei allen sechs Einstellungen PCM-Audio.
Die gemeldete Länge des Beispielstücks beträgt ca. 249,36 Sekunden.

**Windows-Status:** Projektdateien geprüft; ein vollständiger Windows-/MSVC-
Build und interaktive Wiedergabe stehen noch aus.

**Build:** `ModS3MPlayer.sln` in Visual Studio 2022 öffnen, `Release | x64`
oder `Release | x86` wählen und die Projektmappe neu erstellen.
