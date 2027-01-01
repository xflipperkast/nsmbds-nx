#include "settings.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
// Multiplayer replaces the scene, so every pixel must be opaque.
static void check_party_panel(uint32_t *panel){
 memset(panel,0,PANEL_W*PANEL_H*sizeof *panel);
 settings_draw(panel);
 for(int i=0;i<PANEL_W*PANEL_H;i++)assert((panel[i]>>24)==255);
}
// Run in a private scratch directory so the test cannot overwrite real preferences.
int main(void){
 assert(!option[AUTO_SAVE] && !option[SKIP_INTRO] && !option[PARTY_ZOOM] && !option[PARTY_CONTACT]);
 static uint32_t panel[PANEL_W*PANEL_H];
 hud_edit(0,0,-1,-1,4);
 hud_edit(256,0,-1,-1,4);
 hud_edit(256,0,-1,-1,4);
 hud_edit(4096,0,-1,-1,4);
 Screen item=hud_bounds(HUD_RESERVE,4);
 assert(item.w==345);
 hud_edit(0,0,item.x+10,item.y+10,4);
 hud_edit(0,0,200,300,4);
 hud_edit(0,0,-1,-1,4);
 item=hud_bounds(HUD_RESERVE,4);
 assert(item.x==190 && item.y==290);
 for(int i=0;i<4;i++)assert(hud_touch(200+i*item.w/4,300,4)==1u<<i);
 assert(!hud_touch(1200,650,4));
 hud_edit(1024,0,-1,-1,4);
 assert(!hud_touch(200,300,4));
 assert(settings_save());
 hud_edit(2048,0,-1,-1,4);
 assert(hud_touch(1200,650,4)==8);
 settings_load();
 assert(!hud_bounds(HUD_RESERVE,4).w);
 hud_edit(1024,0,-1,-1,4);
 assert(hud_touch(200,300,4)==1);
 for(int i=0;i<HUD_COUNT;i++){
    for(int j=0;j<20;j++)hud_edit(8192,0,-1,-1,4);
    for(int count=0;count<=4;count++){
        Screen r=hud_bounds(i,count);
        assert(r.x>=0 && r.y>=0 && r.x+r.w<=PANEL_W && r.y+r.h<=PANEL_H);
    }
    settings_draw(panel);
    hud_edit(2048,0,-1,-1,4);
    hud_edit(256,0,-1,-1,4);
 }
 hud_edit(2,0,-1,-1,4);
 assert(!hud_editing && hud_touch(1200,650,0)==1);
 option[HUD]=0;
 assert(!hud_touch(1200,650,0));
 option[HUD]=1;
 ReserveArt art;
 reserve_art(&art);
 assert(art.item[0][0]==0xff000000 && art.item[1][1]==0xff888888);
 for(int i=0;i<4;i++){
    assert(!art.badge[i][0][0]);
    assert(art.badge[i][9][2]>>24);
    if(i)assert(art.badge[i][9][2]!=art.badge[i-1][9][2]);
 }
 home_update(1|(12<<16));
 assert(home_menu.slide==12 && home_menu.row==-1);
 home_update(2);
 assert(home_menu.row==-1);
 home_update(2|(1<<8));
 assert(home_menu.row==1);
 home_update(2);
 assert(home_menu.row==0);
 home_update(4|(3<<8)|(2<<24));
 assert(home_menu.press==2 && home_menu.row==3);
 home_update(0);
 assert(!home_menu.step);
 for(int i=0;i<5;i++){
    home_menu=(HomeMenu){.step=2,.row=i};
    for(int row=0;row<5;row++){
        int y=110+77*row;
        assert(home_hit(1120,y)==row && home_hit(500,y)==-1);
        assert(home_hit(1120,y+42)==-1);
    }
    assert(home_hit(920,420)==-1);
    home_menu.step=6;
    assert(home_hit(1120,110)==-1);
 }
 home_menu=(HomeMenu){0};
 menu=true;
 for(int n=2;n<=4;n++){
    unsigned all=(1u<<n)-1;
    party_open(n==2?PARTY_VERSUS:PARTY_ADVENTURE,n,NULL);
    unsigned keys[4]={16};
    assert(!party_step(keys,all));
    assert(party_select.who[0]==1 && party_select.who[1]==0);
    keys[0]=1;
    assert(!party_step(keys,all));
    keys[0]=0;keys[1]=16;
    assert(!party_step(keys,all) && party_select.who[0]==1);
    for(int i=0;i<n;i++)keys[i]=1;
    assert(!party_step(keys,all) && party_select.ready==all);
    check_party_panel(panel);
    assert(!party_step(keys,all&~2u) && !(party_select.ready&2));
    assert(!party_step(keys,all));
    assert(party_step(keys,all)==1);
    keys[0]=2;
    assert(!party_step(keys,all) && !(party_select.ready&1));
    assert(party_step(keys,all)==-1);
    party_select=(PartySelect){.mode=PARTY_PAIRING,.count=n};
    check_party_panel(panel);
 }
 party_open(PARTY_ADVENTURE,2,NULL);
 unsigned taps[4]={0};
 assert(!party_step(taps,3));
 party_touch(606,330,taps);
 assert(!party_step(taps,3) && party_select.who[0]==1);
 memset(taps,0,sizeof taps);
 party_touch(475,512,taps);
 party_touch(810,512,taps);
 assert(!party_step(taps,3) && party_select.ready==3);
 memset(taps,0,sizeof taps);
 party_touch(640,666,taps);
 assert(party_step(taps,3)==1);
 memset(taps,0,sizeof taps);
 party_touch(810,512,taps);
 assert(!party_step(taps,3) && party_select.ready==1);
 memset(taps,0,sizeof taps);
 party_touch(1090,666,taps);
 assert(!party_step(taps,3) && !party_select.ready);
 assert(party_step(taps,3)==-1);
 memset(taps,0,sizeof taps);
 party_touch(1070,33,taps);
 assert(taps[0]==1024);
 party_select.mode=0;
 for(int i=0;i<6;i++){
    int first=selection;
    if(first==CHEAT_BASE){
        for(int k=0;k<CHEAT_END-CHEAT_BASE-1;k++){
            settings_move(1);settings_change(1);
            assert(cheat_bits[k/32]&(1u<<(k%32)));
            settings_draw(panel);
        }
        assert(!(cheat_bits[0]&1));
        assert((cheat_bits[1]>>18)==((1u<<7)|(1u<<13)));
        settings_move(1);settings_change(1);
        assert(!cheat_bits[0] && !cheat_bits[1]);
    }
    settings_move(1);settings_move(-1);
    assert(selection==first);
    settings_draw(panel);
    settings_page(1);
 }
 assert(page==0 && selection==SCALE);
 assert(!option[ROOM_EDGES]);
 FILE *legacy=fopen("NSMBDS_NX.ini","w");
 assert(legacy);
 fputs("solo_widescreen=1\nresolution=8\n",legacy);
 fclose(legacy);
 settings_load();
 assert(!option[ROOM_EDGES] && option[WIDE] && option[SCALE]==8);
 selection=WIDE;
 settings_move(1);
 assert(selection==ROOM_EDGES);
 settings_change(1);
 assert(option[ROOM_EDGES] && option[WIDE]);
 settings_draw(panel);
 course_active=true;
 option[WIDE]=1;
 assert(screen_bounds(0).w==1280 && screen_bounds(1).w==0);
 course_active=false;
 for(selection=0;selection<OPTION_COUNT;selection++){
    int v=option[selection];
    for(int j=0;j<22;j++){
       settings_draw(panel);
       settings_change(1);
    }
    option[selection]=v;
 }
 for(int i=0;i<5;i++)for(int s=0;s<2;s++)for(int g=0;g<5;g++){
    option[LAYOUT]=i;option[SWAP]=s;option[GAP]=g;
    Screen a=screen_bounds(0),b=screen_bounds(1);
    assert(b.w*3==b.h*4 && a.w*3==a.h*4);
    assert(b.x+b.w<=1280 && b.y+b.h<=720);
    assert(b.x>=0 && b.y>=0);
    if(b.w)assert(b.w/2*256/b.w==128 && b.h/2*192/b.h==96);
    assert(!a.w||!b.w||a.x>=b.x+b.w||b.x>=a.x+a.w||a.y>=b.y+b.h||b.y>=a.y+a.h);
 }
 option[SCALE]=8;
 option[AUTO_SAVE]=option[SKIP_INTRO]=option[PARTY_ZOOM]=option[PARTY_CONTACT]=1;
 int saved[OPTION_COUNT];memcpy(saved,option,sizeof saved);
 assert(settings_save());memset(option,0,sizeof saved);
 settings_load();assert(!memcmp(saved,option,sizeof saved));
 menu=false;fps=60;settings_draw(panel);
 puts("settings tests passed");
}
