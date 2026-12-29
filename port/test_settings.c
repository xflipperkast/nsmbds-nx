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
 static uint32_t panel[PANEL_W*PANEL_H];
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
 party_select.mode=0;
 for(int i=0;i<5;i++){
    int first=selection;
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
 int saved[OPTION_COUNT];memcpy(saved,option,sizeof saved);
 assert(settings_save());memset(option,0,sizeof saved);
 settings_load();assert(!memcmp(saved,option,sizeof saved));
 menu=false;fps=60;settings_draw(panel);
 puts("settings tests passed");
}
