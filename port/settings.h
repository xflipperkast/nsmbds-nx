#pragma once
#include <stdint.h>
#include <stdbool.h>
enum { SCALE, LAYOUT, GAP, SWAP, FILTER, FPS, CORNER, SKIP, MASTER, MUSIC, EFFECTS, WIDE, HUD, ITEM, STARS, LIVES, ROOM_EDGES, MOD, OPTION_COUNT };
extern bool newer_active;
extern const char *mod_status;
enum { PANEL_W=1280, PANEL_H=720 };
typedef struct { int x,y,w,h; } Screen;
extern int option[OPTION_COUNT], fps, selection;
extern bool menu,course_active;
extern unsigned map_active;
bool fullscreen_map(void);
extern int versus_mode,split_eye;
enum { PARTY_ADVENTURE=1, PARTY_VERSUS=2, PARTY_PAIRING=3 };
typedef struct {
    int mode,count,who[4];
    unsigned ready,connected;
    const uint16_t *faces;
} PartySelect;
extern PartySelect party_select;
void party_open(int mode,int count,const uint16_t *faces);
int party_step(const unsigned down[4],unsigned connected);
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
