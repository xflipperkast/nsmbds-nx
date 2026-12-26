#!/usr/bin/env bash
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
work=${NSMB_BUILD_DIR:-"$HOME/build/nsmbds-nx"}
rom="$repo/decomp/extract/baserom_nsmb_usa.nds"
echo "a22713711b5cd58dfbafc9688dadea66c59888ce  $rom" | sha1sum -c -
mkdir -p "$work/decomp"
cd "$work"
tar -C "$repo/decomp" -cf - src include libs | tar -xf - -C decomp
cp -r "$repo/port" .
python3 port/game.py test decomp
ninja -C test -j 10
cd test
# Use glibc's exit handlers on Linux.
grep -v 'exit_abort_and_flush' game.rsp >test.rsp
gcc -m32 -no-pie -fno-pie -static -O2 -g -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -I../port/video -Wl,--defsym=SDK_IRQ_STACKSIZE=0x1000,--gc-sections \
    ../port/runtime.c ../port/video/*.c ../port/sound.c ../port/test.c pointers.S @test.rsp -lm -o game
./game "$rom" 4800
timeout 45 ./game "$rom" 1200 mini
