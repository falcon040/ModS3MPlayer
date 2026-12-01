# SC68 MSVC C4996: file descriptor open

Base: ModS3MPlayer 1.3.1 SC68 MSVC Getenv Fix.

Visual Studio reported C4996 for `_open` in `file68/src/vfs68_fd.c` (line 190).
The MSVC branch now uses `_sopen_s` with `_SH_DENYNO`, preserving the
existing binary flag, read/write/create/truncate flags and creation permissions.
On failure, the stored descriptor is explicitly reset to -1. The POSIX
branch and the handling of an existing descriptor are unchanged.
No global warning suppression, project settings or audio changes.

Validation on Linux: CMake Release build and all three existing CTest tests
(`sc68_smoke`, `sc68_high_rates`, `sc68_float32`) passed. The added
`tests/run_msvc_fd_mock.sh` in `third_party/sc68` compiles the actual MSVC
branch with a CRT mock and checks missing files, read/write/create modes,
binary data, duplicate opens and existing descriptors. Passed. This is not
native MSVC validation. The full Windows build and link remain to be tested.
The legacy zlib file loader in `gzip68.c` is outside the embedded player build
(`MODS3M_SC68_EMBEDDED` disables `FILE68_Z`); it was not changed.
