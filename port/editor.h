#pragma once
#include <stdint.h>
#include <stdbool.h>
enum { COLS=224, ROWS=20, SLOTS=99, COURSE_BYTES=16384 };
enum { EMPTY,GROUND,STONE,BRICK,QUESTION,POWER,COIN,PIPE,GOOMBA,GREEN,RED,BOMB,
       SPRING,HAMMER,FIRE,BOOMERANG,DRY,THWOMP,FISH,STARCOIN,START,GOAL,
       UNDERPIPE,VINE,CHECKPOINT,FLOWER,BLUEFLOWER,BUSH,SMALLBUSH,MUSHDECOR,FENCE,MULTI,STARBRICK,
       MOVE_TOOL,RAMP_A,RAMP_B,GENTLE_A,GENTLE_B,FILL,EDGE,LEDGE,DECOR,CAP_A,CAP_B,
       PICKUP,PICK_FIRE,PICK_STAR,PICK_LIFE,PICK_MINI,PICK_SHELL,PICK_MEGA,LIFT_Y,LIFT_X,END_A,END_B,TOOLS };
typedef struct {
    uint8_t theme,width,sx,sy,gx,gy,timer,power;
    uint8_t grid[ROWS][COLS];
 } Room;
typedef struct { Room rooms[3]; } Level;
enum { QBASE=64,BBASE=96,CONTENTS=12 };
// Keep the original art indices and saved block contents stable.
enum { BEFORE_EXTRA=BBASE+CONTENTS-1,
#define PART(id,name,kind,param) id,
#include "editor_parts.inc"
#undef PART
       PART_END, EXTRA=PARAGOOMBA };
// Per-placement variants occupy unused grid bytes, outside the toolbar
// and art tables. Existing Pokeys and balls retain their original sizes.
enum { POKEY_TWO=176, POKEY_NINE=POKEY_TWO+7, GIANT_BALL=184 };
static inline int pokey_height(int id){
    return id==POKEY?6:id>=POKEY_TWO && id<=POKEY_NINE?id-POKEY_TWO+2:0;
}
static inline bool sized_enemy(int id){
    return pokey_height(id) || id==IRON_BALL || id==GIANT_BALL;
}
static inline int enemy_variant(int id,int choice){
    return pokey_height(id)?(choice==4?POKEY:POKEY_TWO+choice):(choice?GIANT_BALL:IRON_BALL);
}
static inline bool pipe_part(int id){return id==PIPE || id==UNDERPIPE || (id>=RED_PIPE && id<PART_END);}
static inline bool boss_part(int id){return id>=BOWSER && id<PART_END;}
static inline int pipe_color(int id){return id>=RED_PIPE && id<BOWSER?(id-RED_PIPE+1)%3:0;}
extern const char *const contents[];
int base_tool(int id);
int block_content(int id);
bool landscape_part(int id);
int part_width(int id);
int part_height(int id);
void room_new(Room *room,int area);
const char *level_area(const Level *l,int area,const uint8_t *rom,void *course,void *terrain);
int editor_area(int area,void *data,void *terrain);
typedef struct { const char *name; int file,ground; uint32_t sky; } Theme;
extern const Theme themes[];
extern const int theme_count;
extern const char *const tools[];
void level_checkpoint(void *data,unsigned checkpoint_x,unsigned checkpoint_y);
void level_new(Level *l);
bool level_valid(const Level *l);
const char *level_build(const Level *l,const uint8_t *rom,void *course,void *terrain);
int level_read(int slot,Level *l);
bool level_write(int slot,const Level *l);
extern bool editor_title,editor_active,editor_playing;
void editor_draw(uint32_t *pixels);
void editor_open(bool resume);
int editor_step(unsigned down,unsigned held,int tx,int ty,bool tap,void *course,void *terrain);
