# SC68 – MSVC C4996 getenv fix

Basis: ModS3MPlayer_1.3.1_SC68_MSVC_C2198_Fix.zip.

MSVC meldete C4996 in init68.c:67 trotz lokaler warning(suppress:4996)-Direktive. Beide noch vorhandenen getenv-Aufrufe (init68.c und option68.c) benutzen unter MSVC jetzt _dupenv_s, ohne Warnungsunterdrückung oder Projektänderung. Init68 besitzt die abgerufenen Strings und gibt sie nach der Pfadverarbeitung frei. Option68 hält den letzten abgerufenen String bis zur nächsten Abfrage bzw. option68_shutdown; der Rückgabewert ist geliehen, wie im API-Header beschrieben. Fehlende Variablen und CRT-Fehler ergeben NULL. Der Nicht-MSVC-Pfad bleibt funktional gleich. Keine Änderungen an Codecs, Audio, Versionsnummer oder GUI.

Prüfungen: Linux CMake Release erfolgreich; sc68_smoke, sc68_high_rates, sc68_float32: 3/3 bestanden. GCC-C11-Kompilierung beider geänderter C-Dateien mit _MSC_VER/WIN32 und _dupenv_s-Mock, ASan/UBSan für beide Dateien und Testprogramm: HOMEDRIVE/HOMEPATH, HOME, wiederholte Optionsabfragen, leere/fehlende Variable, CRT-Fehler und Shutdown erfolgreich. Test: sh third_party/sc68/tests/run_msvc_env_mock.sh /path/to/sc68/build. Kein nativer MSVC-Build; der Mock ersetzt die echte Windows-CRT und Registry.
