# Wave-Balken: echte Codec-Stimmen und Release-Optimierung

## Voice-zu-Wave-Zuordnung

Die vier Waveform-Balken zeigen **tatsaechliche, getrennte Audiostimmen** des jeweiligen
Decoders, nicht nur links/rechts des fertigen Stereo-Mixes.

- **1-4 Stimmen:** Stimme 1 -> Balken 1, Stimme 2 -> Balken 2 usw.
- **3 Stimmen (SID):** SID-Oszillatoren 1-3 -> Balken 1-3; Balken 4 bleibt still.
- **5-8 Stimmen:** Stimmen 1-4 -> Balken 1; Stimmen 5-8 -> Balken 2.
- **9-12 / 13-16 Stimmen:** Jeweils naechste Vierergruppe -> Balken 3 / 4.
- **17+ Stimmen:** Weitere Vierergruppen werden zyklisch wieder auf die vier
  vorhandenen Balken gelegt. Die vier Balken reichen also auch fuer lange XM-Module.

Inaktive/stumme Stimmen bleiben still. Bei S3M werden nur die gueltigen PCM-Kanaele
im Header gezaehlt; leere Slots und AdLib-Kanaele werden nicht als spielende PCM-
Stimmen eingeordnet.

**NSP MOD/S3M:** Einzelstimmen direkt im `nsp/hirev.c` vor der finalen
Stereosumme abgreifen.

**OpenMPT MOD/S3M/XM:** Einzelstimmen beim normalen
`CSoundFile::CreateStereoMix` im `soundlib/Fastmix.cpp` erfassen. Es wird
kein zweiter Misch- oder Syntheseprozess gestartet. Gruppen aus vier Stimmen
werden nur fuer das Oszilloskop summiert.

**SID/PSID/DAT:** Im `sid/mixing.cpp` waehrend des normalen, einmaligen
Operator-/Oszillatormischvorgangs drei Stimmen abgreifen. Keine zweite
SID-Oszillatorabfrage, damit Frequenz/Phase und Klang unveraendert bleiben.

**Amiga/Paula (Future Composer, TFMX, SMOD, COSO, Hippel, MCMD, DNS):**
Echte Paula-Stimmen in `fc/LamePaulaMixer.cpp` im bestehenden Mischdurchlauf
abgreifen. TFMX 7V mischt Stimmen 1-4 auf Balken 1 und 5-7 auf Balken 2.

## Vergleichbare Anzeigebewegung

`WaveOutSink::WriteChannelSamples` misst pro Block fuer jeden Balken dessen
Peak und passt **ausschliesslich den Waveform-Ringbuffer** an. Die Abgriffpegel
bleiben zwischen verschiedenen Mischern unterschiedlich; die Anzeigegain-Regel
versucht dies mit bis zu 8x Anhebung auszugleichen, ohne stille Kanaele zu
kuenstlichen Signalen zu machen. Kein Einfluss auf WaveOut-PCM, Lautstaerke,
Oversampling, Tonhoehe oder Musik-Decodierung.

## Visual Studio 2022: Release-Optimierungen (auf vorherigen Stand zurueckgesetzt)

Die nachtraeglich eingefuehrten `/O2`-Einzeldatei-Optimierungen der
Wave-Stimmen-Mapping-Version wurden entfernt. Die beiden `.vcxproj`-Dateien
verwenden wieder exakt die Build-Einstellungen des Projektstands
`ModS3MPlayer_VS2022_Playliste_Linksbundig_Fix.zip` (mit einer zusaetzlichen
Header-Referenz fuer die neuen Wave-Stimmen).

- **Beide Projekte:** Standard-Release `/O1` (`MinSpace`) und `/Os`
  (`FavorSizeOrSpeed=Size`) fuer Win32 und x64.
- **OpenMPT:** Keine Einzeldatei-Overrides fuer `Fastmix.cpp`, `Sndmix.cpp`,
  `MixerLoops.cpp`, `lite_mixer.cpp` usw.; alle erben wieder `/O1` und `/Os`.
- **Hauptprojekt:** Die bereits zuvor als zeitkritisch gekennzeichneten NSP-,
  SID-, Audioausgabe- und `fc/`-Dateien behalten ihre *urspruenglichen*
  `/O2`-Overrides. Die neuen Spezial-Overrides fuer `src/fc_engine.cpp`
  und `src/openmpt_codec.cpp` sind entfernt.
- **Debug, Linker und Quellcode:** unveraendert. Keine zusaetzlichen
  Compilerflags oder DSP-Aenderungen.

Die EXE-Groesse muss mit **Release | x64** auf demselben MSVC-Build verglichen
werden. Eine Windows/MSVC-EXE wurde hier nicht erstellt; die Einsparung laesst
sich deshalb nicht exakt in KB zusagen.

## Durchgefuehrte Tests (portable native Builds, kein Windows/MSVC)

- OpenMPT: 65 Quelldateien kompiliert und gelinkt; MOD, S3M, XM mit und ohne
  Oszilloskop in 6 Audio-Einstellungen getestet; PCM bitidentisch.
- OpenMPT: 4-, 8-, 12-, 16- und 20-Kanal-XM-Dateien getestet, inklusive
  Gruppen-Zuordnung und bitidentischem PCM; S3M mit einziger Stimme auf
  physischem Kanal 8 auf Balken 1.
- NSP: realer MOD/S3M-Decoder mit und ohne Stimmen-Abgriff getestet,
  einschliesslich einer S3M mit spaet belegtem physischem Kanal;
  PCM bitidentisch.
- SID: echte 3-Kanal-Erfassung bei 18 Einstellungen; PCM bitidentisch.
  24 weitere SID/DAT-Kompatibilitaetspruefungen bestanden.
- Paula/Future Composer: echter 4-Kanal-Amiga-Decoder bei 6 Einstellungen;
  PCM bitidentisch. TFMX 7V wurde durch die gemeinsame Mischerlogik angebunden;
  ein echter 7-Stimmen-Musiktest steht noch aus.
- WaveOut: Puffergrenzen 12-24, Live-Umschaltung und simulierter CPU-Lasttest
  bestanden.

**Nicht getestet:** Vollstaendiger GUI-Build mit Visual Studio 2022/Windows,
Audioausgabe auf realem Windows-Geraet und subjektiver Waveform-Vergleich
aller Tracker-Musikdateien. Diese Tests sind beim Zielrechner nachzuholen.

## Neue portable Regressionstests

- `tests/voice_scope_mapping_regression.cpp`
- `tests/nsp_voice_scope_regression.cpp`
- `tests/openmpt_voice_groups_regression.cpp`
- `tests/sid_three_voices_scope_regression.cpp`
- `tests/amiga_voice_scope_regression.cpp`
