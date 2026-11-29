# OpenMPT MOD/S3M minimaler Wiedergabepfad

## Was jetzt anders ist

- Die grosse öffentliche `libopenmpt`-C- und C++-API und die
  `module_ext_impl`-Erweiterung sind nicht mehr im Build oder Lieferarchiv.
- MOD und S3M haben **getrennte Decoder-Einstiegspunkte**:
  - `third_party/openmpt/lite/openmpt_mod.cpp`
  - `third_party/openmpt/lite/openmpt_s3m.cpp`
- `lite_mixer.cpp` verbindet diese beiden Decoder mit OpenMPTs gemeinsamem
  `CSoundFile`-Tracker-Sequencer und Stereo-Mixer. Die minimalen C-Funktionen
  stehen in `lite_codec.h`. Andere Formate können über diese API nicht geladen werden.
- Für die beiden Formate bleiben **`Load_mod.cpp`, `Load_stk.cpp` und
  `Load_s3m.cpp`** als Formatloader bestehen. `Load_stk.cpp` unterstützt
  die ältere 15-Sample-Variante von MOD, kein zusätzliches Format.
  Gemeinsam benutzte Sample-, Pattern-,
  Effektbefehls- und Mischroutinen sind weiterhin erforderlich.
- Eingebaute Reverb-, DSP-, EQ- und AGC-Effekte sind deaktiviert.
  Die Paula-Amiga-Emulation wird wie bisher mit `Unfiltered` genutzt.
- Die bestehende FIR-Downsampling-Ausgabe und die 44,1/48-kHz-/2×/4×/8×-
  Einstellungen des Players bleiben funktional erhalten. Der FIR-Filter
  ist für Anti-Aliasing nach echtem Oversampling weiterhin erforderlich.
- NSP und alle nicht von OpenMPT verwalteten Playerdecoder bleiben erhalten.
- MOD/S3M aus ZIP-Archiven werden ohne temporäre Dateien aus RAM decodiert.

## Warum nicht genau zwei CPP-Dateien insgesamt?

`Load_mod.cpp`, `Load_stk.cpp` und `Load_s3m.cpp` lesen die Tracker-Dateistrukturen,
aber ohne `CSoundFile`, Sequencer, Mixer und gemeinsame Sample- und
Effektbefehlsroutinen können sie keine Musik abspielen. Diese Infrastruktur
ist Teil beider Decoder und lässt sich nicht ohne eine vollständige
Neuentwicklung auf zwei unabhängige CPP-Dateien reduzieren. Die zwei
gewünschten separaten Format-Einstiegspunkte sind vorhanden.

## Prüfungen in dieser Umgebung

- 63/63 OpenMPT-CPP-Dateien erfolgreich mit Clang (Release, `-O1`,
  `-DNDEBUG`, `-DNO_REVERB`) übersetzt.
- Nativer Linktest erfolgreich, nur zwei Formatloader aktiv.
- MOD/S3M decodiert; alle sechs internen Audiomischraten funktionieren.
- Falsches Format am jeweils anderen Einstiegspunkt wird abgelehnt.
- Vergleich eines minimalen nativen Linux-ELF-Testprogramms bei gleichen
  `-O1`-Einstellungen:
  - Bisherige öffentliche OpenMPT-API: **653.080 Bytes**
  - Direkter minimaler Einstieg: **553.920 Bytes**
  - **99.160 Bytes (ca. 15,2 %) weniger**
- **Diese Zahlen sind keine Windows-EXE-Grössen.** Die tatsächliche Einsparung
  im Player muss mit MSVC/VS2022 nach einem neuen Build gemessen werden.
- Ein MSVC-/Windows-Lauf konnte hier nicht durchgeführt werden.

## Build

`ModS3MPlayer.sln` öffnen, **Release | x64** oder **Release | Win32**
wählen und **Projektmappe neu erstellen**. Das Projekt
`libopenmpt-mod-s3m` wird als statische Bibliothek mitgebaut.

## Lizenz

OpenMPT-Quellen bleiben unter den in `third_party/openmpt/LICENSE`
angegebenen Bedingungen. Dateien von Drittprojekten behalten ihre
ursprünglichen Lizenzbedingungen.


## Korrektur für historische 15-Sample-MOD-Dateien (M15/STK)

Einige `.mod`-Dateien sind im älteren SoundTracker-Format gespeichert. Sie
haben nur 15 Sample-Header und keinen Magic-Wert an Offset 1080. Der
ursprüngliche Minimal-Build enthielt nur `Load_mod.cpp`, das eine neuere
MOD-Signatur erwartet, und wies solche Dateien ab.

Die Bibliothek kompiliert jetzt drei Loader für **zwei Formate**:
`Load_mod.cpp` (ProTracker MOD), `Load_stk.cpp` (historischer SoundTracker MOD)
und `Load_s3m.cpp` (S3M). Alle sonstigen Trackerformat-Loader bleiben
entfernt. Die Registrierung versucht STK zuletzt, weil es heuristisch
erkannt wird. `ReadSTK` setzt weiterhin den internen Typ `MOD_TYPE_MOD`; die
Player-Codecwahl ändert sich daher nicht.

Testdatei: `tests/fixtures/7rsi_rise_up_15sample.mod` (vom Nutzer).
