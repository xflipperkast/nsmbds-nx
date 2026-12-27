# Native Switch port

## Build

For Adventure, install `xdelta3` and place the supplied `Wario and Waluigi models.xdelta` in `decomp/extract/` beside the unmodified ROM. Both builds and host tests decode the patch in memory and extract only the body and head models, life icons and their palette. Only the original ROM and the resulting NRO go on the Switch.

For optional Newer DS support, leave `a2ddba012e5c3c2096d0be57cc273be5.xdelta` in `decomp/extract/newer/data/patches/` or `decomp/extract/newer patches/`. The build verifies it and copies it to `Mods/NewerDS.xdelta`. The loader accepts the USA 1.19 output only. Native UI and course adaptations reference the [Newer Team source](https://github.com/Newer-Team/NewerSMBDS/tree/26fa83495f5942e8bf0a6b51a7a571f3ad16f782/Assembly). The VCDIFF decoder is adapted from the supplied MKDS Switch project. Host patch tests require zlib development headers.

To check assets on Switch, start Newer from a fresh launch, enter World 1-1 as the first course, exit the NRO and copy its log. Run `python3 port/verify_newer.py --switch build/NewerDS-1.19-USA.nds build/NSMBDS_NX.log`. The Switch log covers mounted file ranges, animations, opening tiles, world files, course, sound archive, theme and four graphics buffers. The host test also probes power-ups, scores and item palettes.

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

## Newer gameplay comparison

The xdelta check covers every byte in the patched image. The native port must also implement the behavior of Newer's ARM code. With the patch present, `bash port/test.sh` runs the same 4,894 input ticks in standard and widescreen modes. It checks every logged field between the two native runs and the final room, position, lives, coins and score against the patched 1-2 result.

The same suite selects Luigi, checks the level intro sound requests and mixed audio, and climbs the vine in 1-1. The vine test checks the player palette after the warp and returns to the main room. Add `--vine` to both reference and comparison commands below to compare this route with a DS trace.

The room check reads the World 1–8 course tables and boots each populated room in a separate host process with a temporary save. It also checks the three red blocks over the spikes in 1-3 and tries to collect each Yoshi coin with a valid camera view. These checks place the player near the objects. They do not prove the objects can be reached from the start of the course.

The Hammer Suit test starts with power 5, throws at the first enemy, and checks for 200 points and an extra life from a spawned Mega Mushroom reward. A separate 1-2 test checks both projected edges of the water strip in the widescreen GPU batch.

The 1-3 checks compare the P-switch colors and red coins before and after the ring event. The test sets the event directly. The widescreen test also measures the area of submitted leaf triangles, including offscreen geometry. This measures rendering work, not console FPS.

The World 1 tower tests walk from 1-3 to the tower in both games at standard width and widescreen. They check the exit selector on arrival, spawn Mario at the boss door, enter it, start Bowser Jr.'s defeat sequence, accept the save prompt and walk to 1-4. They inspect the temporary save for the normal clear and open road. Newer also has checks for sound group 57 and the opening wipe. A separate original-game test has Mario enter the tower pipe and checks his launch speed and angle.

Open `build/newer-comparison/check/index.html` to filter failed or changed frames and rooms with missing actors. The first successful run records native frame hashes in `baseline.json` there. Later runs fail on changes without replacing that baseline. This is a regression check against the native build. It cannot certify pixel accuracy, a complete playthrough or the Switch GPU. The patch contains four empty room slots and one coin outside the playable views.

To repeat just the room checks after building the host test, run the following from the project root. Add `--record` only after reviewing intended changes.

```sh
work=${NSMB_BUILD_DIR:-"$HOME/build/nsmbds-nx"}
python3 port/check_newer_rooms.py "$work/test/game" "$work/combined.nds" "$work/newer-test.nds" build/newer-comparison/check
```

For an independent reference, use a separately patched USA 1.19 ROM. The optional PC reference tool uses `py-desmume==0.0.9` and Pillow. It runs a temporary ROM copy with a fresh save. Neither dependency ships in the NRO.

```sh
python3 port/compare_newer.py reference build/NewerDS-1.19-USA.nds build/newer-reference --frames 5 845 905 2525 2705 4505
work=${NSMB_BUILD_DIR:-"$HOME/build/nsmbds-nx"}
python3 port/compare_newer.py compare build/newer-reference/ds.log "$work/test/newer-standard.log"
```

Tick zero is room 0 with the timer at `400*4096 - 108*92`. Each row records the next button mask, held buttons, room, timer, player position, camera origin, coins, score and lives before advancing. The reference samples at a DS frame boundary and the port samples at input polling. A one-tick offset can occur within the same game update. The comparison reports the first mismatch per field, rejects incomplete traces and exits nonzero on any difference. It does not grade individual pixels, audio or unvisited levels.
