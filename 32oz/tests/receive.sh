#!/bin/sh
# 32oz's receiver against libpo's decoder: tests/receive.sh <a checkout of libpo> [recordings of a PO-32's transfer, WAV]
set -e
LIBPO=${1:?give a checkout of libpo (https://github.com/ericlewis/libpo)}
shift
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${TMPDIR:-/tmp}/32oz-receive
mkdir -p "$OUT"
cc -std=c99 -O2 -I"$LIBPO/core/include" -I"$LIBPO/core/src" -c "$LIBPO/core/src/po32.c" -o "$OUT/po32.o"
c++ -std=c++14 -O2 -Wall -Wno-unused-function -I"$LIBPO/core/include" "$HERE/receive.cpp" "$OUT/po32.o" -o "$OUT/receive"
"$OUT/receive" "$@"
