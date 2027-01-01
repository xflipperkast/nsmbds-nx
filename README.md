# NSMBDS_NX
[![Switch](https://img.shields.io/badge/Nintendo_Switch-Homebrew-E60012?style=for-the-badge&logo=nintendoswitch&logoColor=white)](#)
[![Ko-fi](https://img.shields.io/badge/Support_on_Ko--fi-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/flippyy)

**New Super Mario Bros. DS, running natively on Nintendo Switch.** Play the campaign in widescreen, bring up to three friends along in Adventure, or build your own courses in the level editor.

[Install](#install) · [Controls](#controls-and-settings) · [Cheats](#cheats) · [Multiplayer](#multiplayer) · [Level editor](#level-editor) · [Mods](#mods) · [Build](#build-from-source)

![Mario chasing a Mega Mushroom in World 1-1 in widescreen](docs/screenshots/vanilla-widescreen.jpg)

<details>
<summary>More Vanilla screenshots</summary>

| Original title screen | World 1 map |
| --- | --- |
| ![New Super Mario Bros. title screen and main menu](docs/screenshots/vanilla-title.jpg) | ![Mario at the first course with the lower DS map alongside](docs/screenshots/vanilla-world-map.jpg) |

</details>

## Install

1. Get `NSMBDS_NX.nro` or [build it from source](#build-from-source).
2. Rename your unmodified USA or Australia New Super Mario Bros. dump (`A2DE`, 32 MiB) to `nsmb.nds`.
3. Place both files on your Switch SD card as shown below. Hold **R** while starting a game to open full-memory hbmenu, then launch **NSMBDS_NX**.

```text
sdmc:/switch/NSMBDS_NX/
├── NSMBDS_NX.nro
├── nsmb.nds
└── Editor.nxa   (optional)
```

The NRO includes the original DS icon. Keep the ROM beside it to play. The widescreen title and player select use the game’s scenery and HUD portraits. You can leave an older `Party.nxa` in place. The game ignores it. Update `Editor.nxa` with the NRO to see course previews and enemy and boss thumbnails in the editor.

Back up your saves before updating. The port keeps `nsmb.sav`, its previous copy `nsmb.bak`, settings and `NSMBDS_NX.log` beside the NRO. If the game stops, save the log before relaunching.

## Controls and settings

| Action | Default control |
| --- | --- |
| Move | **D-pad** or **left stick** |
| Jump | **A** or **B** |
| Run or throw a fireball | Hold **X** or **Y** to run, tap to shoot as Fire Mario |
| Use a reserve item | **ZR** on a full controller, **SR** on a sideways Joy-Con, or tap the item |
| Open Settings | **ZL** |
| Cycle screen layouts | **Right stick click** |
| Use the stylus | Tap the lower DS screen. Outside levels, **ZR** taps its center. |
| Start / Select | **Plus / Minus** |
| Exit to hbmenu | **Plus + Minus** |

In Settings, use **L/R** to switch tabs, **Up/Down** to select a setting and **Left/Right** to change it. Press **B** or **ZL** to save and return. Under **Gameplay**, you can assign the reserve item to either stick click. This replaces that stick’s usual shortcut during levels.

| Gameplay setting | Default | What it does |
|---|---|---|
| Save after every level | Off | Saves the active file when you return to the world map after a clear. Wait for map controls to return before closing the game. |
| Skip intro cutscene | Off | Takes a new file straight to the world map. |
| Dynamic zoom-out | Off | Widens the shared Adventure camera as players spread apart. |
| Player collision | Off | Lets Adventure players push and bounce on each other. |

### Choose how you play

- **Widescreen** fills the display with the level or world map. **Level HUD** brings lives, Star Coins, progress and reserve items onto the main view.
- **Shaded room edges** fills the sides of narrow rooms with darkened scenery while keeping the playable area centered.
- **Layout** lets you enlarge either DS screen, stack both or show just one. Turn off Widescreen to use this layout in levels.
- **3D scale** ranges from **1× to 8×**. The widescreen title screen and world map use up to **4×**. Split screen uses up to **5×**.
- **Audio** lets you adjust the music and sound effects separately.

Open **ZL → Controls & HUD → Widescreen HUD layout** and press **A**. Use **L/R** to cycle through lives, Star Coins, reserve items, course progress, map lives, world select and map hints. Drag a box or move it with the **D-pad**. **ZL/ZR** shrink or enlarge it, **X** hides or shows it and **Y** restores its default layout. Press **B** twice to close the editor and save settings.

Adventure reserve items move together and retain their individual touch targets. The reserve shortcut still works with the box hidden. Split-screen battles keep their own layout.

![Display settings with 3D resolution, screen layout and widescreen options](docs/screenshots/display-settings.jpg)

### Cheats

Press **ZL**, use **L/R** to open **Cheats**, then press **A** to toggle a cheat. All 64 cheats are for solo courses. Conflicting choices replace each other. **Disable all** stops the effects. Toggles reset on restart, but changes to lives, items and scores can carry into your save. Rows marked **AR** adapt effects from the [US Action Replay list](https://www.cheathappens.com/13415-Nintendo_DS-New_Super_Mario_Bros_cheats) to the native engine.

The last 14 cheats let you assign one action to **L** and one to **R** during play. For example, choose **Power wheel** to cycle forms with L and **Parachute** to slow your fall while holding R. Mega form must expire before you can switch forms.

## Multiplayer

Choose **Mario Vs. Luigi** on the widescreen title menu to open Multiplayer. For local play, press **L + R** on each full controller or **SL + SR** on each sideways Joy-Con. If the game shows pairing instructions, open **HOME → Controllers → Change Grip/Order**, then return and press **A** on controller 1.

| Mode | Players | How you play |
| --- | --- | --- |
| **Adventure** | 2–4 | Share one camera as you play through the campaign. P1 controls the world map and save file. |
| **Mario vs. Luigi → Single Switch** | 2 | Play in split screen with P1 on top and P2 below. Each view has its own map and reserve item. |
| **Mario vs. Luigi → Switch to Switch** | 2 | Play over a local network with one Switch per player. |

| Adventure | Mario vs. Luigi |
| --- | --- |
| ![Four players together at the start of World 1-1](docs/screenshots/adventure.jpg) | ![Mario and Luigi competing in two stacked views](docs/screenshots/split-screen.jpg) |

### Adventure

Pick Mario, Luigi, Waluigi or Wario with **Left/Right**. Press **A** or tap **OK** to ready up. A red and yellow frame means you’re ready. Press **B** or tap **Quit** to change your choice. Once everyone is ready, P1 presses **A** or **Plus** to choose a file. P1 can also press **X** to pair controllers again.

- **Items and lives** belong to each player. A block checks the power of whoever hit it. A 1-Up goes to whoever collects it. Use your own reserve button or tap your numbered icon in widescreen.
- **Teamwork** lets you bounce off teammates when Player collision is enabled. Mega players pass through the group. Kicked or thrown Koopa shells can still hit teammates.
- **Rejoin** with **A** after losing a life if you have lives left and a teammate is still playing. Rejoining is disabled during boss fights. If you run out, a teammate clearing the course gives you four lives.
- **Doors and pipes** give you five seconds to follow. Press **Up** at the same door to move on together sooner.

Adventure is experimental. Try a new file first. Guest lives and reserves last for the current session.

<details>
<summary>Mario vs. Luigi setup and LAN play</summary>

For split screen, pick Mario and Luigi and ready up. P1 presses **A** or **Plus** to choose the rules. Both players update every tick. At 60 FPS, each camera refreshes 30 times per second.

For LAN, use Vanilla with the same build and a local ROM on each Switch. Connect both consoles to the same network with peer communication enabled. Mario hosts and chooses the rules. Luigi joins. Press **B** to cancel a search.

Discovery uses UDP broadcast and gameplay uses TCP, both on port 37219. Settings and touch are disabled during LAN play. Losing the connection restarts the game. LAN still needs testing on two physical consoles.

</details>

## Level editor

Choose **Level Editor** on the Vanilla title screen or press **X**. You have **99 course slots**, **121 parts** and **42 scenery presets**. Each course has three rooms you can connect with pipes and vines.

![Grassland course in the level editor with a Star Coin above question blocks, a trail of coins over a pipe and a stepped hill](docs/screenshots/editor-grid.png)

### Build your first course

1. **Pick a slot.** Browse with the **D-pad** and **L/R**. Press **A** to edit an empty slot or **Plus** to play a saved course.
2. **Lay out a jump.** Drag a pipe from the toolbar onto the ground. Select the coin and draw an arc over the pipe to show players where to jump. With a controller, use **L/R** to choose a tool and **A** to place it.
3. **Add a reward.** Place a question block, point at it and click the **right stick**. Choose a Super Star or another reward and press **A**.
4. **Playtest.** Press **Plus** to try the draft without saving. Press **Minus** during play to return to the grid. Use **ZL/ZR** to undo or redo edits.
5. **Save.** Press **Minus** on the grid to save the current slot. An asterisk means you still have unsaved changes.

| Choose a block reward | Pick an enemy |
| --- | --- |
| ![Question block contents with Super Star selected](docs/screenshots/editor-block.png) | ![First page of the Enemies tab with Wiggler selected](docs/screenshots/editor-enemies.png) |

Press **X** to open all six parts categories. Tap a tab or press **L/R** to switch categories and **ZL/ZR** to change pages. The quick toolbar has 11 pages.

### Add a boss fight

Open **X → Bosses**, choose one of 11 encounters and place its pipe in **Main**. During play, stand on the pipe and press **Down** to enter the arena. You can still use **Underground** and **Cloud** for bonus areas.

![Boss picker showing all 11 encounters, with Bowser selected](docs/screenshots/editor-bosses.png)

*These captures use the editor’s desktop test renderer and the optional `Editor.nxa` artwork pack. The Switch uses a different font.*

### Editor reference

<details>
<summary>Controls, playtesting and checkpoints</summary>

| While editing | Action |
| --- | --- |
| D-pad or left stick | Move the cursor |
| Right stick left / right | Scroll 16 columns |
| Click right stick | Resize Pokey or Spike Ball, edit block contents, link a pipe or open a destination room |
| Click left stick or tap Exit | Return to the title. Unsaved drafts offer Save and exit, Exit without saving or Keep editing |
| A / B | Paint / erase. Hold while moving to draw a line |
| Touch | Drag on the grid to paint, or on the bar below it to scroll |
| X | Open the tool palette, including Start and Goal |
| L / R | Cycle tools |
| Y | Switch rooms, change theme, width, timer or starting power, save a copy, reset the layout or go back to the library |
| ZL / ZR | Undo / redo |
| Minus | Save the current slot. An asterisk marks unsaved edits |
| Plus | Test the current draft without saving |

During play, press **Minus** to return to the draft. The editor displays the grid while the native engine resets in the background. Finishing the course or dying before a checkpoint also returns to the grid. Place up to two checkpoints just above solid ground in Main. Dying after activation restarts at the last checkpoint. Playtesting uses one player and does not write campaign saves. Save your draft before closing the app.

</details>

<details>
<summary>Moving parts, slopes, lifts and power-ups</summary>

- Page 4 includes **Move**. Tap a part or press A to pick it up, then tap an empty destination or press A to drop it. B cancels. Undo reverses the whole move. Use Start and Goal to move those markers.
- For slopes, choose Grassland or Hills. Place a steep or gentle slope on a row of Ground, then paint Ground against the high end. The editor adds the supporting collision tiles at play time.
- Page 5 includes seven loose power-ups and two moving lifts. Lifts are three tiles wide and travel four tiles up or to the right. Leave space for their paths.
- Loose Super Stars bounce and can be collected on contact. Stars from blocks and loose Stars use the same invincibility timer and cycling colors.

</details>

<details>
<summary>Rooms, enemies, pipe links and block contents</summary>

Each course has three 20-row rooms, each 48 to 224 columns wide, with 42 Vanilla scenery presets. Use **Y → Room** and left or right to edit Main, Underground or Cloud. Changing width repositions the goal. Leave two clear tiles for the player, a clear pole and a flat exit runway. Custom rooms can mix enemies from different DS sprite sets.

- **Enemies** has 50 enemy and hazard choices across four pages. Hang Swoops beneath solid tiles. For Skeeter, place **Tools > Water level**. Water, lava and poison each set a surface across the room, so use one liquid per room.
- To resize an enemy, point at it and **click the right stick** or tap the tool name. Choose **2 to 9 segments** for Pokey or **Small / Giant** for Spike Ball. Use the D-pad or tap a choice to preview it. Press **A** to apply or **B** to cancel. Each placement keeps its size when moved or saved.
- **Pipes** offers green, red and gold pipes. Choose a Goomba, Bob-omb or Piranha pipe directly, or paint that enemy onto a solid pipe. Leave the mouth clear. Enemy pipes keep their color when you change the enemy.
- A regular green Pipe is solid until linked. In Main, point to any part of it and click the right stick or tap the bottom-left tool name to connect it to Underground and edit that room. Pipes fit a 2 × 3 space and slide up over the floor when placed. Erase any part to remove the whole pipe.
- In Main, place one **Warp pipe** for Underground and one **Sky vine** for Cloud. Leave the vine column clear. Press Down on the pipe or climb the vine to travel. In either bonus room, move the return pipe with Goal and press Down on it to return.
- Press **A** again with the matching tool selected to open a placed link or edit a block. For a block, choose a reward and press **A** to confirm. **B** cancels.
- Place up to three Star Coins across the whole course. Flowers, bushes, decorative mushrooms and fences use the Grassland and Hills tilesets.
- Point at a placed question block or brick and click the right stick or tap the bottom-left tool name. Both accept a coin, adaptive Mushroom / Fire, Fire Flower, Super Star, 1-Up, Mini Mushroom, Mega Mushroom, Blue Shell, five coins, a vine or multiple coin hits. Bricks can also be empty. A vine inside a block is separate from the Sky vine room link.

</details>

**Course backups.** Courses live in `Levels/01.nxl` through `Levels/99.nxl` next to the NRO. Saving again keeps the previous version as a `.bak`. Back up this folder with your saves. Custom courses use the installed ROM for scenery and never replace its levels.

## Mods

> **Experimental.** Newer DS support is tested to 3-2 (bugs further expected). Save your progress before switching games.
Download the newer xdelta offline patcher zip. and get a2ddba012e5c3c2096d0be57cc273be5.xdelta rename it to NewerDS.xdelta
1. Keep the original `nsmb.nds` beside the NRO. Place the USA **Newer DS 1.19** patch at `Mods/NewerDS.xdelta`.
2. Press **ZL**, switch to **Mods** with **L/R**, choose **Newer DS 1.19** with **Left/Right** and press **A** to restart. Save first or you’ll lose unsaved progress.
3. To return to the base game, select **Vanilla** or relaunch the NRO.

### Newer DS 1.19 (USA)

| Title screen | World 1 map | Course intro | World 1-1 |
|:---:|:---:|:---:|:---:|
| ![Mario and Luigi running under the Newer DS logo](docs/screenshots/newer-title.png) | ![Mario on the autumn world map above the World 1 route](docs/screenshots/newer-world-map.png) | ![Course preview and Goldleaf Plains world badge](docs/screenshots/newer-course-intro.png) | ![Mario approaching a Goomba on a leaf-covered hill in World 1-1](docs/screenshots/newer-everbrown-meadow.png) |

- **File select** opens with **A** at the title prompt. Choose a slot with **Left/Right** and press **A** to start.
- **Character select** opens with **Minus** during the level intro. Choose Mario or Luigi and confirm with **A**.
- **Star Coins** appear when you press **Minus** on the world map. Browse visited worlds with **L/R**, travel with **A** or close with **B**.

This preview supports the USA 1.19 patch only. It keeps `newer.sav` and `newer.bak` separate from your Vanilla saves.

## Build from source

On Linux or WSL, install Python 3 with Pillow, Ninja, xdelta3 and [devkitPro’s Switch toolchain](port/README.md#build). Use a devkitA64 compiler with ILP32 support. Put `baserom_nsmb_usa.nds` and `Wario and Waluigi models.xdelta` in `decomp/extract/`, then run this from the repository root.

```sh
bash port/build.sh
```

The build produces `build/NSMBDS_NX/NSMBDS_NX.nro` and embeds the icon from your dump. Copy the contents of `build/NSMBDS_NX/` to the [SD card folder](#install).

<details>
<summary>Linux test build, optional artwork and source layout</summary>

Use a host compiler with 32-bit support. Run the tests first, then generate the optional editor artwork from your own files.

```sh
bash port/test.sh
bash port/editor_art.sh
```

Set `NSMB_TEST_LAN=1` for the two-process LAN test. See the [build notes](port/README.md) for dependencies and patch locations.

| Path | Purpose |
| --- | --- |
| `decomp/` | Matching DS source and [original build instructions](decomp/INSTALL.md) |
| `port/game.py`, `port/adapt.py` | Prepare a private build tree from the DS sources |
| `port/switch.c`, `port/settings.c` | Switch input, audio output, menus and settings |
| `port/video/`, `port/display.c` | DS screen rendering and deko3d presentation |
| `port/adventure.py`, `port/party.inc` | Local campaign co-op |
| `port/versus.c` | Mario vs. Luigi multiplayer |
| `port/editor.c` | Custom course editor |

</details>

## Credits

Switch port by xFlippy, based on [tylzars’ New Super Mario Bros. decompilation](https://github.com/tylzars/nsmbds). [Newer Super Mario Bros. DS](https://github.com/Newer-Team/NewerSMBDS) is made by the Newer Team.
Wario and waluigi model: Newluigidev on nsmbhd
This is an unofficial fan project. New Super Mario Bros. and Nintendo DS are trademarks of Nintendo. Use your own USA or Australia ROM dump.
