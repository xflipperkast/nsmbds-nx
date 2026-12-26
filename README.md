# NSMBDS_NX

Experimental native Nintendo Switch port. The first build targets single-player testing. The game code compiles to AArch64 from the [matching decompilation](decomp/README.md). The Switch host uses libnx and deko3d. There is no DS CPU emulator.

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
| Right stick click | Cycle between large top, large bottom and stacked screens |
| Touch the lower DS display | Stylus |
| ZR | Touch the center of the lower display |
| Plus and Minus together | Exit |

The port writes `nsmb.sav` (8 KiB), a previous-save backup `nsmb.bak`, and `NSMBDS_NX.log` beside the NRO. If the game stops, keep the log before relaunching. Include the last screen you saw and any Switch error code in the test report.

## Status

A native 32-bit Linux smoke test reached World 1-1, collected coins, lost a life and returned to the map. Switch hardware, save persistence on SD, later levels and minigames still need testing. Audio and wireless play are disabled. The intro has rendering errors. The current graphics path rasterizes the game in software at DS resolution and uses deko3d for screen composition and presentation.

See [port build notes](port/README.md) for the Switch build. The separate [DS build instructions](decomp/INSTALL.md) reproduce the original DS binary.
