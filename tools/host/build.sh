#!/bin/bash
# Builds two programs that run the CPC core (frank-cpc's Caprice32, never
# edited) with rp/src/cpc/cpcmachine.cpp on the PC:
#   cpctest      with the firmware's line-based CRTC (rp/src/cpc/cpccrtc.cpp)
#   cpctest_ref  with Caprice32's own CRTC (crtc.cpp), the reference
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
for f in cpcmachine cpccrtc; do
  g++ "${FLAGS[@]}" -Wall -c "$ROOT/rp/src/cpc/$f.cpp" -o "$OUT/$f.o"
done
g++ "${FLAGS[@]}" -Wall -c "$HERE/refglue.cpp" -o "$OUT/refglue.o"
gcc -std=c11 -O2 -Wall -Wextra -DCPC_HOST_TEST -I"$ROOT/rp/src/cpc" \
    -c "$ROOT/rp/src/cpc/cpcscreen.c" -o "$OUT/cpcscreen.o"
gcc -std=c11 -O2 -Wall -Wextra -I"$ROOT/rp/src/cpc" \
    -c "$ROOT/rp/src/cpc/cpckeymap.c" -o "$OUT/cpckeymap.o"
COMMON=("$OUT"/{z80,cap32,psg,fdc,disk,asic,tape,cpcmachine,cpckeymap}.o)
WRAP=-Wl,--wrap=_Z10crtc_cyclei
g++ "${FLAGS[@]}" -Wall -DCPC_HOST_TEST "$HERE/cpctest.cpp" "${COMMON[@]}" \
    "$OUT/cpccrtc.o" "$OUT/cpcscreen.o" \
    $WRAP -o "$OUT/cpctest"
g++ "${FLAGS[@]}" -Wall -DCPCTEST_REF "$HERE/cpctest.cpp" "${COMMON[@]}" \
    "$OUT/crtc.o" "$OUT/refglue.o" $WRAP -o "$OUT/cpctest_ref"
echo "built $OUT/cpctest and $OUT/cpctest_ref"
