# OpenMPT – weitere Trackerformate

Basis: `ModS3MPlayer_VS2022_RELEASE_OPT.zip`. Originalquellen: `libopenmpt-0.8.10+release.msvc(1).zip`, Version 0.8.10 r25841 (vorhandenes Originalarchiv). Die acht neuen Loader-Übersetzungseinheiten werden unverändert aus diesem Archiv übernommen: Load_amf, Load_dsm, Load_far, Load_gdm, Load_imf, Load_med, Load_okt, Load_ult. ContainerUMX.cpp ergänzt die RAM-Containerunterstützung. STX wird im bestehenden Load_stm.cpp aktiviert. Der reduzierte Build enthält somit 78 C++-Übersetzungseinheiten statt 69. Keine weiteren Bibliotheken, Audio-Backends, Tracker-Formate oder Plugins aktiviert. `MPT_MOD_S3M_ONLY` bleibt als historischer Build-Guard für deaktivierte Zusatzfunktionen erhalten.

## Formate und Routing

- DSMI AMF, ASYLUM AMF/ASY, DSM (DSIK), FAR, GDM, IMF, STX, ULT, UMX, MED/OctaMED, OKT. MED-Loader unterstützt MMD0–3 nach Inhalt; existierende MED/OctaMED/MMD0–2-Namenskennungen werden geprüft. Keine Zusicherung vollständiger Synth-/Hybridinstrument- oder Multisong-Kompatibilität. UMX verwendet das erste extrahierte Musikobjekt, sofern dessen Inhalt von einem der aktivierten Loader unterstützt wird. UNI/APUN bleiben MikMod-exklusiv; MPTM bleibt deaktiviert. Nicht alle Varianten der Dateiformate sind validiert.
- Bisherige Codec-Priorität bleibt: bei den neun bisherigen MikMod-Formaterweiterungen MikMod zuerst, OpenMPT zusätzlich nach erfolgreicher Inhaltsprüfung; wenn MikMod die Datei nicht laden kann, aber OpenMPT schon, OpenMPT. MED/OKT weiterhin UADE als bisheriger Standard, MikMod/OpenMPT als inhaltsgeprüfte Alternativen. Alte Trackerprioritäten und andere Decoder unverändert.
- Die dynamische OpenMPT-Menüposition wird für kompatible Dateien aktiviert. Direkte Wiedergabe, ZIP, ZIP→LHA und bestehender LHA-Pfad. MED/OKT im direkten LHA über die bisherige virtuelle UADE/Amiga-Dateireferenz und RAM-Laden beim Auswahlvorgang. Titel, Typ, Kanalzahl und Instrument-/Sample-Metadaten für die neuen OpenMPT-Formate. Neue Formatgruppen: physische Kanäle modulo bis zu vier Gruppen, bisherige MOD/S3M/XM-Scope-Regeln unverändert.
- Gemeinsamer Float32-Audiopfad, FIR, Einstellungen, FLAT-Glass-Layout und FFT bleiben unverändert; die Build-Auswahl wurde anschließend wieder auf Debug und Release beschränkt. Keine neue Seek-Funktion. Keine Änderung der Codecanzahl (14) oder nativen Float32-Decoder (8).

## Validierung unter Linux

78 C++-Dateien mit GCC C++20, -O1, NDEBUG, MPT_MOD_S3M_ONLY, NO_REVERB, LIBOPENMPT_BUILD kompiliert und statisch gelinkt. Tests mit GCC C++17 und -O2, Assertions aktiv.

- 66/66 native Kurztests (11 Dateien × 6 Renderfrequenzen 88,2/96/176,4/192/352,8/384 kHz), darunter synthetische AMF, ASY, DSM, FAR, GDM, IMF, STX, ULT, OKT, MMD0 und UMX mit synthetischem IT. Nichtstille finite Ausgabe, Float32-Werte zwischen PCM16-Stufen, Dauer, Kanalzahl, Typ, mindestens eine aktive Scope-Gruppe, identische Float32-Ausgabe mit und ohne Scope. Alte typisierte Loader lehnen neue Dateien ab.
- 12/12 echte OpenMPT-Adapter/WaveOut-Mock-Konfigurationen bis zum Titelende mit short.asy (44,1/48 kHz, 2/4/8×, 16/32 Bit). Native Float32 nach gemeinsamem FIR bestätigt. Metadaten-Lesen geprüft.
- 66 bestehende Kurztests: 18 MOD/S3M/M15, 18 MOD/S3M/XM, 30 IT/STM/MTM/669 einschließlich UNIS 669. Bestehende Codec-Prioritätsassertions bestanden.
- 9 neue direkte RAM-LHA-Einträge und 11 ZIP→LHA-Einträge byteidentisch; alle elf extrahierten Module laden in OpenMPT. Direkter LHA-MED/OKT-Pfad wurde nicht separat Ende-zu-Ende getestet.
- Testmodule, Generatoren, Testquellen und Protokolle: `tests/openmpt_extended*`, `tests/fixtures/openmpt_extended`, `tests/fixtures/mikmod`.

Kein nativer MSVC-/LTCG-Build, keine reale Windows-GUI/Audioausgabe, keine Sanitizer-Neutests, keine realen Hörvergleiche oder CPU-Messungen. Synthetische Kurztests ersetzen keine vollständige Formatkompatibilitätsprüfung. Der neue OpenMPT-Ladevorgang für Metadaten benötigt eine vollständige Modulinstanz; Kosten bei großen Dateien nicht gemessen.
