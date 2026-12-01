#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cxx=${CXX:-clang++}
"$cxx" -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -Isid tests/sid_input_hardening_regression.cpp src/frodo_backend.cpp third_party/frodo/frodo_sid.cpp sid/{6510_,6581_,eeconfig,envelope,fformat_,info_,mixing,mus_,player,pp_,psid_,samples,sid_,sidtune}.cpp -o "$work/check"
"$work/check"
