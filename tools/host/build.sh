#!/bin/bash
# Builds tools/host/cpctest: the CPC core (frank-cpc's Caprice32, never
# edited) with rp/src/cpc/cpcmachine.cpp for the PC.
set -Eeo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
CORE=$ROOT/third_party/frank-cpc/src
OUT=$HERE/build
mkdir -p "$OUT"
FLAGS=(-std=c++17 -O2 -DLSB_FIRST=1 -I"$ROOT/rp/src/cpc/shim" -I"$ROOT/rp/src/cpc"
       -I"$CORE/cap32" -I"$CORE")
for f in z80 cap32 crtc psg fdc disk asic tape; do
  g++ "${FLAGS[@]}" -w -c "$CORE/cap32/$f.cpp" -o "$OUT/$f.o"
done
g++ "${FLAGS[@]}" -Wall -c "$ROOT/rp/src/cpc/cpcmachine.cpp" -o "$OUT/cpcmachine.o"
g++ "${FLAGS[@]}" -Wall "$HERE/cpctest.cpp" "$OUT"/*.o -o "$OUT/cpctest"
echo "built $OUT/cpctest"
