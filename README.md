# NSMBDS_NX

Experimental native Nintendo Switch port for single-player, local co-op and Mario vs. Luigi. The game code compiles to AArch64 from the [matching decompilation](decomp/README.md). The Switch host uses libnx and deko3d. There is no DS CPU emulator.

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

## Newer DS 1.19 preview

Start with the unmodified USA `nsmb.nds` next to the NRO. Put the matching USA patch in `Mods/NewerDS.xdelta`. Press **ZL**, use **L / R** to select **Mods**, choose **Newer DS 1.19** or **Vanilla** with **Left / Right** and press **A**. This restarts the running game and discards unsaved progress. **B** cancels. A fresh NRO launch starts vanilla.

The port verifies the patch result in memory. It uses `newer.sav` and `newer.bak` for Newer, separate from `nsmb.sav` and `nsmb.bak`. On the world map press **Minus** to see Star Coins, **L / R** to browse visited worlds, **A** to travel and **B** to close.

Press **A** at the title prompt to open file select. Choose a slot with **Left / Right** and press **A** to play. **B** returns to the title. An empty slot starts the chase and story card. An existing save resumes on the map.

On the level intro, press **Minus** (DS Select), choose Mario or Luigi with **Left / Right** and confirm with **A**.

Version 0.1.34 fixes the missing red flag and unresponsive secret goal in vanilla 1-2. When widescreen activates after a room loads, the game checks for objects that became visible on either side.

Version 0.1.33 extends **Display → Widescreen** to world maps. The wide map renders at up to 4× (1368 × 768) to reduce GPU load. Levels keep your selected 3D scale. Press **Minus** to open World Select, **Left / Right** or **L / R** to browse visited worlds, **A** to travel and **B** to close. Vanilla shows the map in an overlay. Newer keeps its two-screen Star Coin selector.

Version 0.1.32 fixes sideways camera jumps in vanilla 1-2. Widescreen framing uses the room edges while the original camera handles temporary scrolling limits.

Version 0.1.31 extends water, lava and poison to the left edge in widescreen and reduces the cost of drawing castle embers at high resolutions.

Version 0.1.30 holds the widescreen camera at room edges until the player moves far enough to scroll. Rooms narrower than the widescreen view are centered. Wrapping courses keep their continuous scrolling.

Version 0.1.29 adds the course progress bar to the top center of the widescreen Level HUD. The Mega Mushroom meter takes its place while giant. Map reveals are now bounded to the current world, and first arrival in World 2 discards stray pending roads left by older tower clears.

Version 0.1.28 synchronizes terrain and sprites with the 3D camera in the original game and Newer. This fixes objects appearing to slide against the ground while walking.

Version 0.1.27 fixes a map travel bug shared by the original game and Newer. Walking to a level could overwrite the exit selector, preventing a tower clear from revealing the next road and offering to save.

Version 0.1.26 restores Newer's circular level transitions and corrects the vertical pipe launch in the original World 1 tower.

Version 0.1.25 restores the moving red coins and P-switch palette in 1-3 and enables Newer's extra sound groups. The renderer skips transparent parts of falling leaf textures. The World 1 tower can resume an interrupted road reveal after a recorded normal clear.

Version 0.1.24 adds Hammer Suit throws. Press **Run** to throw, or hold **Up** when throwing for a higher arc. It also corrects the Mega Mushroom reward icon palette and extends water across the widescreen view.

Version 0.1.23 restored the level intro sounds, Newer prize pickups and World 1 leaves. It fixed player colors on room changes, cloud scrolling in 1-1, the three fast falling blocks over spikes in 1-3 and a startup crash in boss rooms.

The port mounts all 3,149 Newer files and their directory table. It loads separate music for file select and the opening. Some custom actors, scene-specific music changes, cutscenes, bosses and menus are still missing. Later levels may be impassable. Use Vanilla for Multiplayer, LAN and Minigames.

