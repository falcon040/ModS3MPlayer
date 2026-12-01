#pragma once
// Playback engines compiled into this player. Native is the existing SID/Amiga
// backend and is not a substitute for an additional MOD decoder.
enum class TrackerCodec { Nsp, OpenMPT, Uade, Native, ReSID, FastSID, SidplayFP, AtariAudio, Gme, Vgm, Asap, MikMod, Sc68, Frodo };
