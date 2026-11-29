# SidplayFP – PSIDLINK subsong banking fix

Base: ModS3MPlayer_VS2022_SidplayFP_Start_Fade_Fix.zip.

The supplied X-Out DAT is a complete PSID v2 file (43 subsongs, default 1, load $0400, init $6648, play $664B). The embedded PSIDLINK 1.0 wrapper copies individual drivers under the BASIC ROM, including $A000 for subsongs 2–13 and $B300 for later effects. The header addresses themselves are below $A000, so the normal psiddrv $37 I/O map hides the relocated RAM. The old build selects the correct song numbers but subsongs 2–4 have no DAC activity.

The new driver recognises the PSIDLINK 1.0 marker at the expected offset from the init entry, checks the JMP/indirect-JMP wrapper structure and bounds, and selects $36 instead of $37 for the low-address PSID init/play maps. BASIC ROM is banked out, KERNAL and I/O remain mapped. RSID and other PSID wrappers retain their previous mapping. No music file is modified. This is a narrowly scoped compatibility rule, not a universal detector of all linked drivers.

Linux GCC: recompiled player.cpp and psiddrv.cpp and linked against the unchanged previously compiled SidplayFP objects from the same source revision. The supplied X-Out file was tested externally (not redistributed): all 43 subsongs at 88.2 kHz; subsongs 1–4 also at 96, 176.4, 192, 352.8 and 384 kHz. Each capture is two seconds. All 63 cases show nonconstant audio and DAC activity. Baseline only 1/4. Other regressions: 36 old/new short start/restart captures (Bad Cat, Afterburner, Echoes, Echofied, dual/triple SID), 36/36 DAC scopes identical; independent process PCM captures differ by up to 48 PCM16 units, not bit-identical. Native Windows/MSVC and listening tests not performed. See tests/SIDPLAYFP_PSIDLINK_RESULTS.txt.

Compiler settings: all ten .vcxproj files set WarningLevel=TurnOffAllWarnings (/W0), TreatWarningAsError=false. Link settings TreatLinkerWarningAsErrors=false; no blanket linker-warning suppression or invented /IGNORE codes. Security checks and optimisation settings unchanged. XML parsed, but actual MSBuild warning output not verified.