The [Newer comparison guide](port/README.md#newer-gameplay-comparison) covers automated room loads, Yoshi coin pickups, the 1-1 vine and the replay into 1-2. Camera updates and course entry timing still differ from the patched ROM.

## Adventure

Choose **Multiplayer → Adventure**. Use **X** for Switch controller setup and **Left / Right** to choose two, three or four players. **A** opens the normal file menu. Each active player spawns in the course even if their controller is still waiting to connect.

P1 is Mario and controls the world map and file progression. Press **Y** to select a guest slot, then **Up / Down** to choose Luigi, Waluigi or Wario. Choosing a character already in play swaps the two guests. The group shares one camera that widens up to 1.25× as players spread apart. Players can push each other sideways and bounce off teammates. The screen edges keep the group together.

From 0.1.20, Adventure uses Mario vs. Luigi player collisions. When a player enters a regular pipe or door, the group follows after five seconds of gameplay. The first flagpole grab or Mega Mushroom pole destruction starts a five-second countdown to the world map.

Each player has a separate life count. Press **A** on your own controller to rejoin a surviving teammate after a death. Rejoining requires a remaining life and is disabled during boss fights. If you run out, a teammate clearing the level grants you four lives. Guest lives last for the current Adventure session. The original save format is unchanged.

This mode is experimental. Use a new file for testing. Power-ups, exits, bosses and scripted scenes still need wider campaign testing.

## Mario vs Luigi

Choose **Multiplayer → Mario vs. Luigi** on the title screen. The port uses the original two menu blocks, character selector, rules and courses.

- **Single Switch – Split Screen** opens the Switch controller setup. Pair two controllers with L + R or use SL + SR on each sideways Joy-Con. Player 1 chooses the character and rules. Player 1 is on top and player 2 is below. Each half shows the original stars and lives for both characters, the current player's coin count, the map and the reserve item. The default is three lives. Choosing Endless hides the life icons as in the original game.
- The game updates both players every tick and alternates cameras, so at 60 FPS each view refreshes 30 times per second. Each 1280×360 half shows a 568×160 view of the course. The top 32 DS rows supply the HUD, so players can briefly leave the view when jumping from high platforms. Split screen caps the 3D scale at 5×. Solo settings are unchanged.
- **Switch to Switch – LAN** requires the same build and a local ROM on each Switch. Connect both to the same trusted LAN with peer communication enabled. Select Mario on the host and Luigi on the other Switch. Mario chooses the rules. Discovery uses UDP broadcast and gameplay uses TCP, both on port 37219. B cancels a search. Settings and touch are disabled during LAN play. A dropped connection restarts the game.

The Linux test suite checks both split-screen cameras on all five arenas and a rematch on the first. Set `NSMB_TEST_LAN=1` when running `port/test.sh` to also run two native processes and compare their inputs and camera positions. LAN is experimental and needs testing on two physical consoles.

## Status

Version 0.1.15 adds an original two-button page for Adventure and Mario vs. Luigi, selectable Adventure guests, stacked life counters with the game and patch icons, and the original death animation before rejoining.

Version 0.1.14 adds capped Wario and Waluigi heads, individual lives, manual respawns, player contact and a shared zoom limit in Adventure.

Version 0.1.13 adds the Multiplayer menu and experimental shared-screen Adventure for two to four local players. The build imports Waluigi and Wario model data from the supplied patch. The Switch still loads the original game from the separate unmodified ROM.

Version 0.1.12 keeps the starting castle and repeating hills available together in World 1-1. The deko3d renderer selects the scenery for each pixel so the hills and trees scroll smoothly through both widescreen edges.

Version 0.1.11 restores the original OK button and setting arrows for player one, plus Back on the first course selection. Scrolling sprites retain their full horizontal position in widescreen and split screen, including enemies beyond either edge of the original DS view.

Version 0.1.10 zooms out both split-screen cameras to show the upper platforms and round results. A wider tile buffer keeps the terrain and animated blocks aligned at the edges. Both cameras use the same set of result graphics so the winner banner loads correctly whichever camera is active.

Version 0.1.9 submits terrain, characters and HUD sprites from the same camera together. A respawn fade on one half no longer disables the other player's display.

Version 0.1.7 expands object loading and visibility checks with the widescreen camera. The lives portrait uses the original sprite mask beside the coin count. Star Coins appear beside the timer.

Version 0.1.6 uses deko3d for both DS displays. The Switch build has no software renderer or renderer toggle. In widescreen gameplay the 3D resolution controls polygon detail. The game composites the original 2D artwork separately and draws the reserve item, Star Coins and lives at fixed proportions in Switch screen coordinates. Menus and the world map keep their DS layouts.

Version 0.1.5 adds **Display → Level widescreen**. It expands the level view to 342 × 192 logical pixels, with a matching 3D projection and wider background layers. It keeps both screens available in menus and on the world map. **Level HUD** brings the reserve item, lives and Star Coins onto the main screen. Tap the reserve item or use the binding in **Controller**. Choosing a stick click overrides its normal shortcut during levels.

The renderer uses three presentation buffers and two sets of upload buffers. The game now supplies row-specific scroll positions for backgrounds and resolves 3D world map paths by their individual node names.

Version 0.1.4 shows locked routes in gray on the lower map. Pausing freezes the active voices of paused sequences. The settings panel stops game time and saves preferences to `NSMBDS_NX.ini` beside the NRO. It offers 1× to 8× internal 3D resolution (4× by default), five layouts, a stacked screen gap, swapped displays, nearest or linear output filtering, FPS in any corner, automatic frame skipping, and master, music and effects volume. FPS counts presented game frames. The output remains 1280×720 and 2D layers retain DS detail.

Version 0.1.3 corrected pitch slides for tied sound effects, including jumping and defeating a Piranha Plant.

The log records game ticks, presented frames per second, CPU scene preparation and presentation time in microseconds, and the number of frames with 3D polygons per 300 ticks.

The Linux tests reached World 1-1 and Minigames → 1 Player → Snowball Slalom. They exercise the draw data and audio mixer. Shader output, performance and mode changes need Switch testing. Other minigames and later levels remain untested. DS Download Play and DS sound capture effects are disabled.

See [port build notes](port/README.md) for the Switch build. The separate [DS build instructions](decomp/INSTALL.md) reproduce the original DS binary.
