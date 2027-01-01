#include "settings.h"
#include <stdio.h>
#include <string.h>

uint32_t cheat_bits[2];
static const struct {const char *group,*name,*note;} cheats[]={
#define CHEAT(id,group,name,note) {group,name,note},
#include "cheats.def"
#undef CHEAT
};
enum { CHEAT_COUNT=CHEAT_END-CHEAT_BASE-1 };
_Static_assert(CHEAT_COUNT<=sizeof cheat_bits*8,"Expand the host and game cheat bitfields");
static bool enabled(int k){return (cheat_bits[k/32]>>(k%32))&1;}

static const struct { const char *key,*name; int min,max,step; } rows[]={
    {"resolution","3D SCALE",1,8,1},
    {"layout","LAYOUT",0,4,1},
    {"screen_gap","STACK GAP",0,4,1},
    {"swap_screens","SWAP SCREENS",0,1,1},
    {"smooth_filter","SCREEN FILTER",0,1,1},
    {"show_fps","FPS COUNTER",0,1,1},
    {"fps_position","FPS POSITION",0,3,1},
    {"frame_skip","AUTO FRAME SKIP",0,1,1},
    {"volume","VOLUME",0,100,5},
    {"music_volume","MUSIC",0,100,5},
    {"effects_volume","EFFECTS",0,100,5},
    {"solo_widescreen","Widescreen",0,1,1},
    {"level_hud","Level HUD",0,1,1},
    {"item_button","Reserve item",0,2,1},
    {"star_coins","Star Coins",0,1,1},
    {"lives","Lives",0,1,1},
    {"room_edges","Shaded room edges",0,1,1},
    {"save_after_clear","Save after every level",0,1,1},
    {"skip_intro","Skip intro cutscene",0,1,1},
    {"party_zoom","Dynamic zoom-out",0,1,1},
    {"party_contact","Player collision",0,1,1},
    {"mod","Game",0,1,1}
};
bool newer_active;
const char *mod_status;
int option[OPTION_COUNT]={4,0,0,0,0,1,0,1,100,100,100,0,1,0,1,1,0,0,0,0,0,0};
int fps,selection;
bool menu,course_active;
unsigned map_active;
bool fullscreen_map(void){return map_active && !versus_mode && option[WIDE];}
int versus_mode,split_eye;
uint32_t split_marker;
bool fullscreen_course(void){return course_active && !versus_mode && option[WIDE];}
static const char file[]="NSMBDS_NX.ini";
typedef struct { int x,y,size,hidden; } Placement;
static Placement placements[HUD_COUNT]; // center in pixels + 1, zero uses native position
void settings_load(void){
    FILE *f=fopen(file,"r");
    if(!f)return;
    char line[96],key[40];
    int v;
    while(fgets(line,sizeof line,f)){
        int id,x,y,size,hidden;
        if(sscanf(line,"hud_layout_%d=%d,%d,%d,%d",&id,&x,&y,&size,&hidden)==5 &&
           (unsigned)id<HUD_COUNT && (unsigned)x<=1281 && (unsigned)y<=721 &&
           (!size || (size>=50 && size<=(id==HUD_WORLD?180:200) && size%10==0)) && (unsigned)hidden<=1)
            placements[id]=(Placement){x,y,size,hidden};
        if(sscanf(line,"%39[^=]=%d",key,&v)!=2)continue;
        for(int i=0;i<MOD;i++)
            if(!strcmp(rows[i].key,key)&&v>=rows[i].min&&v<=rows[i].max)option[i]=v;
    }
    fclose(f);
}
bool settings_save(void){
    FILE *f=fopen(file,"w");
    if(!f)return false;
    for(int i=0;i<MOD;i++)fprintf(f,"%s=%d\n",rows[i].key,option[i]);
    for(int i=0;i<HUD_COUNT;i++){
        Placement p=placements[i];
        fprintf(f,"hud_layout_%d=%d,%d,%d,%d\n",i,p.x,p.y,p.size,p.hidden);
    }
    bool ok=!ferror(f);
    return fclose(f)==0 && ok;
}
void settings_change(int d){
    if(selection>=CHEAT_BASE){
        if(selection==CHEAT_BASE){memset(cheat_bits,0,sizeof cheat_bits);return;}
        int k=selection-CHEAT_BASE-1;
        if(strcmp(cheats[k].group,"-"))
            for(int j=0;j<CHEAT_COUNT;j++)
                if(j!=k && !strcmp(cheats[k].group,cheats[j].group))
                    cheat_bits[j/32]&=~(1u<<(j%32));
        cheat_bits[k/32]^=1u<<(k%32);
        return;
    }
    if(selection==EDIT_HUD)return;
    mod_status=NULL;
    int i=selection;
    int v=option[i]+d*rows[i].step;
    option[i]=v>rows[i].max?rows[i].min:v<rows[i].min?rows[i].max:v;
}
Screen screen_bounds(int i){
    if(course_active && versus_mode==1 && i)return (Screen){0};
    if(fullscreen_course() || fullscreen_map())return i?(Screen){0}:(Screen){0,0,1280,720};
    i^=option[SWAP];
    int layout=option[LAYOUT];
    if(layout==2){
        int h=360-option[GAP]*12,w=h*4/3;
        return (Screen){640-w/2,i?720-h:0,w,h};
    }
    if(layout>=3)return i==layout-3?(Screen){160,0,960,720}:(Screen){0};
    return i==layout?(Screen){0,0,960,720}:(Screen){960,240,320,240};
}

