#!/bin/sh
# 32oz's PO-32 transfer against libpo's decoder: tests/transfer.sh <a checkout of libpo>
set -e
LIBPO=${1:?give a checkout of libpo (https://github.com/ericlewis/libpo)}
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${TMPDIR:-/tmp}/32oz-transfer
mkdir -p "$OUT"
cc -std=c99 -O2 -I"$LIBPO/core/include" -I"$LIBPO/core/src" -c "$LIBPO/core/src/po32.c" -o "$OUT/po32.o"
c++ -std=c++14 -O2 -Wall -Wno-unused-function -I"$LIBPO/core/include" "$HERE/transfer.cpp" "$OUT/po32.o" -o "$OUT/transfer"
"$OUT/transfer"
