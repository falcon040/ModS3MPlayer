#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$root"
cxx=${CXX:-g++}
cc=${CC:-gcc}
sid=(sid/{6510_,6581_,eeconfig,envelope,fformat_,info_,mixing,mus_,player,pp_,psid_,samples,sid_,sidtune}.cpp)
resid=(third_party/resid/{sid,voice,wave,envelope,filter8580new,dac,extfilt,pot,version}.cc)
frodo=(src/frodo_backend.cpp third_party/frodo/frodo_sid.cpp)
"$cxx" -std=c++17 -O2 -Wall -Wextra -Werror tests/frodo_core_regression.cpp third_party/frodo/frodo_sid.cpp -o "$work/core"
"$work/core"
"$cxx" -std=c++17 -O2 -Isid tests/frodo_native_regression.cpp "${frodo[@]}" "${sid[@]}" -o "$work/native"
"$work/native"
for f in soxr data-io dbesi0 filter fft4g64 cr cr64; do
  "$cc" -std=c99 -O2 -D_GNU_SOURCE -DSOXR_LIB -Ithird_party/libsoxr -c "third_party/libsoxr/$f.c" -o "$work/$f.o"
done
"$cxx" -std=c++17 -O2 -pthread -DMODS3M_ENABLE_SOXR -Itests/mock_winmm -Isid -DVERSION='"1.0-pre2"' tests/frodo_adapter_regression.cpp src/{sid_engine,resid_backend,fastsid_backend}.cpp third_party/fastsid/fastsid_core.cpp "${frodo[@]}" "${sid[@]}" "${resid[@]}" "$work"/*.o -o "$work/adapter"
# Extract only the seven selected existing example files; do not add music to source tree.
python3 - "$work" <<'PY'
import sys, zipfile
from pathlib import Path
work=Path(sys.argv[1])
names=['C64 Games/Commando.sid','C64 Games/Lightforce.sid','C64 Games/Wizball.sid','C64 Demo/lastnin4.dat','C64 Demo/delta.dat','C64 Demo/3_Ankare.sid','C64 Demo/x-out.dat']
with zipfile.ZipFile('release-assets/ModS3MPlayer-Example-Songs.zip') as archive:
    for name in names:
        (work/Path(name).name).write_bytes(archive.read(name))
PY
(cd "$work" && ./adapter Commando.sid Lightforce.sid Wizball.sid lastnin4.dat delta.dat 3_Ankare.sid x-out.dat)
