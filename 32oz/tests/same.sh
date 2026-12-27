#!/bin/sh
# Holds the voice (32oz_dsp.h) to the one of an earlier commit, bit for bit, with the unit's own product:
#   tests/same.sh <commit> [patches] [seed]
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${TMPDIR:-/tmp}/32oz-same-$$
mkdir -p "$OUT/was"
git -C "$HERE" show "$1:32oz/32oz_dsp.h" > "$OUT/was/32oz_dsp.h"
git -C "$HERE" show "$1:32oz/32oz_tables.h" > "$OUT/was/32oz_tables.h"
# an older voice's product on a computer is within 2 of the unit's: given the unit's, a x b >> 32 rounded down
sed -i.bak 's/^static inline int mulhi(int a, int b) { return mulhi_c(a, b); }$/static inline int mulhi(int a, int b) { return (int)(((long long)a * b) >> 32); }/' "$OUT/was/32oz_dsp.h"
c++ -std=c++14 -O2 -fwrapv -DOZ32_EXACT -I"$HERE/.." -c "$HERE/same.cpp" -o "$OUT/now.o"
c++ -std=c++14 -O2 -fwrapv -DWAS -DOZ32_EXACT -I"$OUT/was" -c "$HERE/same.cpp" -o "$OUT/was.o"
c++ "$OUT/now.o" "$OUT/was.o" -o "$OUT/same"
"$OUT/same" "${2:-20000}" "${3:-1}"
rm -r "$OUT"
