# UADE – Visual Studio 2022 XML-Namespace-Fix

In der zuvor gelieferten Solution ließ sich `third_party/uade/uadeengine.vcxproj` in Visual Studio 2022 nicht laden.

**Ursache:** Die beiden beim Zusammenführen generierten UADE-Projektdateien waren im XML als `ns0:Project` / `ns0:ClCompile` usw. geschrieben. Visual Studio verlangt hier das unpräfigierte `<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">`.

**Korrektur:** In `third_party/uade/uadeengine.vcxproj` und `third_party/uade/uadeengine.vcxproj.filters` wird derselbe MSBuild-Namespace jetzt als Standard-Namespace verwendet. Alle Projektelemente und Attribute behalten ihre bisherige Bedeutung; keine CPP/H/C-Datei wurde geändert.

**Prüfung:** XML-Parser, alle Projektpfade und der Inhalt des ZIP wurden geprüft. Ein nativer MSVC-Build war in der Ausführungsumgebung nicht möglich.

Öffne nach dem vollständigen Entpacken die `ModS3MPlayer.sln` im ZIP-Hauptverzeichnis. Erstelle Release | x64 neu.
