# MikMod – MSVC C4703 / LNK1257

Basis: ModS3MPlayer_VS2022_MikMod_Float32_Integration.zip.

In `Player_LoadGeneric_internal()` (`third_party/libmikmod/playercode/mloader.c`) war `mf` nicht initialisiert. MSVC meldete C4703 am Kopieren der Modulstruktur (ursprüngliche Zeile 608); LNK1257 trat bei der anschließenden Codegenerierung auf.

`mf` wird mit NULL initialisiert. Die Reservierung erfolgt weiterhin nur bei erfolgreichem Laden; die nachfolgende explizite NULL-Prüfung führt bei Lade-/Allokationsfehlern in den bestehenden Aufräumpfad. `memcpy` wird nur bei gültigem Modulzeiger erreicht. Bei erfolgreicher Reservierung ist `ok` bereits wahr. Kein Eingriff in Decoderprioritäten, Mixer, GUI, Compiler-/Linkeroptionen oder Projektdateien.

Erneute Prüfung unter Linux mit GCC/G++ -O2: alle 37 MikMod-C-Übersetzungseinheiten aus dem Hauptprojekt kompiliert; 144/144 Adapter-Kurztests (12 Dateien × 12 Audioeinstellungen), 6/6 native Float32-/Scope-Tests (Audio mit/ohne Scope bitidentisch). Protokolle unter `tests/mikmod_testlogs/msvc_c4703_*`. Der Adaptertest umfasst auch die Ablehnung eines ungültigen Inputs. Keine erneute ASan/UBSan- oder reale WaveOut-Prüfung in dieser Revision. Nativer MSVC/LTCG-Build (Win32/x64) hier nicht verfügbar; die Beseitigung der MSVC-Meldung muss dort bestätigt werden.
