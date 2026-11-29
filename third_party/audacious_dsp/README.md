# DSP provenance

The standalone implementation is in `src/audio_dsp.h`. No Audacious GUI,
plugin host, GLib, JUCE, VST or external BS2B binary is required by the player.

* Equalizer: Audacious 4.6.2, `src/libaudcore/equalizer.cc`. Original cascaded
  second-order bandpass sections and frequencies, with double precision,
  separate conventional preamp, adjustable individual bands and parameter ramps.
  See EQUALIZER_LICENSE.txt.
* Crystalizer: Audacious Plugins 4.6.2, `src/crystalizer/crystalizer.cc`.
  Original first-difference filter and intensity range; double state and ramp.
  See CRYSTALIZER_LICENSE.txt.
* Bauer BS2B: Audacious Plugins 4.6.2 provides only the external-library wrapper.
  The standalone crossfeed equations are adapted from libbs2b's `src/bs2b.c`
  (https://github.com/alexmarsev/libbs2b), with double precision and ramped
  parameters. This is not the original complete library or plugin. Tested
  against the installed Linux libbs2b shared library; no runtime dependency.
  See BS2B_LICENSE.txt. Preserve the copyright notices when redistributing.
