# Native Switch port

## Build

Use Linux or WSL with Python 3, Ninja and devkitPro's Switch toolchain including libnx, deko3d, elf2nro and nacptool. The installed devkitA64 GCC must support `-mabi=ilp32`. Put your dump at `decomp/extract/baserom_nsmb_usa.nds` and run from the project root.

```sh
bash port/build.sh
```

The output is `build/NSMBDS_NX/`. The script uses `$HOME/build/nsmbds-nx` for intermediate files. Set `NSMB_BUILD_DIR` to choose another dedicated scratch directory.

## Runtime

- `game.py` and `adapt.py` convert the matching sources in a private build tree. They handle CodeWarrior syntax, ARM assembly replacements, C++ member function pointers and hardware access. All overlays link into a single executable. The ROM overlay table supplies metadata only.
- `game.ld` and `import.S` link a native AArch64 game with 32-bit pointers at 0x90000000. `enter.S` switches to a stack below 4 GiB. The LP64 Switch host maps the game's code and data separately and supplies a callback for I/O.
- `runtime.c` supplies memory transfers, fixed-point math, synchronous jobs, frame callbacks, backup storage and decompression. The matching file system uses the external ROM as a read-only source. Three in-memory archives come from the compressed ARM9 data at runtime.
- The architecture and mapping approach follow the user-provided MKDS_RE_NX project. The geometry command processor, software 2D and 3D renderers, texture decoding and related headers under `video/` are adapted from its `port/platform` directory. `video/screen.c` captures the game registers and video memory. `display.c` uploads both screens to deko3d and scales them into the selected layout.
- The game loads its sound archive from the external ROM and sends NitroSDK command lists to `sound.c`, adapted from the same MKDS project. The player runs on the game thread and mixes 800 stereo frames per video frame. `switch.c` submits 48 kHz signed 16-bit PCM through libnx audout. If audio initialization fails, the mixer keeps game timing and command completion running.

## Local regression test

Run `bash port/test.sh` on x86 Linux with 32-bit GCC and static multilib libraries. The test runs the game code directly, drives input through a new game and captures frames every 60 ticks. It checks for sustained audio during the menus and World 1-1 and reports peak sample levels. Its temporary save stays in memory. It does not exercise the Switch loader, display, audio device or SD writes.
