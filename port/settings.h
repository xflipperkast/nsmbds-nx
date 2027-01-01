#pragma once
#include <stdint.h>
#include <stdbool.h>
enum { SCALE, LAYOUT, GAP, SWAP, FILTER, FPS, CORNER, SKIP, MASTER, MUSIC, EFFECTS, WIDE, HUD, ITEM, STARS, LIVES, ROOM_EDGES, AUTO_SAVE, SKIP_INTRO, PARTY_ZOOM, PARTY_CONTACT, MOD, OPTION_COUNT };
extern bool newer_active;
extern const char *mod_status;
enum { PANEL_W=1280, PANEL_H=720 };
typedef struct { int x,y,w,h; } Screen;
enum { HUD_LIFE,HUD_STARS,HUD_RESERVE,HUD_TRACK,HUD_MAP_LIFE,HUD_WORLD,HUD_HINT,HUD_COUNT };
enum { EDIT_HUD=OPTION_COUNT };
enum { CHEAT_BASE=EDIT_HUD+1,
#define CHEAT(id,group,name,note) ROW_##id,
#include "cheats.def"
#undef CHEAT
    CHEAT_END };
extern uint32_t cheat_bits[2];
extern bool hud_editing;
Screen hud_source(int id,int players);
Screen hud_bounds(int id,int players);
unsigned hud_touch(int x,int y,int players);
void hud_edit(unsigned down,unsigned held,int x,int y,int players);
typedef struct { int step,row,slide,press; } HomeMenu;
extern HomeMenu home_menu;
void menu_load(const uint8_t *rom);
void home_update(unsigned state);
void home_draw(uint32_t *pixels);
typedef struct {
    uint32_t badge[4][18][29];
    uint32_t item[9][26];
} ReserveArt;
void reserve_art(ReserveArt *art);
int home_hit(int x,int y);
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
void party_touch(int x,int y,unsigned down[4]);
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
