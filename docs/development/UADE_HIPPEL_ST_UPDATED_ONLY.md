# Hippel ST – Updated only

Base: ModS3MPlayer_1.3.1_UADE_Button_Label_Fix.zip. At the user’s request, only the updated Hippel ST from UADE 3.05 remains in the active embedded resources. The former Classic binary is already present, byte-for-byte identical, at `third_party/uade/Backup/players/Jochen_Hippel_ST`; the complete original player backup is unchanged.

- Removed the extra embedded Classic resource, GUI right-click switch and engine/adapter selection parameter. The gear button remains `UADE`.
- Old portable configuration files with `uade_hippel_st_classic=0` or `=1` remain readable; the obsolete field is ignored and not written on subsequent manual saves. Invalid values still reject the file.
- The existing two-byte Astaroth repair, initialization error handling and Updated metadata remain. No modifications to Paula, CPU, score, Float32 rendering, sample rates, DSP or codec priorities.
- 196 embedded resources, 770523 compressed payload bytes (4483 fewer). All backup files remain outside the resource generator input.

## Validation (Linux)

Recompiled engine wrapper and embedded resource object; linked with unchanged static UADE core objects from the previous build. All seven Astaroth subsongs passed at 384 kHz; twelve disk/virtual-file adapter combinations passed at 44.1/48 kHz, 2/4/8x and 16/32-bit output. Six native Float32 render rates passed. Configuration round trips (2000), malformed/range cases (83), legacy key compatibility, spectrum restores (44), duration/FIR/scopes and all 196 embedded-resource comparisons passed. Logs: `tests/uade_replayer_testlogs/single_*.txt`. Previous dual-version logs remain historical evidence. No native Windows/MSVC or interactive GUI test was performed.
