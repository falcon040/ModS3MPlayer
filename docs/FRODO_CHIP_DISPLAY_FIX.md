# Frodo SID chip display correction

Base: ModS3MPlayer_1.3.1_Frodo_Afterburner_Fix.zip.

The Audio Engine Infos model incorrectly shared SC68's YM2149 BLEP / STE DMA row with Frodo. That row is now SC68-only. Frodo reports its effective MOS 6581 or MOS 8580 model and Float64 filter/stereo routing. Both the metadata loader (disk and memory) and Frodo playback use the same model selection function. Explicit 8580 selects 8580; unknown, either model, and legacy DAT default to 6581 as before. Unknown/unloaded model displays --. The UI snapshots the model at worker start so asynchronous codec/track changes do not replace the running worker's model in the popup. Existing song metadata remains unchanged (declared model, not effective model). No synthesis, audio settings, codec priorities or project files changed.

Verified on Linux: 72 new Frodo information-model configurations, 216 codec/settings configurations, 36 SidplayFP configurations, 4608 DSP/resampler information configurations. Frodo regressions: 32 model/clock/rate combinations, 960000 randomized synthesis steps, 84 native stereo/capture/digi cases, 59 adapter cases including seven example songs. Added four PSID model-flag checks, a RAM DAT/INFO model check and a disk PSID model check within the adapter regression. Native Windows build and visual check not performed.
