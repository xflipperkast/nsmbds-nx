# Native Switch port

## Build

For Adventure, install `xdelta3` and place the supplied `Wario and Waluigi models.xdelta` in `decomp/extract/` beside the unmodified ROM. Both builds and host tests decode the patch in memory and extract only the body and head models, life icons and their palette. Only the original ROM and the resulting NRO go on the Switch.

For optional Newer DS support, leave `a2ddba012e5c3c2096d0be57cc273be5.xdelta` in `decomp/extract/newer/data/patches/` or `decomp/extract/newer patches/`. The build verifies it and copies it to `Mods/NewerDS.xdelta`. The loader accepts the USA 1.19 output only. Native UI and course adaptations reference the [Newer Team source](https://github.com/Newer-Team/NewerSMBDS/tree/26fa83495f5942e8bf0a6b51a7a571f3ad16f782/Assembly). The VCDIFF decoder is adapted from the supplied MKDS Switch project. Host patch tests require zlib development headers.

To compare a Switch run with the independently patched image, enter Newer World 1-1 first, exit the NRO and copy its log. Run `python3 port/verify_newer.py build/newer-reference-1.19.nds build/switch028.log`. The check covers the number of matching mounted file ranges, player animations, opening tiles, world file table, mounted course and sound archive, theme number and four decoded graphics buffers. It does not validate audio playback or compare the entire DS address space.

The settings overlay uses the console's shared standard font. Install the devkitPro Switch portlibs for FreeType, HarfBuzz, libpng, bzip2 and zlib.

Use Linux or WSL with Python 3, Ninja and devkitPro's Switch toolchain including libnx, deko3d, elf2nro and nacptool. The installed devkitA64 GCC must support `-mabi=ilp32`. Put your dump at `decomp/extract/baserom_nsmb_usa.nds` and run from the project root.

```sh
bash port/build.sh
```

The output is `build/NSMBDS_NX/`. The script uses `$HOME/build/nsmbds-nx` for intermediate files. Set `NSMB_BUILD_DIR` to choose another dedicated scratch directory.

## Runtime

The build requires `uam` to compile `layers.comp`, `scene.vert`, `scene.frag`, `modulate.frag` and `hud.frag`. The NRO embeds all five shaders. The CPU prepares sprite lists, textures and geometry. The compute shader renders the DS tile layers and sprites, then deko3d combines those layers with the polygons. Display capture reads back the GPU target at DS resolution and writes the result to the requested VRAM bank. Only the Linux regression harness includes software rasterizers.

- `game.py` and `adapt.py` convert the matching sources in a private build tree. They handle CodeWarrior syntax, ARM assembly replacements, C++ member function pointers and hardware access. All overlays link into a single executable. The ROM overlay table supplies metadata only.
- `game.ld` and `import.S` link a native AArch64 game with 32-bit pointers at 0x90000000. `enter.S` switches to a stack below 4 GiB. The LP64 Switch host maps the game's code and data separately and supplies a callback for I/O.
- `runtime.c` supplies memory transfers, fixed-point math, synchronous jobs, frame callbacks, backup storage and decompression. The matching file system uses the external ROM as a read-only source. Three in-memory archives come from the compressed ARM9 data at runtime.
- The architecture and mapping approach follow the user-provided MKDS_RE_NX project. The geometry command processor, software 2D and 3D renderers, texture decoding and related headers under `video/` are adapted from its `port/platform` directory. `video/screen.c` captures the game registers and video memory. `display.c` uploads both screens to deko3d and scales them into the selected layout.
- The game loads its sound archive from the external ROM and sends NitroSDK command lists to `sound.c`, adapted from the same MKDS project. The player runs on the game thread and mixes 800 stereo frames per video frame. `switch.c` submits 48 kHz signed 16-bit PCM through libnx audout. If audio initialization fails, the mixer keeps game timing and command completion running.

## Local regression test

The settings test checks layout bounds, touch centres, menu drawing and saving and loading in a temporary directory. The pause test presses Start twice in World 1-1. It checks for two seconds of silence while paused and confirms playback resumes.

The second test selects Minigames, restarts the native program with the same in-memory save and taps through to Snowball Slalom. The additional `NSMB_BATCH_TEST` runs validate vertex counts and texture ranges without executing Switch shaders. Set `NSMB_SERIAL=1` for a single-threaded comparison.

Run `bash port/test.sh` on x86 Linux with 32-bit GCC and static multilib libraries. The test runs the game code directly, drives input through a new game and captures frames every 60 ticks. It checks for sustained audio during the menus and World 1-1 and reports peak sample levels. Its temporary save stays in memory. It does not exercise the Switch loader, display, audio device or SD writes.
