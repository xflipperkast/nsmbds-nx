#!/usr/bin/env bash
# Run after building the host test game. Only the four player meshes are drawn.
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd)
work=${NSMB_BUILD_DIR:-"$HOME/build/nsmbds-nx"}
rom="$repo/decomp/extract/baserom_nsmb_usa.nds"
mkdir -p "$repo/build/NSMBDS_NX"
cd "$work/test"
NX_PORTRAITS=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 3250 adventure 4 >party.raw 2>party-art.log
test "$(wc -c < party.raw)" = 786432
cp party.raw "$repo/build/NSMBDS_NX/Party.nxa"
