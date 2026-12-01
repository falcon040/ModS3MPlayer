#!/bin/sh
# Linux-only test of the actual MSVC-specific environment code with a CRT mock.
# Usage: sh tests/run_msvc_env_mock.sh /absolute/path/to/CMake/build
set -eu
build=$(cd "$1" && pwd)
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
cat > "$work/shim.h" <<'HEADER'
#include <stdlib.h>
#include <stddef.h>
int _dupenv_s(char **, size_t *, const char *);
HEADER
for f in init68 option68; do
  ${CC:-cc} -std=c11 -D_MSC_VER=1930 -DWIN32 -DHAVE_CONFIG_H \
    -include "$work/shim.h" -I. -Ifile68 -Ifile68/sc68 -Ilibsc68 -Ilibsc68/sc68 \
    -Werror=implicit-function-declaration -fsanitize=address,undefined -g \
    -c "file68/src/$f.c" -o "$work/$f.o"
done
${CC:-cc} -std=c11 -Ifile68 -Ifile68/sc68 -Ilibsc68 -Ilibsc68/sc68 \
  -fsanitize=address,undefined tests/msvc_env_mock.c "$work/init68.o" "$work/option68.o" \
  "$build/libsc68_minimal.a" -lz -lm -o "$work/test"
"$work/test"
