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
gcc -Wall -Wextra -O2 -DEDITOR_TEST port/test_editor.c port/editor.c -o check-editor
scratch=$(mktemp -d)
(cd "$scratch" && "$OLDPWD/check-editor" "$rom")
(cd "$scratch" && "$OLDPWD/check-settings")
rm "$scratch/NSMBDS_NX.ini"
rmdir "$scratch"
patch="$repo/decomp/extract/newer/data/patches/a2ddba012e5c3c2096d0be57cc273be5.xdelta"
[ -f "$patch" ] || patch="$repo/decomp/extract/newer patches/a2ddba012e5c3c2096d0be57cc273be5.xdelta"
if [ -f "$patch" ]; then
    gcc -Wall -Wextra -O2 port/newer.c port/test_newer.c -lz -o check-newer
    ./check-newer "$rom" "$patch" >combined.nds
    dd if=combined.nds bs=1M skip=32 count=29644552 iflag=count_bytes status=none of=newer-test.nds
    sha1sum newer-test.nds | grep '^e06f46c3363cf67f9175d221aacd364fdede6e05 '
    # Compare against an independent decode, including bytes outside NitroFS.
    if [ -x tmp/usr/bin/xdelta3 ]; then
        tmp/usr/bin/xdelta3 -dc -s "$rom" "$patch" | cmp newer-test.nds -
    else
        xdelta3 -dc -s "$rom" "$patch" | cmp newer-test.nds -
    fi
