#include <assert.h>
#include <stdlib.h>
#include <unistd.h>
#include "settings.c"
static uint32_t pixels[PANEL_W*PANEL_H],data[4096],terrain[4096];
static void key(int k){
    editor_step(k,k,-1,-1,false,data,terrain);
    editor_step(0,0,-1,-1,false,data,terrain);
    editor_draw(pixels);
}
int main(int argc,char **argv){
    assert(argc==2 && access("Levels",F_OK)!=0);
    uint8_t *rom=malloc(0x2000000);
    FILE *f=fopen(argv[1],"rb");
    assert(f && fread(rom,1,0x2000000,f)==0x2000000);
    fclose(f);
    editor_draw(pixels);editor_open(false);
    assert(mode==LIBRARY && !status[0]);
    key(1);key(1);
    assert(course.grid[16][2]==GROUND);
    key(4096);assert(!course.grid[16][2]);
    key(8192);assert(course.grid[16][2]==GROUND);
    key(2);key(1024);key(16);key(1);key(2048);key(16);key(2);
    assert(course.theme==1 && !course.grid[16][2]);
    key(4);assert(!dirty);
    // Touch-drag across skipped columns, undo in one step and scroll to the exit.
    editor_step(0,0,GX+CELL*4,GY+CELL*10,true,data,terrain);
    editor_step(0,0,GX+CELL*12,GY+CELL*10,false,data,terrain);
    key(0);
    for(int x=4;x<=12;x++)assert(course.grid[top_row+10][x]==STONE);
    key(4096);
    for(int x=4;x<=12;x++)assert(!course.grid[top_row+10][x]);
    editor_step(0,0,196+GOOMBA*80+20,36,true,data,terrain);
    editor_step(0,0,GX+CELL*5,GY+CELL*3,false,data,terrain);
    editor_draw(pixels);
    editor_step(0,0,GX+CELL*5,GY+CELL*9,false,data,terrain);
    key(0);
    assert(course.grid[top_row+9][5]==GOOMBA && !course.grid[top_row+3][5]);
    key(4096);
    editor_step(0,0,1100,36,true,data,terrain);
    assert(tool==GOOMBA+11);
    for(int i=0;i<8;i++)key(32768);
    assert(cx==course.width-1);
    key(2048);key(64);key(1);assert(mode==DISCARD);
    key(1);assert(mode==LIBRARY);key(512);assert(slot==90);
    key(32);assert(slot==89);key(1);assert(mode==BUILD);
    cx=8;cy=19;tool=PIPE;key(1);
    assert(course.grid[16][8]==PIPE && course.grid[19][8]==GROUND);
    assert(!level_build(&draft,rom,data,terrain));
    cx=9;cy=18;key(2);assert(!course.grid[16][8]);
    cx=8;cy=18;tool=UNDERPIPE;key(1);
    cx=15;tool=VINE;key(1);
    for(int i=0;i<3;i++)assert(!level_area(&draft,i,rom,data,terrain));
    cx=20;cy=14;tool=BRICK;key(1);key(65536);
    assert(mode==CONTENT);key(16);key(1);assert(course.grid[14][20]==BBASE);
    // Holding A after confirmation used to repaint the old part on the next tick.
    key(1);assert(mode==CONTENT);key(16);
    editor_step(1,1,-1,-1,false,data,terrain);
    for(int i=0;i<5;i++)editor_step(0,1,-1,-1,false,data,terrain);
    assert(course.grid[14][20]==BBASE+1 && mode==BUILD);
    key(0);tool=QUESTION;cx=22;key(1);key(1);assert(mode==CONTENT);
    key(16);key(16);key(1);editor_step(0,1,-1,-1,false,data,terrain);
    assert(course.grid[14][22]==QBASE+2);
    tool=MOVE_TOOL;key(1);key(32);key(1);
    assert(!moving && course.grid[14][21]==QBASE+2 && !course.grid[14][22]);
    key(4096);assert(course.grid[14][22]==QBASE+2 && !course.grid[14][21]);
    key(8192);key(1);key(32);key(1);assert(moving && course.grid[14][21]==QBASE+2);
    key(2);assert(!moving);
    cx=9;cy=17;key(65536);assert(area==1);
    cx=course.gx;cy=course.gy;key(65536);assert(area==0 && cx==8);
    key(131072);assert(mode==EXIT_EDITOR);key(2);assert(mode==BUILD);
    assert(!editor_step(0,0,1200,606,true,data,terrain));assert(mode==EXIT_EDITOR);
    key(128);assert(editor_step(1,1,-1,-1,false,data,terrain)==-1);key(2);
    key(2048);for(int i=0;i<4;i++)key(128);
    key(16);assert(area==1);key(16);assert(area==2);key(16);assert(!area);key(2);
    Level old=draft;
    level_new(&draft);
    cx=8;cy=18;tool=PIPE;key(1);
    assert(course.grid[16][8]==PIPE);key(1);assert(area==1);
    assert(draft.rooms[0].grid[16][8]==UNDERPIPE);
    switch_room(0);
    tool=VINE;cx=14;cy=18;key(1);key(1);assert(area==2);
    switch_room(0);
    tool=MOVE_TOOL;cx=9;cy=18;key(1);assert(moving);
    cx=12;cy=16;key(1);assert(!moving && course.grid[16][12]==UNDERPIPE);
    key(4096);assert(course.grid[16][8]==UNDERPIPE && !course.grid[16][12]);
    for(int id=RAMP_A;id<TOOLS;id++){
        level_new(&draft);cx=18;cy=16;tool=id;key(1);
        assert(course.grid[cy][cx]==id);
        assert(!level_build(&draft,rom,data,terrain));
        scroll=19;editor_draw(pixels);scroll=0;
        key(1024);key(1);
    }
    draft=old;
    // Coin slots are shared across rooms, including after a save and reload.
    for(area=0;area<3;area++){
        cx=12;cy=12;tool=STARCOIN;key(1);
        assert(course.grid[12][12]==STARCOIN);
        assert(!level_area(&draft,area,rom,data,terrain));
        const uint16_t *actors=(const uint16_t*)((uint8_t*)data+data[12]);
        while(actors[0]!=235 && actors[0]!=0xffff)actors+=6;
        assert(actors[0]==235 && actors[4]==area*256);
    }
    area=0;cx=18;key(1);assert(!course.grid[12][18]);
    assert(level_write(1,&draft));
    Level saved;
    assert(level_read(1,&saved)==1 && !memcmp(&saved,&draft,sizeof saved));
    assert(!unlink("Levels/02.nxl"));
    // Scroll a tall vine off each edge with the anchor below the viewport.
    top_row=0;scroll=16;editor_draw(pixels);scroll=0;editor_draw(pixels);
    level_new(&draft);
    for(int i=0;i<theme_count;i++){
        course.theme=i;editor_draw(pixels);
        assert(!level_build(&draft,rom,data,terrain));
    }
    Level copy;
    for(int i=0;i<SLOTS;i++){
        course.theme=i%theme_count;
        assert(level_write(i,&draft));
        assert(level_read(i,&copy)==1 && !memcmp(&draft,&copy,sizeof copy));
    }
    assert(!level_write(-1,&draft) && !level_write(SLOTS,&draft));
    assert(level_read(-1,&copy)<0 && level_read(SLOTS,&copy)<0);
    f=fopen("Levels/01.nxl","wb");assert(f);fclose(f);
    assert(level_read(0,&copy)==1 && copy.rooms[0].theme==1);
    course.gx=255;assert(!level_valid(&draft));
    level_new(&draft);
    for(int y=0;y<18;y++)for(int x=4;x<76;x++)course.grid[y][x]=GOOMBA;
    assert(level_build(&draft,rom,data,terrain));
    for(int i=1;i<=SLOTS;i++){
        char name[40];sprintf(name,"Levels/%02d.nxl",i);assert(!unlink(name));
    }
    assert(!unlink("Levels/01.bak") && !rmdir("Levels"));
    free(rom);puts("editor tests passed");
}