static const struct {const char *name; int count; int ids[CHEAT_COUNT+1];} tabs[]={
    {"Display",8,{SCALE,LAYOUT,WIDE,ROOM_EDGES,HUD,GAP,SWAP,FILTER}},
    {"Audio",3,{MASTER,MUSIC,EFFECTS}},
    {"Controls & HUD",6,{EDIT_HUD,FPS,CORNER,STARS,LIVES,SKIP}},
    {"Gameplay",5,{ITEM,AUTO_SAVE,SKIP_INTRO,PARTY_ZOOM,PARTY_CONTACT}},
    {"Mods",1,{MOD}},
    {"Cheats",CHEAT_COUNT+1,{CHEAT_BASE,
#define CHEAT(id,group,name,note) ROW_##id,
#include "cheats.def"
#undef CHEAT
    }}
};
enum { TAB_COUNT=sizeof tabs/sizeof *tabs };
static const char *names[]={"3D resolution","Screen layout","Screen spacing","Swap screens","Screen filtering",
    "FPS counter","FPS counter position","Automatic frame skip","Master volume","Music volume","Sound effects volume",
    "Widescreen","Level HUD","Use reserve item","Star Coins","Lives","Shaded room edges",
    "Save after every level","Skip intro cutscene","Dynamic zoom-out","Player collision","Game","Widescreen HUD layout"};
