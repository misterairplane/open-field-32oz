#!/bin/sh
# Which note a hit's first three blocks lead to: tests/note.sh
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${TMPDIR:-/tmp}/32oz-note
mkdir -p "$OUT"
c++ -std=c++14 -O2 -Wall -Wno-unused-function "$HERE/note.cpp" -o "$OUT/note"
"$OUT/note"
