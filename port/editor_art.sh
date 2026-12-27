#!/bin/bash
# Run after port/test.sh using the same build directory.
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd)
work=${NSMB_BUILD_DIR:-"$HOME/build/nsmbds-nx"}
rom="$repo/decomp/extract/baserom_nsmb_usa.nds"
mkdir -p "$work/editor" "$repo/build/NSMBDS_NX"
cd "$work/editor"
gcc -Wall -O2 "$repo/port/pack_editor.c" -o pack
for i in {1..42}; do
    NX_EDIT_TEST=$i NX_EDIT_ART=0 ../test/game "$rom" 480 >theme$i.bin 2>theme$i.log
done
for i in {1..19} {25..30} {34..54}; do
    tick=480
    if [[ $i == 13 ]]; then tick=450; fi
    NX_EDIT_TEST=1 NX_EDIT_ART=$i ../test/game "$rom" "$tick" >tool$i.bin 2>tool$i.log
done
./pack
cp Editor.nxa "$repo/build/NSMBDS_NX/"
