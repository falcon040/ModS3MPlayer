# VGM MSVC C4703 / LNK1257 build fix

Base: ModS3MPlayer_VS2022_VGM_IT_STM_MTM_669.zip.
Reported MSVC C4703 in vgmplayer_cmdhandler.cpp:1409 (possibly uninitialized local pointer clDev), followed by LNK1257 during code generation.

In Cmd_AY_Stereo, initialize clDev to NULL so all control-flow paths are defined and the existing NULL check is safe. Also pass clDev->defInf.dataPtr to the stereo-mask callback, not the parent chip's data pointer: the YM2203 branch selects the linked SSG and its callback must receive that device's state. The standalone AY path still passes the original device pointer. No changes to compiler options, link settings, decoder selection, GUI or shared audio processing.

Verification: changed translation unit compiled under Linux GCC with -O2 -Werror=uninitialized -Werror=maybe-uninitialized, then linked into the portable VGM adapter test with existing objects from the previous build (all other participating source files compared byte-identically). All 72 prior adapter cases passed; output logs identical to previous run. New standalone AY8910 and linked YM2203 SSG stereo-mask regression: four cases (left/right each), opposite channel zero and intended channel nonzero. See tests/vgm_openmpt_testlogs/ay_stereo_buildfix.log and vgm_buildfix_render.log. Tests use generated data and not Windows hardware. Native MSVC/LTCG build is not available here; disappearance of LNK1257 needs confirmation in VS2022. Rebuild Solution recommended.