static const char *details[]={
    "Internal resolution for deko3d polygons","Arrange the two DS displays outside widescreen play",
    "Space between stacked screens","Reverse the displays in DS layouts","Choose how the final image is scaled",
    "Show the rate of unique game frames","Choose a corner for the counter","Skip a frame when rendering falls behind",
    "All game audio","Background music and jingles","Actions, voices and menu sounds",
    "Widen the camera in levels and on world maps","Show the reserve item and counters in widescreen",
    "Replaces the selected shortcut during levels","Include collected coins in the level HUD",
    "Include remaining lives in the level HUD","Fill narrow rooms with shaded sides in widescreen",
    "Save to the active file after clearing a course","Start new files directly on the world map",
    "Zoom out when Adventure players spread apart","Allow Adventure players to bump and bounce on each other",
    "Left / Right to choose, A to restart","Move, resize or hide level and map elements"
};
int page;
void settings_page(int d){
    page=(page+TAB_COUNT+d)%TAB_COUNT;
    selection=tabs[page].ids[0];
}
static int current_row(void){
    for(int i=0;i<tabs[page].count;i++)if(tabs[page].ids[i]==selection)return i;
    return 0;
}
void settings_move(int d){
    int n=tabs[page].count;
    selection=tabs[page].ids[(current_row()+n+d)%n];
}
static uint32_t *surface;
static uint32_t color(uint32_t c){
    return __builtin_bswap32(c);
}
static void box(int x,int y,int w,int h,int r,uint32_t c){
    for(int j=0;j<h;j++){
        int dy=j<r?r-j:j>=h-r?j-h+r+1:0;
        int inset=0;
        while(inset<r && (r-inset)*(r-inset)+dy*dy>r*r)inset++;
        for(int i=inset;i<w-inset;i++)surface[(y+j)*PANEL_W+x+i]=color(c);
    }
}
#ifdef __SWITCH__
#include <switch.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_GLYPH_H
static FT_Library library;
static FT_Face face;
// Outlined labels draw the same characters six times. Keep owned glyphs
// across passes and selection changes, bounded independently of menu use.
static struct { unsigned key; FT_Glyph glyph; } glyphs[512];
static FT_BitmapGlyph label_glyph(int size,unsigned char ch){
    unsigned key=(unsigned)size*256+ch;
    unsigned i=(size*71u+ch)%512;
    if(!glyphs[i].glyph || glyphs[i].key!=key){
        FT_Glyph glyph;
        if(FT_Load_Char(face,ch,FT_LOAD_RENDER) || FT_Get_Glyph(face->glyph,&glyph))return NULL;
        if(glyphs[i].glyph)FT_Done_Glyph(glyphs[i].glyph);
        glyphs[i].key=key;
        glyphs[i].glyph=glyph;
    }
    return (FT_BitmapGlyph)glyphs[i].glyph;
}
static bool shared;
void settings_open(void){
    PlFontData data;
    shared=R_SUCCEEDED(plInitialize(PlServiceType_User));
    if(shared && R_SUCCEEDED(plGetSharedFontByType(&data,PlSharedFontType_Standard)) &&
       !FT_Init_FreeType(&library))FT_New_Memory_Face(library,data.address,data.size,0,&face);
}
void settings_close(void){
    for(unsigned i=0;i<512;i++)if(glyphs[i].glyph){
        FT_Done_Glyph(glyphs[i].glyph);
        glyphs[i].glyph=NULL;
    }
    if(face)FT_Done_Face(face);
    if(library)FT_Done_FreeType(library);
    if(shared)plExit();
}
static void label(int x,int y,int size,uint32_t c,const char *s,bool center){
    if(!face)return;
    FT_Set_Pixel_Sizes(face,0,size);
    if(center){
        int w=0;
        for(const char *p=s;*p;p++){
            FT_BitmapGlyph g=label_glyph(size,*p);
            if(g)w+=g->root.advance.x>>16;
        }
        x-=w/2;
    }
    for(;*s;s++){
        FT_BitmapGlyph g=label_glyph(size,*s);
        if(!g)continue;
        for(int j=0;j<(int)g->bitmap.rows;j++)for(int i=0;i<(int)g->bitmap.width;i++){
            int u=x+g->left+i,v=y-g->top+j;
            if((unsigned)u>=PANEL_W || (unsigned)v>=PANEL_H)continue;
            int a=g->bitmap.buffer[j*g->bitmap.pitch+i];
            uint8_t *d=(uint8_t*)&surface[v*PANEL_W+u];
            for(int k=0;k<3;k++)d[k]=(d[k]*(255-a)+((c>>(24-k*8))&255)*a+127)/255;
        }
        x+=g->root.advance.x>>16;
    }
}
#else
void settings_open(void){}
void settings_close(void){}
static void label(int x,int y,int size,uint32_t c,const char *s,bool center){
    (void)x;(void)y;(void)size;(void)c;(void)s;(void)center;
}
#endif
static const uint32_t white=0xf2f7ffff,muted=0x9cadbdff,accent=0x79efd1ff;
#include "menu_art.inc"
#include "home.inc"
#include "party_select.inc"
#include "hud_layout.inc"
void reserve_art(ReserveArt *art){
    memset(art,0,sizeof *art);
    for(int i=0;i<4;i++)badge_pixels(i,art->badge[i]);
    // Grey lettering with a one-pixel black outline on the 38-dot disc.
    static const char letters[7][25]={
        "IIII                    ",
        "IIII  II                ",
        "III   II   IIII IIIIIIII",
        "III IIIII II  I II II II",
        "II    II  IIIII II II II",
        "II    II  II    II II II",
        "II    II   IIII II II II"
    };
    for(int y=0;y<7;y++)for(int x=0;x<24;x++)if(letters[y][x]=='I'){
        for(int v=y;v<=y+2;v++)for(int u=x;u<=x+2;u++)
            if(!art->item[v][u])art->item[v][u]=color(0x000000ff);
        art->item[y+1][x+1]=color(0x888888ff);
    }
}
static const char *value_text(int i,char *s){
    static const char *layouts[]={"Top large","Bottom large","Stacked","Top only","Bottom only"};
    static const char *corners[]={"Top left","Top right","Bottom left","Bottom right"};
    static const char *buttons[]={"ZR","Right stick click","Left stick click"};
    if(i==EDIT_HUD)return "A   Edit";
    int v=option[i];
    switch(i){
    case SCALE:snprintf(s,40,"%dx   %d x %d",v,256*v,192*v);return s;
    case LAYOUT:return layouts[v];
    case GAP:snprintf(s,40,"%d px",v*24);return s;
    case FILTER:return v?"Linear":"Nearest";
    case CORNER:return corners[v];
    case ITEM:return buttons[v];
    case MOD:return v?"Newer DS 1.19":"Vanilla";
    case MASTER:case MUSIC:case EFFECTS:snprintf(s,40,"%d%%",v);return s;
    default:return v?"On":"Off";
    }
}
// Match the supplied MKDS Switch overlay's geometry, palette and tab navigation.
void settings_draw(uint32_t *pixels){
    surface=pixels;
    if(hud_editing){hud_preview();return;}
    if(menu && party_select.mode){draw_multiplayer();return;}
    if(!menu){
        char s[32];
        snprintf(s,sizeof s,"%d FPS",fps);
        box(0,0,96,32,0,0x111b2bff);
        label(48,23,19,accent,s,true);
        if(fullscreen_map() && map_active>=2){
            box(100,0,320,32,0,0x08101dc0);
            label(260,23,20,white,map_active==2?"Minus   World Select":"A   Choose       B   Close",true);
        }
        return;
    }
    for(int i=0;i<1280*720;i++)surface[i]=color(0x060b16bc);
    box(124,77,1032,580,25,0x090d18da);
    box(128,69,1024,578,24,0x35485fff);
    box(129,70,1022,576,23,0x111b2bff);
    label(163,138,42,white,"Settings",false);
    box(162,162,956,1,0,0x364459ff);
    box(392,187,1,381,0,0x364459ff);
    for(int i=0;i<TAB_COUNT;i++){
        int y=199+44*i;
        if(i==page){
            box(162,y,208,40,12,0x243b4aff);
            box(162,y+10,3,20,0,accent);
        }
        label(183,y+29,22,i==page?accent:muted,tabs[i].name,false);
    }
    if(!page){
        box(176,465,180,103,9,0x536983ff);
        box(178,467,176,99,7,0x0b1322ff);
        for(int i=0;i<2;i++){
            Screen b=screen_bounds(i);
            if(option[WIDE] && (selection==WIDE || selection==ROOM_EDGES))b=i?(Screen){0}:(Screen){0,0,1280,720};
            if(b.w)box(179+b.x*11/80,468+b.y*11/80,b.w*11/80-2,b.h*11/80-2,0,i?0x657d94ff:accent);
        }
    }
    if(selection==ROOM_EDGES && option[WIDE] && option[ROOM_EDGES]){
        for(int i=0;i<22;i++){
            uint32_t shade=0x102032ff+i*0x01030300;
            box(179+i,468,1,97,0,shade);
            box(352-i,468,1,97,0,shade);
        }
    }
    label(420,217,30,white,tabs[page].name,false);
    if(selection>=CHEAT_BASE){
        int total=0;
        for(int k=0;k<CHEAT_COUNT;k++)total+=enabled(k);
        char status[64];
        snprintf(status,sizeof status,"Solo only    %d active    %d / %d",total,current_row(),CHEAT_COUNT);
        label(766,215,18,accent,status,false);
    }
    int n=tabs[page].count,start=current_row()-2;
    if(start>n-5)start=n-5;
    if(start<0)start=0;
    for(int j=start;j<n&&j<start+5;j++){
        int i=tabs[page].ids[j],y=234+(j-start)*67;
        bool on=i==selection;
        box(415,y,702,61,13,on?0x446977ff:0x202c3dff);
        box(416,y+1,700,59,12,on?0x263e4dff:0x1b2739ff);
        box(863,y+10,234,41,10,on?0x152a38ff:0x111a2aff);
        if(i>=CHEAT_BASE){
            int k=i-CHEAT_BASE-1;
            bool active=k>=0 && enabled(k);
            label(437,y+25,20,active?accent:white,k<0?"Disable all":cheats[k].name,false);
            label(437,y+46,15,muted,k<0?"Session only. Saved progress can still change.":cheats[k].note,false);
            label(980,y+37,18,active?accent:white,k<0?"Reset":active?"On":"Off",true);
            continue;
        }
        label(437,y+25,20,white,names[i],false);
        label(437,y+46,15,muted,details[i],false);
        char s[40];
        const char *value=value_text(i,s);
        label(980,y+37,18,on?accent:white,value,true);
        (void)value;
        if(on && i!=EDIT_HUD){
            label(878,y+37,19,accent,"<",false);
            label(1073,y+37,19,accent,">",false);
        }
    }
    if(selection==MOD){
        label(430,342,22,accent,newer_active?"Playing Newer DS 1.19":"Playing Vanilla",false);
        label(430,387,19,white,"Newer DS is experimental. Courses and maps use the",false);
        label(430,415,19,white,"native engine. Custom mechanics may differ or be missing.",false);
        label(430,453,18,muted,"Separate saves. Use Vanilla for LAN play.",false);
        label(430,494,18,white,"Restarting discards unsaved progress. B cancels.",false);
        if(mod_status)label(430,544,18,accent,mod_status,false);
    }
    if(n>5){
        box(1126,234,3,329,0,0x364459ff);
        box(1126,234+start*329/n,3,5*329/n,0,accent);
    }
    box(162,583,956,1,0,0x364459ff);
    label(163,617,19,muted,"L / R   Tabs",false);
    label(418,617,19,muted,"D-pad   Navigate",false);
    label(649,617,19,muted,selection==MOD?"A   Restart":selection==EDIT_HUD?"A   Edit":"A   Change",false);
    label(907,617,19,accent,"B   Resume",false);
}

#if defined(__SWITCH__) || defined(EDITOR_TEST)
#include "editor_ui.inc"
#endif
