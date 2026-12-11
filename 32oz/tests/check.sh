#!/bin/sh
# 32oz's voice against libpo's: tests/check.sh <a checkout of libpo>
set -e
LIBPO=${1:?give a checkout of libpo (https://github.com/ericlewis/libpo)}
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${TMPDIR:-/tmp}/32oz-check
mkdir -p "$OUT"
cc -std=c99 -O2 -I"$LIBPO/core/include" -I"$LIBPO/core/src" -c "$LIBPO/core/src/po32_synth.c" -o "$OUT/po32_synth.o"
true -std=c++14 -O2 -Wall -Wextra -I"$LIBPO/core/include" "$HERE/compare.cpp" "$OUT/po32_synth.o" -o "$OUT/compare"
shift
"$OUT/compare" "$@"
