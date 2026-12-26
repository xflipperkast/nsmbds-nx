#pragma once

// Two full-width 1280x360 views. The first 32 DS rows are drawn by the HUD.
enum {
    SPLIT_WIDTH=568, SPLIT_TOP=32, SPLIT_HEIGHT=192-SPLIT_TOP,
    SPLIT_MARGIN=(SPLIT_WIDTH-256)/2,
    SPLIT_TILES=128*64 // 1024x512 pixels in 8x8 tiles
};
