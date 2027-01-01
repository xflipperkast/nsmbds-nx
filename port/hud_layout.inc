// Source coordinates match hud.frag. Rendering, touch and preview share one transform.
bool hud_editing;
static int hud_pick,hud_players;
static const char *hud_names[]={"Lives","Star Coins","Reserve","Course progress","Map lives","World select","Map hints"};
static int clamp_hud(int x,int max){return x<0?0:x>max?max:x;}
Screen hud_source(int id,int players){
    switch(id){
    case HUD_LIFE:return (Screen){16,0,222,players?14+58*players:68};
    case HUD_STARS:return (Screen){1072,0,208,68};
    case HUD_RESERVE:return players?(Screen){1272-96*players,592,96*players,128}:(Screen){1144,592,136,128};
    case HUD_TRACK:return (Screen){460,4,360,78};
    case HUD_MAP_LIFE:return (Screen){1016,0,264,84};
    case HUD_WORLD:return (Screen){352,300,576,387};
    default:return (Screen){480,map_active>=3?254:668,320,32};
    }
}
static int hud_percent(int id){return placements[id].size?placements[id].size:100;}
static bool hud_hidden(int id){
    if(id==HUD_LIFE)return !option[LIVES];
    if(id==HUD_STARS)return !option[STARS];
    return placements[id].hidden;
}
static Screen hud_frame(int id,int players){
    Screen s=hud_source(id,players);
    Placement p=placements[id];
    int scale=hud_percent(id);
    int w=s.w*scale/100,h=s.h*scale/100;
    int x=p.x?p.x-1:s.x+s.w/2,y=p.y?p.y-1:s.y+s.h/2;
    return (Screen){clamp_hud(x-w/2,PANEL_W-w),clamp_hud(y-h/2,PANEL_H-h),w,h};
}
Screen hud_bounds(int id,int players){
    return hud_hidden(id)?(Screen){0}:hud_frame(id,players);
}
static bool hud_contains(Screen r,int x,int y){
    return x>=r.x && x<r.x+r.w && y>=r.y && y<r.y+r.h;
}
unsigned hud_touch(int x,int y,int players){
    Screen r=hud_bounds(HUD_RESERVE,players);
    if(!option[HUD] || !hud_contains(r,x,y))return 0;
    return 1u<<((x-r.x)*players/r.w);
}
void hud_edit(unsigned down,unsigned held,int x,int y,int players){
    static int drag_x,drag_y,repeat;
    static bool dragging;
    if(!hud_editing){
        hud_editing=true;
        hud_players=players;
        hud_pick=fullscreen_map()?HUD_MAP_LIFE:HUD_LIFE;
        dragging=false;
        repeat=0;
        return;
    }
    if(down&2){hud_editing=false;return;}
    if(down&768)hud_pick=(hud_pick+HUD_COUNT+((down&256)?1:-1))%HUD_COUNT;
    if(x<0)dragging=false;
    if(x>=0 && !dragging){
        for(int i=0;i<HUD_COUNT;i++){
            int id=(hud_pick+i)%HUD_COUNT;
            if((id>=HUD_MAP_LIFE)!=(hud_pick>=HUD_MAP_LIFE))continue;
            Screen r=hud_frame(id,players);
            if(!hud_contains(r,x,y))continue;
            hud_pick=id;dragging=true;
            drag_x=r.x+r.w/2-x;drag_y=r.y+r.h/2-y;
            break;
        }
    }
    int id=hud_pick;
    Placement *p=placements+id;
    if(down&2048)*p=(Placement){0};
    if(down&(1024|2048)){
        bool visible=(down&2048) || hud_hidden(id);
        if(id==HUD_STARS)option[STARS]=visible;
        else if(id==HUD_LIFE)option[LIVES]=visible;
        else p->hidden=!visible;
    }
    if(down&12288){
        int size=hud_percent(id)+(down&4096?-10:10);
        int limit=id==HUD_WORLD?180:200;
        if(size>=50 && size<=limit)p->size=size;
    }
    if(!(held&240))repeat=0;
    if(dragging || (down&240) || ((held&240) && ++repeat>12)){
        Screen r=hud_frame(id,players);
        int dx=!!(held&16)-!!(held&32),dy=!!(held&128)-!!(held&64);
        int step=repeat>45?10:4;
        int left=dragging?x+drag_x-r.w/2:r.x+step*dx;
        int top=dragging?y+drag_y-r.h/2:r.y+step*dy;
        p->x=1+r.w/2+clamp_hud(left,PANEL_W-r.w);
        p->y=1+r.h/2+clamp_hud(top,PANEL_H-r.h);
    }
}
static void hud_preview(void){
    memset(surface,0,PANEL_W*PANEL_H*4);
    Screen active=hud_frame(hud_pick,hud_players);
    // Prefer a free horizontal band. If the screen is crowded, prioritize
    // keeping the selected element visible while dragging.
    int y=310,best=100000;
    for(int top=10;top<=610;top+=10){
        int cost=top>310?top-310:310-top;
        for(int id=0;id<HUD_COUNT;id++){
            if((id>=HUD_MAP_LIFE)!=(hud_pick>=HUD_MAP_LIFE))continue;
            Screen r=hud_frame(id,hud_players);
            if(r.x<1135 && r.x+r.w>145 && r.y<top+110 && r.y+r.h>top-10)
                cost+=id==hud_pick?10000:1000;
        }
        if(cost<best){best=cost;y=top;}
    }
    if(best>=10000)y=active.y+active.h/2<360?610:10;
    for(int k=1;k<=HUD_COUNT;k++){
        int id=(hud_pick+k)%HUD_COUNT;
        if((id>=HUD_MAP_LIFE)!=(hud_pick>=HUD_MAP_LIFE))continue;
        Screen r=hud_frame(id,hud_players);
        uint32_t c=id==hud_pick?0xffdc44ff:hud_hidden(id)?0xef735dff:0x9fe5ffff;
        box(r.x,r.y,r.w,r.h,0,c);
        box(r.x+2,r.y+2,r.w-4,r.h-4,0,0x06183168);
        if(r.h>=26 && r.w>=140){
            int x=r.x+r.w/2,y=r.y+r.h/2;
            box(x-66,y-11,132,22,4,0x071325e0);
            label(x,y+6,16,white,hud_names[id],true);
        }
    }
    char line[120];
    snprintf(line,sizeof line,"%s    /    %s     %d%%     %s",hud_pick>=HUD_MAP_LIFE?"World map":"Level",
        hud_names[hud_pick],hud_percent(hud_pick),hud_hidden(hud_pick)?"Hidden":"Visible");
    box(145,y,990,100,14,0x071325ef);
    label(640,y+38,23,accent,line,true);
    label(640,y+76,18,white,"L / R   Select     D-pad or drag   Move     ZL / ZR   Size     X   Show / hide     Y   Reset     B   Done",true);
}
