# OpenMPT: vier eigenständige Waveform-Kanäle

## Problem

Bisher wurden die beiden Stereoausgangskanäle als Waveform 1 und 2
angezeigt; Waveform 3 und 4 wurden mit Null gefüllt. Das sind keine
separaten Tracker-Stimmen.

## Korrektur

- `soundlib/Fastmix.cpp` greift die Beiträge der ersten vier tatsächlichen
  Trackerkanäle während des Mixens ab, ohne den hörbaren Mix zu verändern.
- `lite/lite_scope.hpp` hält einen optionalen threadlokalen 4-Kanal-Puffer.
- `lite/lite_mixer.cpp`/`lite_codec.h` liefern zeitgleich Stereo und vier
  unabhängige 4-Kanal-Monitor-Signale.
- `src/openmpt_codec.cpp` mittelt ausschließlich die 4 Visualizer-Spuren
  um den gewählten Oversampling-Faktor (2x/4x/8x) und schreibt sie an den
  vorhandenen WaveOutSink-Ringbuffer.

Bei einem Vierkanal-MOD werden alle vier Musikkanäle dargestellt, sofern
sie gerade spielen. Bei S3M mit mehr als vier Spuren werden die ersten
vier Trackerkanäle angezeigt. Ungenutzte Kanäle bleiben korrekt still.

## Tests

- Modifizierte C++-Dateien mit Clang kompiliert.
- `7rsi rise up.mod`: 4 echte Kanal-Signale bei allen sechs Einstellungen.
- Stereo-PCM bleibt mit und ohne Scopes bei MOD, M15 und S3M in allen
  sechs Einstellungen bitidentisch.
- Kein Windows-/MSVC-GUI-Build in dieser Umgebung möglich.
