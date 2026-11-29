# OpenMPT: stärkere 4-Kanal-Wave-Animation

- Ursache: In `third_party/openmpt/lite/lite_scope.hpp` wurde die
  Tracker-Stimmensumme bislang durch 8192 geteilt. Der Stereo-PCM-Pfad
  benutzt 4096. Die erfassten Anzeigen waren daher etwa halb so hoch.
- Änderung: Der Divisor des **Visualisierungsabgriffs** ist jetzt 4096.
  Beide Werte werden weiter auf int16 begrenzt. Der gemeinsame Ringpuffer
  und alle GUI-Koordinaten bleiben unangetastet.
- OpenMPT-Mixer, Stereo-Ausgabedaten, NSP-Codec, Lautstärkeregler,
  Oversampling-Einstellungen und Fenstergrößen bleiben unverändert.
- Stille Tracker-Stimmen bleiben leer; es werden keine Kanäle künstlich
  dupliziert.
- Die identische sichtbare Auslenkung ist nicht garantiert, da NSP und
  OpenMPT intern unterschiedliche Pegelkurven benutzen.
