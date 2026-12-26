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
python3 port/game.py nx decomp
ninja -C nx -j 10
cd nx
aarch64-none-elf-gcc -mabi=ilp32 -ffixed-x18 -Os -ffreestanding -fno-pic -fno-pie -ffunction-sections -fdata-sections -c ../port/runtime.c ../port/import.S pointers.S
aarch64-none-elf-ld -m aarch64elf32 -T ../port/game.ld --gc-sections runtime.o import.o pointers.o @game.rsp -o game.elf
aarch64-none-elf-objcopy -O binary game.elf game.bin
cd ..
cat > image.S <<'ASM'
.section .rodata
.balign 64
.global game_image,game_end
game_image:
.incbin "nx/game.bin"
game_end:
ASM
nx="$DEVKITPRO/libnx"
aarch64-none-elf-gcc -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE -O3 -ffunction-sections -fdata-sections \
    -fno-strict-aliasing -D__SWITCH__ -Iport/video -I"$nx/include" -L"$nx/lib" -specs="$nx/switch.specs" \
    port/switch.c port/display.c port/sound.c port/enter.S port/video/*.c image.S -ldeko3d -lstdc++ -lm -lnx -o NSMBDS_NX.elf
nacptool --create NSMBDS_NX xFlippy 0.1.2 NSMBDS_NX.nacp
elf2nro NSMBDS_NX.elf NSMBDS_NX.nro --icon="$nx/default_icon.jpg" --nacp=NSMBDS_NX.nacp
cp NSMBDS_NX.nro "$repo/build/NSMBDS_NX/"
if ! cmp -s "$rom" "$repo/build/NSMBDS_NX/nsmb.nds"; then
    cp "$rom" "$repo/build/NSMBDS_NX/nsmb.nds"
fi
ls -l "$repo/build/NSMBDS_NX"