fi
python3 "$repo/port/game.py" test decomp
ninja -C test -j 10
cd test
# Use glibc's exit handlers on Linux.
grep -v 'exit_abort_and_flush' game.rsp >test.rsp
gcc -m32 -pthread -no-pie -fno-pie -static -O2 -g -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -I../port/video -Wl,--defsym=SDK_IRQ_STACKSIZE=0x1000,--gc-sections \
    ../port/runtime.c ../port/video/*.c ../port/layers.c ../port/sound.c ../port/versus.c ../port/test.c ../port/editor.c pointers.S @test.rsp -lm -o game
./game "$rom" 4800
# Title -> custom native course, including floor collision and the goal sequence.
for theme in {1..42}; do
    end=1740
    if [[ $theme == 8 ]]; then end=3540; fi
    NX_EDIT_TEST=$theme NX_EDIT_CLEAR=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 30 ./game "$rom" "$end" 2>"editor-$theme.log"
    grep -q 'custom exit' "editor-$theme.log"
done
NX_EDIT_TEST=1 NX_EDIT_ITEMS=1 NSMB_BATCH_TEST=1 timeout 30 ./game "$rom" 540 2>editor-items.log
# Render every extended part, including transitions into the native boss arenas.
for id in {108..173} {176..184}; do
    end=540
    if (( id>=163 )); then end=800; fi
    if (( id==169 )); then end=1140; fi # Monty Tank's second particle manager
    NX_EDIT_TEST=1 NX_LINK=$id NSMB_BATCH_TEST=1 timeout 30 ./game "$rom" "$end" 2>"editor-extra-$id.log"
done
for star in 46 67 99; do
    NX_EDIT_TEST=1 NX_LINK=$star NSMB_BATCH_TEST=1 timeout 30 ./game "$rom" 1380 2>"star-$star.log"
done
for link in 1 2 3 4 6 7 44 45 {47..52}; do
    end=1500
    if (( link>=6 )); then end=880; fi
    NX_EDIT_TEST=1 NX_LINK=$link NSMB_BATCH_TEST=1 timeout 30 ./game "$rom" "$end" 2>"editor-link-$link.log"
done
codes=(2 0 9 1 7 25 5 11 26 10 4 15)
for id in {64..74} {96..107}; do
    NX_EDIT_TEST=1 NX_LINK=$id NSMB_BATCH_TEST=1 timeout 30 ./game "$rom" 840 2>"editor-content-$id.log"
    grep -qi "$(printf 'editor content %08x' "${codes[id%32]}")" "editor-content-$id.log"
done
if [ -f "$patch" ]; then
    NSMB_NEWER_TEST=1 timeout 60 ./game ../combined.nds 4650 2>&1 | tee newer-test.log
    python3 ../port/verify_newer.py ../newer-test.nds newer-test.log
    python3 ../port/compare_newer.py inputs >newer-route.txt
    NSMB_NEWER_TEST=1 NSMB_NEWER_REPLAY=1 timeout 120 ./game ../combined.nds 9400 \
        <newer-route.txt 2>newer-standard.log
    NSMB_NEWER_TEST=1 NSMB_NEWER_REPLAY=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 \
        timeout 120 ./game ../combined.nds 9400 <newer-route.txt 2>newer-wide.log
    python3 ../port/compare_newer.py regression newer-standard.log newer-wide.log
    python3 ../port/compare_newer.py inputs --vine >newer-vine.txt
    NSMB_NEWER_TEST=1 NSMB_NEWER_REPLAY=1 NSMB_VINE_TEST=1 timeout 120 ./game ../combined.nds 9400 \
        <newer-vine.txt 2>newer-vine.log
    NSMB_NEWER_TEST=1 NSMB_LUIGI_TEST=1 timeout 90 ./game ../combined.nds 3600 2>newer-luigi.log
    NSMB_NEWER_TEST=1 NSMB_HAMMER_TEST=1 timeout 90 ./game ../combined.nds 3660 2>newer-hammer.log
    NSMB_NEWER_TEST=1 NSMB_TOWER_TEST=1 timeout 90 ./game ../combined.nds 6000 2>newer-tower.log
    NSMB_NEWER_TEST=1 NSMB_WORLD2_TEST=1 NSMB_MAP_TEST=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game ../combined.nds 3500 2>newer-map.log
    grep -q 'World Select opened and closed' newer-map.log
    NSMB_NEWER_TEST=1 NSMB_WORLD2_TEST=2 timeout 60 ./game ../combined.nds 3500 2>newer-world2.log
    grep -q 'Tower save road 000000c0' newer-tower.log
    NSMB_NEWER_TEST=1 NSMB_TOWER_TEST=1 NSMB_WIDE_TEST=1 NSMB_BATCH_TEST=1 \
        timeout 90 ./game ../combined.nds 6000 2>newer-tower-wide.log
    test "$(grep -c 'Newer hammer throw' newer-hammer.log)" = 3
    grep -Eq 'Newer hammer hit +00000053' newer-hammer.log
    # Widescreen geometry at the water, end of the cavern and forest platforms.
    NSMB_SCAN_ROOMS=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 NSMB_NEWER_TEST=1 \
        timeout 90 ./game ../combined.nds 3420 >newer-scenes.txt 2>newer-water.log <<'EOF'
206 3 0 1072 443
207 3 0 4640 245
208 4 0 -1 -1
209 6 0 818 808
210 6 0 1136 894
211 6 0 1450 863
212 6 0 3264 845
213 6 0 5120 842
214 6 0 1450 863
215 14 0 -1 -1
216 0 0 -1 -1
217 0 0 4880 464
218 14 0 -1 -1
219 3 0 4840 345
220 6 0 5700 850
221 3 0 -1 -1
222 6 0 3264 845
223 19 0 -1 -1
224 2 2 -1 -1
225 13 1 -1 -1
226 7 0 1640 864
227 7 0 -1 -1
228 7 0 3100 920
EOF
    diff <(seq 206 228 | sed 's/$/ 0/') newer-scenes.txt
    NSMB_SCAN_ROOMS=1 NSMB_NEWER_TEST=1 timeout 60 ./game ../combined.nds 3420 \
        >newer-bridge.txt 2>newer-bridge.log <<'EOF'
229 19 0 864 408
EOF
    grep -qx '229 0' newer-bridge.txt
    NSMB_SCAN_ROOMS=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 NSMB_NEWER_TEST=1 \
        timeout 60 ./game ../combined.nds 3560 >newer-blocks.txt 2>newer-blocks.log <<'EOF'
230 21 0 752 592
231 21 0 752 608
EOF
    diff <(printf '230 0\n231 0\n') newer-blocks.txt
    test "$(grep -c 'red coin enabled 00000001' room-214.log)" -ge 4
    for effect in 001d0004 001d0005 001d0001 001d000b 00190000 00190004 001d000d 001d0006; do
        grep -Eq "Newer intro effect +$effect" newer-luigi.log
    done
    (ulimit -c 0
     python3 "$repo/port/check_newer_rooms.py" ./game ../combined.nds ../newer-test.nds \
         "$repo/build/newer-comparison/check")
    grep -Eq 'Newer title effect +00000ae8' newer-test.log
    for world in 0 1 2 3 4 5 6 7; do
        NSMB_NEWER_TEST=1 NSMB_TITLE_WORLD="$world" timeout 90 ./game ../combined.nds 4690
    done
    grep -Eq 'Newer scene music +00000ae5' newer-test.log
    grep -Eq 'Newer scene music +00000aee' newer-test.log
    grep -Eq 'Newer file effect +00190000' newer-test.log
    grep -Eq 'Newer file effect +001c001c' newer-test.log
fi
NSMB_TOWER_TEST=1 timeout 90 ./game "$rom" 6000 2>tower.log
# Enter World 2 from the castle, dismiss the save prompt and hold Right.
# Clean arrivals and old pending reveals must all stop at 2-1.
NSMB_WORLD2_TEST=1 NSMB_MAP_TEST=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 3500 2>wide-map.log
grep -q 'World Select opened and closed' wide-map.log
for arrival in 1 2 5; do
    NSMB_WORLD2_TEST=$arrival timeout 60 ./game "$rom" 3500 2>"world2-$arrival.log"
done
NSMB_TOWER_TEST=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 90 ./game "$rom" 6000 2>tower-wide.log
NSMB_PIPE_TEST=1 timeout 60 ./game "$rom" 3300 2>pipe.log
NSMB_PIPE_TEST=underground NSMB_BATCH_TEST=1 timeout 60 ./game "$rom" 3300 2>pipe-dual.log
NSMB_PIPE_TEST=underground NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 3300 2>pipe-wide.log
NSMB_ALIGN_TEST=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 3300 2>align.log
NSMB_SECRET_TEST=1 timeout 60 ./game "$rom" 3300 2>secret.log
NSMB_SECRET_TEST=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 3300 2>secret-wide.log
grep -q 'secret pole grabbed' secret.log
grep -q 'secret pole grabbed' secret-wide.log
for cave in 1 2; do
    NSMB_CAVE_TEST=$cave NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 2850 2>"cave-$cave.log"
done
# Underwater light layers, including a depth occlusion fallback.
for room in 13 45 49; do
    NSMB_SWIM_TEST=$room NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 3120 2>"swim-$room.log"
done
# Check both edges on every tick of a walk through lava, water and poison.
for room in 17 34 66; do
    NSMB_LIQUID_TEST=$room NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 2940 2>"liquid-$room.log"
done
grep -q 'Pipe tilt 00000000' pipe.log
grep -q 'Pipe speed 00008000' pipe.log
timeout 60 ./game "$rom" 3750 pause
timeout 60 ./game "$rom" 3300 item
timeout 45 ./game "$rom" 1200 mini
NX_TRAMPOLINE=1 timeout 45 ./game "$rom" 1200 mini
NX_MAP_MENU=1 NX_GAMEPLAY_TEST=2 timeout 60 ./game "$rom" 3000 adventure 2
NX_GAMEPLAY_TEST=12 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 4100 adventure 4
NX_GAMEPLAY_TEST=1 NSMB_TOWER_TEST=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 90 ./game "$rom" 6000
NSMB_BATCH_TEST=1 timeout 60 ./game "$rom" 3600
NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 3600
# Join the same tower door in either order before the forced follow.
for first in 1 2; do
    NSMB_DOOR_TEST=$first NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 3600 adventure 2 2>"door-$first.log"
    grep -q 'door joined' "door-$first.log"
done
NX_CAMERA_TEST=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 3500 adventure 2 2>party-camera.log
for axis in x y; do
    NX_SPREAD_TEST=$axis NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 3840 adventure 2 2>"party-spread-$axis.log"
done
NX_ITEM_TEST=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 3700 adventure 4 2>party-items.log
NX_MEGA_TEST=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 4810 adventure 4 2>party-mega-1.log
for player in 2 3 4; do
    NX_STOMP_TEST=$player NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 3520 adventure 4 2>"party-stomp-$player.log"
    NX_MEGA_TEST=$player NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 4510 adventure 4 2>"party-mega-$player.log"
done
NX_LUIGI_FIRST=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 4100 adventure 2 2>party-luigi.log
NX_REVERSE_ROSTER=1 NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 4100 adventure 4 2>party-reverse.log
for players in 2 3 4; do
    NSMB_BATCH_TEST=1 NSMB_WIDE_TEST=1 timeout 60 ./game "$rom" 4100 adventure "$players"
done
NX_HOME_TEST=1 NSMB_BATCH_TEST=1 timeout 45 ./game "$rom" 1200 mini
NX_TITLE_IDLE=1 NSMB_BATCH_TEST=1 timeout 45 ./game "$rom" 1800
NX_LUIGI_FIRST=1 NSMB_BATCH_TEST=1 timeout 60 ./game "$rom" 6000 split 2>split-luigi.log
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
