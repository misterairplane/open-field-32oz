#!/bin/sh
# The ratio lock against the voice's formulas: tests/ratio.sh
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${TMPDIR:-/tmp}/32oz-ratio
mkdir -p "$OUT"
c++ -std=c++14 -O2 -Wall -Wno-unused-function "$HERE/ratio.cpp" -o "$OUT/ratio"
"$OUT/ratio"
