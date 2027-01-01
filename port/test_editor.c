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
    // Render the actual title layers, including partially clipped slides.
    menu_load(rom);
    for(int i=0;i<=12;i++){
        home_menu=(HomeMenu){.step=i?1:2,.row=i%5,.slide=i};
        home_draw(pixels);
        for(int y=0;y<PANEL_H;y++){
            assert(!pixels[y*PANEL_W+890]);
            // The moving scene must reach the right edge under the pipes.
            if(y>=470)for(int x=0;x<PANEL_W;x++)assert(!pixels[y*PANEL_W+x]);
        }
        if(!i)assert(pixels[110*PANEL_W+1120]>>24==255);
    }
    home_menu=(HomeMenu){0};
    menu=true;
    party_open(PARTY_ADVENTURE,4,NULL);
    party_select.connected=15;
    party_select.ready=2;
    settings_draw(pixels);
    assert(pixels[0]!=pixels[31*1280+72]); // sky and cloud
    for(int p=0;p<PANEL_W*PANEL_H;p++)assert(pixels[p]>>24==255);
    party_select=(PartySelect){0};
    menu=false;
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
    // Every visible page, controller selection and quick slot resolves to
    // a real tool. Saved block contents must not appear as tools.
    int seen[PART_END]={0};
    for(int t=0;t<TABS;t++)for(int j=0;j<category_count(t);j++){
        tool=categories[t].ids[j];
        assert(tool<PART_END && tools[tool] && !seen[tool]++);
        key(1024);assert(tab==t && choice==j);
        key(1);assert(mode==BUILD && tool==categories[t].ids[j]);
    }
    for(int i=0;i<TOOL_COUNT;i++)assert(seen[bar_tool(i)] && bar_index(bar_tool(i))==i);
    tool=GOOMBA;key(1024);key(8192);assert(choice==15);key(4096);
    key(256);assert(tab==3);key(256);assert(tab==4);key(16);key(1);
    assert(tool==JUNIOR);
    level_new(&draft);cx=12;cy=18;key(1);
    assert(course.grid[16][12]==JUNIOR && !level_build(&draft,rom,data,terrain));
    uint8_t *e=(uint8_t*)data+data[10]+60;
    assert(e[9]==2 && e[10]==7 && e[11]==1 && e[12]==2);
    tool=RED_PIPE;key(1);cx++;tool=GOOMBA;key(1);
    assert(course.grid[16][12]==RED_GOOMBA && !level_build(&draft,rom,data,terrain));
    uint16_t *spawn=(uint16_t*)((uint8_t*)data+data[12])+6;
    assert(spawn[0]==287 && spawn[4]==0);
    tool=BOMB;key(1);assert(course.grid[16][12]==RED_BOMB);
    assert(!level_build(&draft,rom,data,terrain) && spawn[4]==16);
    key(4096);assert(course.grid[16][12]==RED_GOOMBA);
    key(2);assert(!course.grid[16][12]);
    key(1024);
    editor_step(0,0,875,115,true,data,terrain);
    editor_step(0,0,60,190,true,data,terrain);
    assert(mode==BUILD && tool==BOWSER);
    tool=PICK_STAR;key(1024);
    int gold_pixels=0;
    for(int i=0;i<PANEL_W*PANEL_H;i++)gold_pixels+=pixels[i]==color(0xffd423ff);
    assert(gold_pixels>100);key(2);
    // Resize one enemy without changing its neighbor or the toolbar.
    level_new(&draft);cx=10;cy=18;tool=POKEY;key(1);
    cx=14;key(1);cy=15;key(65536);
    assert(mode==ENEMY_SIZE && choice==4 && cy==18);
    key(16);key(2);assert(course.grid[18][14]==POKEY);
    for(int n=2;n<=9;n++){
        key(65536);
        editor_step(0,0,395+(n-2)*70,480,true,data,terrain);
        key(1);
        assert(pokey_height(course.grid[18][14])==n && course.grid[18][10]==POKEY);
        assert(!level_build(&draft,rom,data,terrain));
        assert(spawn[0]==136 && spawn[4]==4 && spawn[6]==136 && spawn[10]==n-2);
    }
    cx=18;tool=IRON_BALL;key(1);key(1);
    assert(mode==ENEMY_SIZE && choice==0);
    key(16);key(1);assert(course.grid[18][18]==GIANT_BALL);
    key(4096);assert(course.grid[18][18]==IRON_BALL);
    key(8192);assert(course.grid[18][18]==GIANT_BALL);
    assert(!level_build(&draft,rom,data,terrain) && spawn[12]==115 && spawn[16]==257);
    tool=MOVE_TOOL;key(1);cx=22;key(1);
    assert(course.grid[18][22]==GIANT_BALL && !course.grid[18][18]);
    top_row=0;scroll=23;editor_draw(pixels);scroll=0;top_row=6;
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
    course.grid[16][34]=GOLD_BOMB;course.grid[16][40]=BOWSER;
    course.grid[18][27]=GIANT_BALL;course.grid[18][29]=POKEY_NINE;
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
