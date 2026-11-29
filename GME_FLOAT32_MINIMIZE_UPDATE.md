# GME 0.6.5, Float32 und Rechtsklick-Minimierung

Basis: ModS3MPlayer_VS2022_SidplayFP_PSIDLINK_Fix(1).zip. Die bisherigen Decoder, der gemeinsame FIR/WaveOut-Pfad, die Einstellungen und die Fenstergeometrie bleiben erhalten.

## GME
- Statisch in das Hauptprojekt integrierter, reduzierter Quellbestand von Game Music Emu 0.6.5 (50 C/C++-Übersetzungseinheiten). Demos, separate Player, externe Build-/Installationsdateien, Testmusik und alternative YM2612-Implementierungen GENS/MAME nicht übernommen. Nuked OPN2 beibehalten. Alle unterstützten Formatfamilien und erforderliche Hilfsklassen erhalten. Keine zusätzliche zlib-Bibliothek: VGZ über vorhandenen RAM-Deflate-Decoder mit Größen-/CRC-Prüfung.
- AY, GBS, GYM, HES, KSS, NSF, NSFE, SAP, SPC, VGM und VGZ; VGM nur im Umfang der libgme-Chipunterstützung, nicht libvgm. GME im kontextabhängigen Codec-Menü. Subsong, Metadaten und Dauer; bei fehlender Dauer 150 s. Stereo-L/R-Scopes, keine vorgetäuschten Chip-Einzelstimmen. Gemeinsame Dateierkennung inkl. Archive.
- GME rendert nativ PCM16; vor FIR in Float32 normiert. 16-Bit-PCM und 32-Bit-IEEE-Float am gemeinsamen WaveOut-Endpunkt, 44,1/48 kHz und 2/4/8x. Keine Behauptung nativer Float32-Erzeugung durch GME. Upstream-Lizenzdateien beibehalten.

## Höhere native Ausgabepräzision
- SidplayFP: Float-Ausgabe des Resamplers vor PCM16-Rundung, kontinuierliche Softclip-Kurve, Stereo-/Multi-SID-Mischung und PlaySID-Digi in höherer Präzision. Bestehende Integer-API weiterhin vorhanden; 100-ms-Startblende erhalten.
- reSID: Float-Ausgabe der Chip-Skalierung vor Integer-Division, Stereo-Differenz, Digi-Mix und Begrenzung in Float. Bestehende Integer-Schnittstelle erhalten. 20-ms-Startblende erhalten.
- AtariAudio: STE/LMC-Mixer vor abschließender Integer-Rundung, YM-DC-Korrektur und Seitensignal vor letzter Quantisierung. Die ursprüngliche Chip-/CPU-Emulation und deren frühere Integer-Rechenschritte bleiben erhalten; keine vollständige Float-Neuimplementierung. SNDH-Referenzpfad zeitlich unverändert.
- Alle drei Float-Pfade vor gemeinsamem FIR, unabhängig von ausgewählter finaler WaveOut-Bittiefe. Scope-Daten weiterhin getrennt. Bestehende PCM16-API und interne Integer-/Festkomma-Rechenschritte nicht generell entfernt.

## GUI
Rechtsklick auf X (Drücken und Loslassen auf X) minimiert das Hauptfenster mit SW_MINIMIZE, schließt offene Popups. Linksklick schließt wie bisher. Keine neue Schaltfläche. Windows-Taskleistenverhalten noch nicht nativ geprüft.

## Prüfungen
Linux-C++-Build der GME-, SidplayFP- und AtariAudio-Quellen und portable Adapter-/Regressionstests. Testlogs unter tests/gme_float32_testlogs.
- GME: 24 Konfigurationen mit zwei Upstream-Testdateien (NSF und VGZ), 12 je Datei; Audio-/FIR-Werte geprüft. Andere GME-Formate nicht einzeln mit Originalmusik getestet. Die Upstream-Testmusik ist nicht Teil des neuen Projektarchivs.
- SidplayFP: 36 Adapterfälle (ein/zwei/drei SIDs), 18 native Präzisionsfälle vor FIR, echte Zwischenwerte zwischen PCM16-Stufen.
- reSID: 18 Adapterfälle, 12 direkte Präzisions-/Stereo-Fälle (6581/8580, Filter an/aus, je drei Stimmen), PCM16-Vergleich mit Toleranz.
- AtariAudio: Tone/DMA/YM-Adapterfälle, sechs direkte native YM-/STE-Mixer-Präzisionsfälle sowie vorhandene YM-, LMC-, SNDH-Dauer- und 10000 Malformed-Input-Prüfungen. Keine vollständige SNDH-Hörprüfung mit historischer Originalmusik.
- Kein nativer MSVC-/Windows-Build, keine reale WaveOut-Hardwareprüfung, keine GUI-/Taskleistenprüfung unter Windows, kein vollständiger Hörtest, keine EXE-Größen- oder Windows-CPU-Messung. Die 869 KiB Linux-GME-Static-Library ist kein Maß für die Windows-EXE-Zunahme. Portable Regressionstests sind kein Ersatz dafür.
