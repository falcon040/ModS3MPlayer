# VS2022 – OpenMPT-Fehler C1083 / LNK1181 behoben

## Ursache

Beim Verkleinern der OpenMPT-Quellen wurde die Release-Datei
`third_party/openmpt/build/svn_version/svn_version.h` nicht in das Projektpaket übernommen.
`common/version.cpp` benötigt sie für die Versionsinformationen von libopenmpt 0.8.10.

Dadurch schlägt der Build der statischen Bibliothek fehl (C1083). Der Player kann
anschließend `libopenmpt-mod-s3m.lib` nicht finden (LNK1181): Das ist ein Folgefehler.

## Korrektur

- Originale `build/svn_version/svn_version.h` **aus dem hochgeladenen offiziellen
  libopenmpt-0.8.10-Quellarchiv** übernommen, einschließlich Versionsrevision und
  Paketkennzeichnung.
- Die Headerdatei sowohl in `libopenmpt-mod-s3m.vcxproj` als auch in
  `libopenmpt-mod-s3m.vcxproj.filters` registriert.
- Keinen generierten Header oder SVN-Zugriff zur Buildzeit nötig.
- GUI, Audio-Buffereinstellungen (12–24, Standard 16), kurzes Vorpuffern beim
  Songwechsel und die reduzierte MOD-/S3M-OpenMPT-Engine unverändert gelassen.

## Neu erstellen

1. Das gesamte Archiv in einen neuen Ordner entpacken.
2. `ModS3MPlayer.sln` in VS2022 öffnen.
3. `Release | x64` oder `Release | Win32` auswählen.
4. **Erstellen > Projektmappe bereinigen**, anschließend **Projektmappe neu erstellen**.

## Prüfungen

- `common/version.cpp` wurde mit Clang und den passenden OpenMPT-Defines erfolgreich syntaktisch kompiliert.
- Beide OpenMPT-MSBuild-Projektdateien sind gültiges XML.
- Projektdateipfade und ZIP-Integrität wurden geprüft.
- Ein vollständiger Windows-/MSVC-Build ist hier nicht möglich und muss in VS2022 geprüft werden.
