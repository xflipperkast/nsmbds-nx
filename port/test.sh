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
gcc -Wall -Wextra -O2 port/settings.c port/test_settings.c -o check-settings
scratch=$(mktemp -d)
(cd "$scratch" && "$OLDPWD/check-settings")
rm "$scratch/NSMBDS_NX.ini"
rmdir "$scratch"
python3 port/game.py test decomp
ninja -C test -j 10
cd test
# Use glibc's exit handlers on Linux.
grep -v 'exit_abort_and_flush' game.rsp >test.rsp
gcc -m32 -pthread -no-pie -fno-pie -static -O2 -g -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -I../port/video -Wl,--defsym=SDK_IRQ_STACKSIZE=0x1000,--gc-sections \
    ../port/runtime.c ../port/video/*.c ../port/layers.c ../port/sound.c ../port/versus.c ../port/test.c pointers.S @test.rsp -lm -o game
./game "$rom" 4800
timeout 60 ./game "$rom" 3750 pause
timeout 60 ./game "$rom" 3300 item
timeout 45 ./game "$rom" 1200 mini
NSMB_BATCH_TEST=1 timeout 60 ./game "$rom" 3600
NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 3600
NSMB_BATCH_TEST=1 timeout 45 ./game "$rom" 1200 mini
NSMB_BATCH_TEST=1 timeout 60 ./game "$rom" 6000 split 2>split.log
for arena in 1 2 3 4; do
    NSMB_TEST_ARENA=$arena NSMB_BATCH_TEST=1 timeout 60 ./game "$rom" 6000 split 2>"split-$arena.log"
done
if [[ ${NSMB_TEST_LAN:-0} == 1 ]]; then
    timeout 60 ./game "$rom" 6000 join 2>join.log &
    child=$!
    timeout 60 ./game "$rom" 6000 host 2>host.log
    wait "$child"
    diff <(grep '^state ' host.log) <(grep '^state ' join.log)
fi
