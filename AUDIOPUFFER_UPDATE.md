# Einstellbarer Audiopuffer / schneller Titelstart

## GUI

Im `...`-Popup gibt es jetzt vier Regler innerhalb derselben Fensterabmessung:

1. Deckkraft
2. Waveform-Tempo
3. Stereo / Mono
4. Audiopuffer (4–20 Blöcke, **Standard 12**)

Der neue Regler ist durch Klicken, Ziehen und Pfeiltasten steuerbar.
Es gibt keine Untertitel unter den Reglern. Das Hauptfenster und die
Popup-Abmessungen bleiben unverändert, ebenso 50/70/100%-Darstellung.

## Audiosignal

- Die Software-FIFO ist live zwischen 4 und 20 vollen PCM-Blöcken
  einstellbar. Ein PCM-Block sind 8192 Bytes / 2048 Stereo-Frames.
- Der Standard liegt bei 12 Blöcken und bleibt beim Titelwechsel bestehen.
- Für einen schnellen Titelstart müssen nur 2 Decoderblöcke bereitstehen,
  also ca. 85–93 ms PCM. **Dieser Wert hängt nicht vom GUI-Regler ab**.
- Die sechs festen Windows-WaveOut-Geräteblöcke bleiben erhalten, damit
  kurzfristige CPU-Spitzen den Sound seltener unterbrechen.
- Sinkt die Obergrenze während der Wiedergabe, werden bereits bereitgestellte
  Audioblöcke **nicht gelöscht**. Nur weitere `Write()`-Aufrufe warten,
  bis genügend Platz frei geworden ist.
- Bei Stopp/Titelwechsel werden Softwareblöcke verworfen und wartende
  Decoder geweckt. Bereits an Windows übermittelte sechs Geräteblöcke
  laufen im bisherigen kontinuierlichen WaveOut-Modell ggf. bis zu ca.
  256–279 ms nach. Dies kann eine verbleibende Umschaltlatenz erzeugen.

## Prüfungen

- `tests/audio_queue_slider_regression.cpp`: Begrenzung 4/12/20 und alle Zwischenwerte,
  Live-Verstellung, Wartungslogik und Cancel ohne Deadlock
- `tests/audio_fast_switch_regression.cpp`: Zweiblock-Titelstart
  ohne `Drain()` und zweiter Song nach Stop/Prepare
- `tests/audio_cpu_pressure_regression.cpp`: simulierter CPU-Engpass
- `tests/pcm_volume_waveout_mock.cpp`: Lautstärke/PCM-Ausgabe
- `tests/audio_config_matrix_test.cpp`: sechs Audio-Konfigurationen
- `tests/zip_memory_regression.cpp`, `tests/mod_validation_regression.cpp`,
  `tests/s3m_validation_regression.cpp`

Getestet mit einem portablen WinMM-Mock; vollständiger Windows-/MSVC-
Build und Praxistest auf einem belasteten Gerät stehen noch aus.
