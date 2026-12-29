#include "editor.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>

// FAT indices in the verified USA ROM. Only copy scenery, lighting and audio
// settings. Boss entrances use the complete native encounter in a separate room.
#define DAY 0x59bbfaff
#define DARK 0x384867ff
#define DUSK 0xb26979ff
#define SEA 0x2488baff
#define ICE 0x8acde5ff
#define HOT 0xaf4742ff
const Theme themes[]={
 {"Grassland",822,10,DAY},{"Cloud garden",824,-1,ICE},{"Crystal cave",826,10,DARK},
 {"Underground",828,10,DARK},{"Hills",830,10,DAY},{"Mushroom heights",834,10,DAY},
 {"Mini bonus",840,17,DAY},{"Underwater",848,11,SEA},{"Tower",851,10,DARK},
 {"Tower summit",853,36,DARK},{"Castle",857,22,HOT},{"Castle hall",859,22,DARK},
 {"Castle keep",861,13,HOT},{"Desert",865,10,0xf6b662ff},{"Oasis",871,12,DAY},
 {"Inside pipes",877,-1,DARK},{"Desert ruins",885,10,DUSK},{"Sandy shore",893,12,DAY},
 {"Pyramid",905,10,0xf6b662ff},{"Desert keep",907,-1,DUSK},{"Beach",911,12,DAY},
 {"Tropical islands",925,12,DAY},{"Mushroom cliffs",931,10,ICE},{"Ghost house",939,49,DARK},
 {"Haunted grounds",943,10,DUSK},{"Jungle",955,7,0x409a86ff},{"Snowfield",999,10,ICE},
 {"Winter woods",1035,10,ICE},{"Rocky heights",1037,8,DUSK},{"Coast",1041,24,DAY},
 {"Sky keep",1077,12,DARK},{"Pipe maze",1109,6,DAY},{"Dark plains",1125,10,DUSK},
 {"Badlands",1135,10,DARK},{"Lava lake",1143,10,HOT},{"Volcano cavern",1145,10,HOT},
 {"Lava shaft",1147,10,HOT},{"Volcano",1153,10,HOT},{"False castle",1165,22,HOT},
 {"Final fortress",1169,22,DARK},{"Inner fortress",1171,22,HOT},{"Throne room",1173,21,HOT}
};
const int theme_count=sizeof themes/sizeof *themes;
const char *const tools[]={"Eraser","Ground","Stone","Brick","? Coin","? Power","Coin","Pipe",
 "Goomba","Green Koopa","Red Koopa","Bob-omb","Spring","Hammer Bro","Fire Bro","Boomerang Bro",
 "Dry Bones","Thwomp","Cheep Cheep","Star Coin","Start","Goal","Warp pipe","Sky vine","Checkpoint","Pink flowers","Blue flowers","Bush","Small bush","Mushrooms","Fence","Multi brick","Star brick",
 "Move","Slope /","Slope \\","Gentle /","Gentle \\","Soil","Edging","Ledge","Garden","Cap L","Cap R",
 "Mushroom","Fire Flower","Super Star","1-Up","Mini","Shell","Mega","Lift up","Lift across","End L","End R",
#define PART(id,name,kind,param) [id]=name,
#include "editor_parts.inc"
#undef PART
};
static const struct { unsigned short kind,param; } extra[]={
#define PART(id,name,kind,param) [id-EXTRA]={kind,param},
#include "editor_parts.inc"
#undef PART
};
const char *const contents[]={"Coin","Mushroom / Fire","Fire Flower","Super Star","1-Up","Mini Mushroom","Mega Mushroom","Blue Shell","Five coins","Vine","Multi-coin","Empty brick"};
static const int codes[]={2,0,9,1,7,25,5,11,26,10,4,15};
int base_tool(int id){
    if(pokey_height(id))return POKEY;
    if(id==GIANT_BALL)return IRON_BALL;
    if(id>=EXTRA)return id;
    if(id>=BBASE)return BRICK;
    if(id>=QBASE)return QUESTION;
    return id;
}
int block_content(int id){
    if(id>=EXTRA)return -1;
    if(id>=BBASE)return id-BBASE;
    if(id>=QBASE)return id-QBASE;
    return id==QUESTION?0:id==POWER?1:id==BRICK?11:id==MULTI?10:id==STARBRICK?3:-1;
}
bool landscape_part(int id){
    return (id>=FLOWER && id<=FENCE) || (id>=RAMP_A && id<=CAP_B) || id==END_A || id==END_B;
}
int part_width(int id){
    if(id==LIFT_Y || id==LIFT_X || id==LEDGE)return 3;
    if(id==RAMP_A || id==RAMP_B)return 1;
    if(id==GENTLE_A || id==GENTLE_B || id==DECOR)return 2;
    return pipe_part(id) || (id>=FLOWER && id<=FENCE)?2:1;
}
int part_height(int id){
    if(id==DECOR)return 2;
    if(pipe_part(id))return 3;
    return id>=FLOWER && id<=SMALLBUSH?2:1;
}
void room_new(Room *l,int area){
    *l=(Room){.width=96,.sx=2,.sy=18,.gx=80,.gy=18,.timer=4};
    if(area){l->width=48;l->gx=40;l->theme=area==1?3:1;}
    memset(l->grid[19],GROUND,l->width);
}
void level_new(Level *l){
    for(int i=0;i<3;i++)room_new(&l->rooms[i],i);
}
static bool room_valid(const Room *l){
    if(l->theme>=theme_count || l->width<48 || l->width>COLS || l->sx>=l->width ||
       l->sy>=ROWS || l->gx>=l->width || l->gy>=ROWS || !l->timer || l->timer>9 || l->power>5)return false;
    for(int y=0;y<ROWS;y++)for(int x=0;x<COLS;x++){
        int id=l->grid[y][x];
        if(sized_enemy(id) || (id>=EXTRA && id<PART_END) || (id<TOOLS && id!=START && id!=GOAL && id!=MOVE_TOOL) || (id>=QBASE && id<QBASE+CONTENTS-1) ||
           (id>=BBASE && id<BBASE+CONTENTS))continue;
        return false;
    }
    return true;
}
bool level_valid(const Level *l){
    for(int i=0;i<3;i++)if(!room_valid(&l->rooms[i]))return false;
    return true;
}
static unsigned read32(const uint8_t *p){unsigned v;memcpy(&v,p,4);return v;}
static const uint8_t *table(const uint8_t *rom,int file,int i){
    const uint8_t *f=rom+read32(rom+read32(rom+72)+8*file);
    return f+read32(f+i*8);
}
static void rect(uint16_t **out,int id,int x,int y,int w,int h){
    uint16_t *d=*out;
    d[0]=id;d[1]=x+3;d[2]=y+11;d[3]=w;d[4]=h;
    *out+=5;
}
static void actor(uint16_t **out,int id,int x,int y,unsigned param){
    uint16_t *d=*out;
    d[0]=id;d[1]=x+3;d[2]=y+11;d[3]=0;d[4]=param;d[5]=param>>16;
    *out+=6;
}
const char *level_build(const Level *l,const uint8_t *rom,void *course,void *terrain){
    return level_area(l,0,rom,course,terrain);
}
void level_checkpoint(void *data,unsigned checkpoint_x,unsigned checkpoint_y){
    unsigned *table=data;
    uint16_t *entry=(uint16_t*)((uint8_t*)data+table[10]);
    entry[0]=(checkpoint_x+3)*16;
    entry[1]=(checkpoint_y+11)*16;
}
static void entrance(uint8_t *e,int x,int y,int id,int room,int dest,int type){
    memset(e,0,20);
    *(uint16_t*)e=(x+3)*16;
    *(uint16_t*)(e+2)=(y+11)*16;
    e[8]=id;e[9]=room;e[12]=dest;e[13]=16;e[14]=type;e[15]=room?16:128;
}
const char *level_area(const Level *level,int area,const uint8_t *rom,void *course,void *terrain){
    if((unsigned)area>=3 || !level_valid(level))return "Invalid course data";
    const Room *l=level->rooms+area;
    if(!area){
    if(l->gx<1 || l->gx+14>=l->width || l->gy<9 || l->gy>=19)return "Goal needs 9 rows above and 14 columns after it";
    }else if(l->gx+1>=l->width || l->gy<3 || l->gy>=19)return "Move the return pipe inside the room";
    if((!area && l->sx>=l->gx) || !l->sy || l->sy>=19)return "Move Start to the left of Goal";
    if((l->grid[l->sy][l->sx] && l->grid[l->sy][l->sx]!=VINE) || l->grid[l->sy-1][l->sx])return "Clear two tiles for Start";
    if(!area){
    for(int i=0;i<10;i++)if(l->grid[l->gy-i][l->gx] || l->grid[l->gy-i][l->gx-1])return "Clear a two-tile wide path for the flagpole";
    for(int i=-1;i<=13;i++){
        int id=l->grid[l->gy+1][l->gx+i];
        if(id!=GROUND && id!=STONE)return "Add a solid runway below and after Goal";
        if(i>0 && (l->grid[l->gy][l->gx+i] || l->grid[l->gy-1][l->gx+i]))return "Clear the exit runway";
    }
    }
    int stars=0,total_stars=0;
    for(int i=0;i<3;i++){
        const Room *r=level->rooms+i;
        for(int y=0;y<ROWS;y++)for(int x=0;x<r->width;x++)if(r->grid[y][x]==STARCOIN){
            total_stars++;if(i<area)stars++;
        }
    }
    if(total_stars>3)return "Three Star Coins maximum across all rooms";
    const Theme *theme=themes+l->theme;
    uint8_t *buf=course,*t[14];
    unsigned *header=course,off=112;
    const unsigned size[]={32,24,20,20,20,80,0,16,0,8,0,32,0,16};
    memset(buf,0,COURSE_BYTES);
    for(int i=0;i<14;i++){
        header[2*i]=off;header[2*i+1]=size[i];t[i]=buf+off;
        if(size[i])memcpy(t[i],table(rom,822,i),i==5?20:size[i]);
        off+=size[i];
    }
    // Preserve the single view and walking entrance from the base template.
    const uint8_t *style=table(rom,theme->file,0);
    memcpy(t[0]+6,style+6,18);
    memcpy(t[0]+26,style+26,2);
    t[0][1]=0;
    *(uint16_t*)(t[0]+4)=level->rooms[0].timer*100;
    for(int i=2;i<=4;i++){memcpy(t[i],table(rom,theme->file,i),20);t[i][0]=t[i][1]=0;}
    const uint8_t *view=table(rom,theme->file,7);
    if(view[10]!=255)t[7][10]=view[10];
    t[7][14]=view[14];
    *(uint16_t*)(t[7]+4)=l->width*16;
    *(uint16_t*)t[5]=(l->sx+3)*16;
    *(uint16_t*)(t[5]+2)=(l->sy+11)*16;
    *(uint16_t*)t[11]=(l->sx+4)*16;
    *(uint16_t*)(t[11]+16)=(l->gx+3)*16;
    uint16_t *a=(uint16_t*)(buf+off),*d=terrain;
    header[12]=off;
    for(int n=1;n<4;n++)entrance(t[5]+20*n,l->sx,l->sy,n,0,0,0);
    if(area){
        rect(&d,53,l->gx,l->gy-2,2,3);
        rect(&d,102,l->gx,l->gy-2,2,2);
        entrance(t[5]+20,l->gx,l->gy-2,1,1,area,3);
    }else{
    actor(&a,32,l->gx,l->gy-1,0);
    rect(&d,122,l->gx-1,l->gy,2,1);
    rect(&d,123,l->gx-1,l->gy-9,2,9);
    rect(&d,8192,l->gx+9,l->gy-5,6,6);
    rect(&d,8193,l->gx+12,l->gy-2,3,3);
    rect(&d,8195,l->gx+10,l->gy-5,4,3);
    }
    if(theme->file==848){
        actor(&a,316,-3,0,2953488930u);
        actor(&a,317,-2,0,26146);
    }
    int liquid=0,skeeters=0;
    int bosses=0,warps=0,vines=0,checks=0;
    uint8_t *overrides=buf+8192;
    static const int tile[]={0,0,61,44,37,30,20,53};
    static const int sprite[]={148,149,149,28,33,59,157,158,53,36,31,235};
    for(int y=0;y<ROWS;y++)for(int x=0;x<l->width;x++){
        int id=l->grid[y][x];
        if(!id)continue;
        if((uint8_t*)d-(uint8_t*)terrain>COURSE_BYTES-32)return "Too many separate blocks";
        if(area && x>=l->gx && x<=l->gx+1 && y>=l->gy-3 && y<=l->gy)return "Leave space for the return pipe";
        if(((uint8_t*)a-buf-off)/12>=192)return "Limit of 192 actors";
        // The native build links all overlays. Keep the template banks
        // intact and let the course loader preload each placed actor.
        if(sized_enemy(id)){
            int height=pokey_height(id);
            int index=(height?POKEY:IRON_BALL)-EXTRA;
            actor(&a,id==GIANT_BALL?115:extra[index].kind,x,y,height?(unsigned)(height-2):extra[index].param);
        }else if(id>=EXTRA && !pipe_part(id)){
            unsigned param=extra[id-EXTRA].param;
            if(id>=WATER_LINE && id<=POISON_LINE){
                if(liquid)return "Use one liquid level per room";
                liquid=id;
                param<<=16;
            }
            if(id==SKEETER)skeeters++;
            if((id==SWOOP || id==BIG_SWOOP) && (!y || !l->grid[y-1][x]))
                return "Place Swoop below a solid ceiling";
            actor(&a,extra[id-EXTRA].kind,x,y,param);
        }else if((id>=QBASE && id<EXTRA) || id==MULTI || id==STARBRICK){
            int k=block_content(id);
            if(k<0 || k>=CONTENTS)return "Unknown block";
            int brick=base_tool(id)==BRICK || id==MULTI || id==STARBRICK;
            rect(&d,brick?(k==11?44:k==10?49:45):k==10?37:30,x,y,1,1);
            overrides[y*224+x]=codes[k]+1;
        }else if(id==CHECKPOINT){
            if(area || ++checks>2)return "Use up to two checkpoints in the main room";
            if(y<1 || y>=19 || (l->grid[y+1][x]!=GROUND && l->grid[y+1][x]!=STONE))
                return "Place a checkpoint just above solid ground";
            actor(&a,132,x,y,((unsigned)x<<8)|((unsigned)y<<16));
        }else if(id==VINE){
            if(area || ++vines>1 || y<4)return "Place one sky vine in the main room below row four";
            for(int v=0;v<y;v++)if(l->grid[v][x])return "Leave a clear column above the sky vine";
            rect(&d,11,x,0,1,y+1);
            actor(&a,155,x,1,0x310020);
            entrance(t[5]+40,x,y-1,2,0,0,0);
        }else if(id>=PICKUP && id<=PICK_MEGA){
            static const unsigned kinds[]={0,9,1,7,25,11,5};
            // The bouncing Star never runs the delayed collider setup used by
            // mushrooms. Give it the native immediate-contact start instead.
            unsigned start=id==PICK_STAR?0x10000000u:0x01000200u;
            actor(&a,148,x,y,start|kinds[id-PICKUP]);
        }else if(id==LIFT_Y || id==LIFT_X){
            if(x+3>l->width)return "Leave three columns for a lift";
            actor(&a,id==LIFT_Y?68:69,x,y,0x402);
        }else if(id>=RAMP_A && id<TOOLS){
            static const int shapes[]={43,42,72,74,0,11,18,62,73,75};
            if(theme->file!=822 && theme->file!=830)return "Choose Grassland or Hills for this terrain";
            int shape=id>=END_A?44+id-END_A:shapes[id-RAMP_A];
            if(x+part_width(id)>l->width || y+part_height(id)>ROWS)return "Move terrain inside the room";
            rect(&d,4096+shape,x,y,part_width(id),part_height(id));
        }else if(id>=FLOWER && id<=FENCE){
            static const int scenery[]={60,59,33,34,61,47};
            if(theme->file!=822 && theme->file!=830)return "Flowers, bushes and fences need Grassland or Hills";
            rect(&d,4096+scenery[id-FLOWER],x,y,part_width(id),part_height(id));
        }else if(id>=GOOMBA && id<=STARCOIN){
            if(id==STARCOIN && ++stars>3)return "Limit of three Star Coins";
            actor(&a,sprite[id-GOOMBA],x,y,id==RED?1:id==STARCOIN?(stars-1)<<8:0);
        }else if(pipe_part(id)){
            if(x+1>=l->width || y+2>=ROWS)return "Pipe needs two columns and three rows";
            for(int dy=0;dy<3;dy++)for(int dx=0;dx<2;dx++){
                int u=x+dx,v=y+dy;
                if(((dx || dy) && l->grid[v][u]) ||
                   (u==l->sx && v>=l->sy-1 && v<=l->sy) ||
                   (!area && u>=l->gx-1 && u<=l->gx+13 && v>=l->gy-9 && v<=l->gy))
                    return "Clear a 2 x 3 space for each pipe";
            }
            static const int pipes[]={53,109,111};
            rect(&d,pipes[pipe_color(id)],x,y,2,3);
            if(boss_part(id)){
                if(area || ++bosses>1)return "Use one boss pipe in Main";
                rect(&d,102,x,y,2,2);
                // Enter the actual world/course/area so native boss effects
                // and audio resolve against the correct room index.
                unsigned dest=extra[id-EXTRA].param;
                uint8_t *e=t[5]+60;
                entrance(e,x,y,3,dest&15,table(rom,extra[id-EXTRA].kind,5)[8],3);
                e[10]=(dest>>4)&15;
                e[11]=dest>>8;
            }else if(id>=GOOMBA_PIPE){
                if(y<2 || l->grid[y-1][x] || l->grid[y-1][x+1])return "Clear the mouth of the pipe";
                actor(&a,extra[id-EXTRA].kind,x,y-(id>=PLANT_PIPE),extra[id-EXTRA].param);
            }else if(id==UNDERPIPE){
                if(area || ++warps>1)return "Place one underground warp pipe in the main room";
                rect(&d,102,x,y,2,2);
                entrance(t[5]+20,x,y,1,2,0,3);
            }
        }else{
            int w=1;
            if(id==GROUND && theme->ground>=0)while(x+w<l->width && l->grid[y][x+w]==id)w++;
            rect(&d,id==GROUND?(theme->ground<0?61:4096+theme->ground):tile[id],x,y,w,1);
            x+=w-1;
        }
    }
    if(skeeters && liquid!=WATER_LINE)return "Add Water level from Tools for Skeeter";
    // The row under a slope carries the native slope continuation flag.
    // Write it last so the next row of painted ground cannot cover it.
    for(int y=0;y<ROWS-1;y++)for(int x=0;x<l->width;x++){
        int id=l->grid[y][x];
        if(id<RAMP_A || id>GENTLE_B)continue;
        int lip=(id==RAMP_A || id==GENTLE_A)?x+part_width(id):x-1;
        if(lip>=0 && lip<l->width && l->grid[y][lip]==GROUND){
            if((uint8_t*)d-(uint8_t*)terrain>COURSE_BYTES-12)return "Too many separate blocks";
            rect(&d,4096+56,lip,y,1,1);
        }
        static const int support[]={45,44,73,75};
        for(int i=0;i<part_width(id);i++){
            int below=l->grid[y+1][x+i];
            if(below!=GROUND && below!=FILL && below!=EDGE)continue;
            if((uint8_t*)d-(uint8_t*)terrain>COURSE_BYTES-12)return "Too many separate blocks";
            rect(&d,4096+support[id-RAMP_A],x+i,y+1,1,1);
        }
    }
    *d=0xffff;*a++=0xffff;*a++=0xffff;
    header[13]=(uint8_t*)a-buf-off;
    return NULL;
}


