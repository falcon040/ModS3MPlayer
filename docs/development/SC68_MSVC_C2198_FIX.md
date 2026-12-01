# SC68 – MSVC C2198 fix

Basis: ModS3MPlayer_1.3.1_SC68_Merged.zip.

In api68.c fehlte im MSVC-spezifischen Fehlerzweig bei fehlgeschlagener PCM-Pufferallokation das dritte Argument von error_add. Der Fallback übergibt jetzt einen Formatstring und einen statischen Fehlertext. Bei erfolgreichem strerror_s wird error_addx verwendet, damit der Fehlertext in den Instanzpuffer kopiert wird und nicht auf einen lokalen Stackpuffer verweist. Die lokale Nachricht ist auf ERRMAX-1 begrenzt, damit auch der Zeilenumbruch in den Fehlerpuffer passt.

Tests: Linux CMake Release, sc68_smoke, sc68_high_rates, sc68_float32: 3/3 bestanden. Separater Clang-C11-Test des originalen korrigierten MSVC-Zweigs und der echten error_add/error_addx-Funktionen mit CRT-/Logging-Stubs, -Werror und ASan/UBSan: beide Fehlerpfade bestanden. Kein nativer MSVC-Build. Keine Änderungen an der Audiowiedergabe, Projektoptionen oder Versionsnummer.
