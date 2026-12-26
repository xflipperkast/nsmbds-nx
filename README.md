# NSMBDS_NX

Experimental native Nintendo Switch port for single-player testing. The game code compiles to AArch64 from the [matching decompilation](decomp/README.md). The Switch host uses libnx and deko3d. There is no DS CPU emulator.

## Hardware test

Copy the entire `build/NSMBDS_NX` folder into `switch` on the SD card.

```text
sdmc:/switch/NSMBDS_NX/
    NSMBDS_NX.nro
    nsmb.nds
```

Use your own unmodified USA / Australia A2DE dump. The NRO verifies the 32 MiB ROM on every launch and reads the game assets from it. The ROM stays separate. Keep a backup of any existing saves before testing.

Hold **R** while launching a game to open full-memory hbmenu. Launch **NSMBDS_NX**. Choose Mario Game, then a new file. After the intro, move right from the starting node and press A to enter World 1-1.

| Switch input | Action |
| --- | --- |
| D-pad or left stick | Move |
| A, B, X, Y, L, R | Corresponding DS buttons |
| Plus, Minus | Start, Select |
| ZL | Open settings. L and R switch tabs. Use directions to select and change values. B or ZL saves and closes |
| Right stick click | Cycle large top, large bottom, stacked, top only and bottom only |
| Left stick click | Optional reserve item binding under Controller |
| Touch the lower DS display | Stylus |
| ZR | Use the reserve item in levels. Touch the center of the lower display elsewhere |
| Plus and Minus together | Exit |

The port writes `nsmb.sav` (8 KiB), a previous-save backup `nsmb.bak`, and `NSMBDS_NX.log` beside the NRO. If the game stops, keep the log before relaunching. Include the last screen you saw and any Switch error code in the test report.

Version 0.1.1 adds stereo sound from the external ROM. When updating from 0.1.0, replace only the NRO and relaunch the game. Check for music on the title screen and sound effects when moving the menu cursor or jumping. If the game stays silent, exit with **Plus and Minus** and check the log for `stereo audio started`, `first nonzero audio submitted` or an `audout` error.

## Status

Version 0.1.6 uses deko3d for both DS displays. The Switch build has no software renderer or renderer toggle. In widescreen gameplay the 3D resolution controls polygon detail. The game composites the original 2D artwork separately and draws the reserve item, Star Coins and lives at fixed proportions in Switch screen coordinates. Menus and the world map keep their DS layouts.

Version 0.1.5 adds **Display → Level widescreen**. It expands the level view to 342 × 192 logical pixels, with a matching 3D projection and wider background layers. It keeps both screens available in menus and on the world map. **Level HUD** brings the reserve item, lives and Star Coins onto the main screen. Tap the reserve item or use the binding in **Controller**. Choosing a stick click overrides its normal shortcut during levels. Objects can still pop in at the sides because game logic uses the original DS boundaries.

The renderer uses three presentation buffers and two sets of upload buffers. The game now supplies row-specific scroll positions for backgrounds and resolves 3D world map paths by their individual node names.

Version 0.1.4 shows locked routes in gray on the lower map. Pausing freezes the active voices of paused sequences. The settings panel stops game time and saves preferences to `NSMBDS_NX.ini` beside the NRO. It offers 1× to 8× internal 3D resolution (4× by default), five layouts, a stacked screen gap, swapped displays, nearest or linear output filtering, FPS in any corner, automatic frame skipping, and master, music and effects volume. FPS counts presented game frames. The output remains 1280×720 and 2D layers retain DS detail.

Version 0.1.3 corrected pitch slides for tied sound effects, including jumping and defeating a Piranha Plant.

The log records game ticks, presented frames per second, CPU scene preparation and presentation time in microseconds, and the number of frames with 3D polygons per 300 ticks.

The Linux tests reached World 1-1 and Minigames → 1 Player → Snowball Slalom. They exercise the draw data and audio mixer. Shader output, performance and mode changes need Switch testing. Other minigames and later levels remain untested. Wireless play and DS sound capture effects are disabled.

See [port build notes](port/README.md) for the Switch build. The separate [DS build instructions](decomp/INSTALL.md) reproduce the original DS binary.
