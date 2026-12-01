#!/bin/sh
# Linux-only check of the actual MSVC branch of vfs68_fd.c with a CRT mock.
# Usage: sh tests/run_msvc_fd_mock.sh /absolute/path/to/CMake/build
set -eu
build=$(cd "$1" && pwd)
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
cat > "$work/io.h" <<'HEADER'
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#define _O_BINARY 0x40000000
#define _S_IREAD S_IRUSR
#define _S_IWRITE S_IWUSR
#define _close close
#define _read read
#define _write write
#define _lseek lseek
int _sopen_s(int *, const char *, int, int, int);
HEADER
cat > "$work/share.h" <<'HEADER'
#define _SH_DENYNO 0x40
HEADER
${CC:-cc} -std=c11 -D_MSC_VER=1930 -DWIN32 -DHAVE_CONFIG_H -DMODS3M_SC68_EMBEDDED \
  -I"$work" -I. -Ifile68 -Ifile68/sc68 -Ilibsc68 -Ilibsc68/sc68 \
  -Werror=implicit-function-declaration -g tests/msvc_fd_mock.c \
  "$build/libsc68_minimal.a" -lz -lm -o "$work/test"
(cd "$work" && ./test)
