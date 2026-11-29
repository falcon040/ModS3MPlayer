# DSP Suite – MSVC Windows SDK macro fix

Basis: ModS3MPlayer_VS2022_DSP_Suite_SoXR.zip.

VS2022 reported C2059 at main.cpp:3197 and C2062 at lines 3213, 3217,
3224, 3225 and 3228. The identifier `small` conflicts with the Windows RPC
header macro `small` (typically expands to `char`). Rename the local GDI+
font variable to `smallFont` at its declaration and five uses. No global
macro undefinition, compiler option or DSP/decoder change.

Validation: the original and patched DrawDspPopup methods were compiled
with GCC C++17 syntax checking using minimal GDI+ stand-ins and a simulated
`#define small char`. The original fails; the patched version passes.
This is an isolated reproduction, not a Windows SDK or MSVC build.
The archive, XML and the four solution project GUIDs/references were checked.
All original archive entries except src/main.cpp remain byte-identical.
Native MSVC build, GUI and audio tests have not been repeated for this fix.
