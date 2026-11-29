# SID/DAT: WIZBALL.DAT bleibt stumm – Kompatibilitätskorrektur

## Ursache

`examples/WIZBALL.DAT` ist eine gültige PSID-v2-Datei (Martin Galway,
9 Subtunes, Start-Subtune 4). Mit dem bisherigen libsidplay-1.36.58-
Speichermodus `MPU_BANK_SWITCHING` liefert der SID-Emulator nur Null-Samples,
obwohl der Track erfolgreich geladen und initialisiert wird.

Der Player kopiert Teile seines Musiktreibers in den Bereich `$A000–$BFFF`
(RAM unter dem BASIC-ROM). Der alte Emulator überspringt in dieser Konfiguration
Teile dieser Abspielroutine. `MPU_TRANSPARENT_ROM` aus derselben alten
SID-Bibliothek spielt diesen Track hörbar ab.

## Änderung

- Neuer kleiner Helfer `src/sid_memory_compat.h`.
- **Nur beim ersten Audioblock:** bei normaler Ausgabe keine Änderung.
- Ist der gesamte erste Block stumm, wird derselbe Song im
  `MPU_TRANSPARENT_ROM`-Modus neu gestartet und der erste Block geprüft.
- Nur wenn dieser Block hörbare PCM-Werte enthält, bleibt der alternative
  Modus für den ganzen Titel aktiv.
- Falls auch der zweite Versuch stumm ist, wird auf den ursprünglichen
  `MPU_BANK_SWITCHING`-Modus zurückgeschaltet. Titel mit absichtlich
  stummem Beginn werden daher nicht pauschal umgestellt.
- Das wirkt für SID und PSID-DAT aus dem Dateisystem sowie aus ZIP im RAM.
- **Kein** zusätzlicher Emulator, keine Änderung an WaveOut, GUI, XM, MOD, S3M,
  Audiosampling, Ausgabefrequenzen oder Oversampling.

## Reproduzierbare Tests (Linux mit g++)

```sh
g++ -std=c++17 -O2 -Isid tests/sid_wizball_compat_regression.cpp \
  sid/{6510_,6581_,eeconfig,envelope,fformat_,info_,mixing,mus_,player,pp_,psid_,samples,sid_,sidtune}.cpp \
  -o sid_wizball_compat_regression
./sid_wizball_compat_regression
```

Ergebnis: **24/24** Prüfungen erfolgreich:
- Wizball erzeugt nach dem Kompatibilitäts-Fallback Ton bei 44.1/48 kHz
  und 2×/4×/8× Oversampling.
- `Commando.sid`, `Lightforce.sid`, `Commando_PSID.dat` liefern in allen
  sechs Kombinationen **bitidentische** PCM-Daten zum unveränderten Emulator.

Die bestehenden `tests/sid_formats_audio_matrix_regression.cpp`-Tests
bestehen ebenfalls **24/24**, inklusive historischer DAT+SID-Infodatei.

Beachte: Ein vollständiger Windows-/MSVC-Build und ein Windows-Hörtest
sind mit dieser Umgebung nicht durchführbar. Die native SID-Bibliothek und
die neuen Kompatibilitätstests wurden separat unter Linux erstellt/ausgeführt.