// Slot files have fixed sizes. Validate the entire record before using any IDs.
static uint32_t checksum(const Level *l,size_t size){
    uint32_t h=2166136261u;
    for(unsigned i=0;i<size;i++)h=(h^((const uint8_t*)l)[i])*16777619u;
    return h;
}
static int read_record(const char *path,Level *out){
    FILE *f=fopen(path,"rb");
    if(!f)return errno==ENOENT?0:-1;
    uint32_t header[2];
    Level l;
    level_new(&l);
    bool ok=fread(header,sizeof header,1,f)==1;
    size_t n=ok && header[0]==0x314c584e?sizeof(Room):sizeof l;
    ok=ok && (header[0]==0x314c584e || header[0]==0x324c584e) &&
        fread(&l,n,1,f)==1 && fgetc(f)==EOF && !ferror(f) &&
        checksum(&l,n)==header[1] && level_valid(&l);
    fclose(f);
    if(!ok)return -1;
    *out=l;
    return 1;
}
int level_read(int slot,Level *out){
    if((unsigned)slot>=SLOTS)return -1;
    char path[40];sprintf(path,"Levels/%02d.nxl",slot+1);
    int status=read_record(path,out);
    if(status==1)return 1;
    sprintf(path,"Levels/%02d.bak",slot+1);
    int backup=read_record(path,out);
    return backup?backup:status;
}
bool level_write(int slot,const Level *l){
    if((unsigned)slot>=SLOTS || !level_valid(l))return false;
    if(mkdir("Levels",0777) && errno!=EEXIST)return false;
    char path[40],tmp[40],bak[40];
    sprintf(path,"Levels/%02d.nxl",slot+1);
    sprintf(tmp,"Levels/%02d.tmp",slot+1);
    sprintf(bak,"Levels/%02d.bak",slot+1);
    FILE *f=fopen(tmp,"wb");
    if(!f)return false;
    uint32_t header[]={0x324c584e,checksum(l,sizeof *l)};
    bool ok=fwrite(header,sizeof header,1,f)==1 && fwrite(l,sizeof *l,1,f)==1;
    Level check;
    if(fclose(f) || !ok || read_record(tmp,&check)!=1 || memcmp(l,&check,sizeof check))return false;
    int old=read_record(path,&check);
    if(old==1){
        if(remove(bak) && errno!=ENOENT)return false;
        if(rename(path,bak))return false;
    }else if(old<0 && remove(path))return false;
    if(!rename(tmp,path))return true;
    if(old==1)rename(bak,path);
    return false;
}
