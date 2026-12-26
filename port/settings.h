#pragma once
#include <stdint.h>
#include <stdbool.h>
enum { SCALE, LAYOUT, GAP, SWAP, FILTER, FPS, CORNER, SKIP, MASTER, MUSIC, EFFECTS, WIDE, HUD, ITEM, STARS, LIVES, OPTION_COUNT };
enum { PANEL_W=1280, PANEL_H=720 };
typedef struct { int x,y,w,h; } Screen;
extern int option[OPTION_COUNT], fps, selection;
extern bool menu,course_active;
extern int versus_mode,split_eye;
extern uint32_t split_marker;
extern int page;
void settings_page(int direction);
void settings_move(int direction);
bool fullscreen_course(void);
void settings_open(void);
void settings_close(void);
Screen screen_bounds(int screen);
void settings_load(void);
bool settings_save(void);
void settings_change(int delta);
void settings_draw(uint32_t *pixels);
