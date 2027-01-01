#!/usr/bin/env bash
# Run with bash under WSL/Linux. Keep the matching decomp and ROM untouched.
set -euo pipefail
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export PATH="$DEVKITPRO/devkitA64/bin:$DEVKITPRO/tools/bin:$PATH"
repo=$(cd "$(dirname "$0")/.." && pwd)
work=${NSMB_BUILD_DIR:-"$HOME/build/nsmbds-nx"}
rom="$repo/decomp/extract/baserom_nsmb_usa.nds"
echo "a22713711b5cd58dfbafc9688dadea66c59888ce  $rom" | sha1sum -c -
mkdir -p "$work/decomp" "$repo/build/NSMBDS_NX"
cd "$work"
tar -C "$repo/decomp" -cf - src include libs | tar -xf - -C decomp
cp -r "$repo/port" .
python3 "$repo/port/game.py" nx decomp
ninja -C nx -j 10
cd nx
aarch64-none-elf-gcc -mabi=ilp32 -ffixed-x18 -Os -ffreestanding -fno-pic -fno-pie -ffunction-sections -fdata-sections -c ../port/runtime.c ../port/import.S pointers.S
aarch64-none-elf-ld -m aarch64elf32 -T ../port/game.ld --gc-sections runtime.o import.o pointers.o @game.rsp -o game.elf
aarch64-none-elf-objcopy -O binary game.elf game.bin
cd ..
uam -s frag -o hud.dksh port/hud.frag
uam -s comp -o layers.dksh port/layers.comp
uam -s vert -o scene.vert.dksh port/scene.vert
uam -s frag -o scene.frag.dksh port/scene.frag
uam -s frag -o modulate.frag.dksh port/modulate.frag
cat > image.S <<'ASM'
.section .rodata
.balign 64
.global game_image,game_end
game_image:
.incbin "nx/game.bin"
game_end:
.balign 256
.global scene_vert,scene_frag,scene_modulate,scene_layers,scene_hud,scene_end
scene_vert:
.incbin "scene.vert.dksh"
.balign 256
scene_frag:
.incbin "scene.frag.dksh"
.balign 256
scene_modulate:
.incbin "modulate.frag.dksh"
.balign 256
scene_layers:
.incbin "layers.dksh"
.balign 256
scene_hud:
.incbin "hud.dksh"
scene_end:
ASM
nx="$DEVKITPRO/libnx"
aarch64-none-elf-gcc -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE -O3 -ffunction-sections -fdata-sections \
    -fno-strict-aliasing -D__SWITCH__ -Iport/video -I"$nx/include" -L"$nx/lib" -specs="$nx/switch.specs" \
    -I"$DEVKITPRO/portlibs/switch/include/freetype2" -I"$DEVKITPRO/portlibs/switch/include" -L"$DEVKITPRO/portlibs/switch/lib" \
    port/switch.c port/newer.c port/versus.c port/display.c port/layers.c port/settings.c port/editor.c port/sound.c port/enter.S port/video/*.c image.S -ldeko3d -Wl,--start-group -lfreetype -lpng -lz -lbz2 -lharfbuzz -Wl,--end-group -lstdc++ -lm -lnx -o NSMBDS_NX.elf
nacptool --create NSMBDS_NX xFlippy 1.0.0 NSMBDS_NX.nacp
python3 "$repo/port/banner_icon.py" "$rom" banner.jpg
elf2nro NSMBDS_NX.elf NSMBDS_NX.nro --icon=banner.jpg --nacp=NSMBDS_NX.nacp
cp NSMBDS_NX.nro "$repo/build/NSMBDS_NX/"
if ! cmp -s "$rom" "$repo/build/NSMBDS_NX/nsmb.nds"; then
    cp "$rom" "$repo/build/NSMBDS_NX/nsmb.nds"
fi
patch="$repo/decomp/extract/newer/data/patches/a2ddba012e5c3c2096d0be57cc273be5.xdelta"
[ -f "$patch" ] || patch="$repo/decomp/extract/newer patches/a2ddba012e5c3c2096d0be57cc273be5.xdelta"
if [ -f "$patch" ]; then
    echo "e8d35f4633ded1592d691929c8f8f4f5a3a1a40d  $patch" | sha1sum -c -
    mkdir -p "$repo/build/NSMBDS_NX/Mods"
    cp "$patch" "$repo/build/NSMBDS_NX/Mods/NewerDS.xdelta"
fi
ls -l "$repo/build/NSMBDS_NX"
