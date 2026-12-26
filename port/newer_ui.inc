// Patch-only ENPG sheets. Coordinates and file groups follow the Newer
// Team's FileSel, NewTS and CRSIN layouts. Pixels remain RGB555 on upload.
typedef uint16_t UiPixel;
static UiPixel panels[2][192][256];
static u8 sheet[0x10400];
static u32 panel_mode,panel_key;
static const u8 *coin_flags;

static const u8 *newer_file(unsigned id){
    u32 *fat=(u32*)(nx_rom+((u32*)nx_rom)[18]);
    return nx_rom+fat[2*id];
}
static int unpack_sheet(unsigned id){
    if(id<2088 || id>=3149)return 0;
    const u8 *src=newer_file(id);
    unsigned size=(src[3]<<16)|(src[2]<<8)|src[1];
    if(src[0]!=16 || size>sizeof sheet)return 0;
    src+=4;
    unsigned pos=0;
    while(pos<size){
        int bits=*src++;
        for(int mask=128;mask && pos<size;mask>>=1){
            if(!(mask&bits)){sheet[pos++]=*src++;continue;}
            unsigned pair=(src[0]<<8)|src[1],back=(pair&4095)+1;
            src+=2;
            if(back>pos)return 0;
            for(unsigned k=3+(pair>>12);k && pos<size;k--,pos++)sheet[pos]=sheet[pos-back];
        }
    }
    return size;
}
static void tile(int screen,int x,int y,int sx,int sy,int w,int h,int transparent){
    const UiPixel *pal=(const UiPixel*)(sheet+65536);
    for(int j=0;j<h;j++)for(int i=0;i<w;i++){
        unsigned dx=x+i,dy=y+j;
        if(dx>=256 || dy>=192)continue;
        u8 idx=sheet[256*(sy+j)+sx+i];
        if(idx || !transparent)panels[screen][dy][dx]=0x8000|pal[idx];
    }
}
static UiPixel course_main[2][192][256],course_edge[2][192][64],banner[64][256];
static int course_time;
static void opening_art(void){
    u8 tiles[10240];
    UiPixel pal[256];
    if(unpack_sheet(2855)!=sizeof tiles)return;
    memcpy(tiles,sheet,sizeof tiles);
    if(unpack_sheet(2856)!=sizeof pal)return;
    memcpy(pal,sheet,sizeof pal);
    for(int id=2858;id>=2857;id--){
        if(unpack_sheet(id)!=2048)return;
        for(int y=0;y<192;y++)for(int x=0;x<256;x++){
            unsigned entry=((UiPixel*)sheet)[(y/8)*32+x/8];
            unsigned col=(x&7)^((entry&1024)?7:0);
            unsigned row=(y&7)^((entry&2048)?7:0);
            unsigned offset=(entry&1023)*32+row*4+col/2;
            if(offset>=sizeof tiles)continue;
            unsigned c=(tiles[offset]>>(4*(col&1)))&15;
            if(c || id==2858)panels[1][y][x]=0x8000|pal[(entry>>12)*16+c];
        }
    }
}
static void capture_edges(int side){
    const UiPixel *pal=(const UiPixel*)(sheet+65536);
    for(int y=0;y<192;y++)for(int x=0;x<64;x++){
        int idx=sheet[256*y+x+(x<32?0:192)];
        course_edge[side][y][x]=idx?0x8000|pal[idx]:0x8000;
    }
}
void nx_ui(unsigned mode,unsigned key){
    if(!nx_newer || (mode==panel_mode && key==panel_key))return;
    panel_mode=0;
    panel_key=key;
    if(!mode)return;
    memset(panels,0,sizeof panels);
    if(mode==7){
        opening_art();
    }else if(mode==1){
        // Newer's A3I5 world logo over the running title scene.
        int size=unpack_sheet(3080+(key&7));
        if(size<65764)return;
        const UiPixel *pal=(const UiPixel*)(sheet+size-64);
        for(unsigned i=0;i<256*108;i++){
            int texel=sheet[164+i];
            if(texel>=96)panels[0][8+i/256][i%256]=0x8000|pal[texel&31];
        }
    }else if(mode==2){
        unsigned slot=key&3;
        if(slot>2 || unpack_sheet(3068)!=66048)return;
        tile(0,0,0,0,0,256,192,0);
        tile(0,16,160,0,192,56,32,1);
        tile(0,72,160,56+24*slot,192,24,32,1);
        unsigned world=(key>>(4+slot*4))&15;
        if(!world){
            unpack_sheet(3069);
            tile(0,80,64,0,80,96,64,1);
        }else{
            unpack_sheet(3070);
            tile(0,88,64,0,0,64,16,1);
            tile(0,0,64,16*((world-1)%4),64+16*((world-1)/4),16,16,1);
        }
        unpack_sheet(3072);
        tile(1,0,0,0,0,256,192,0);
        for(int i=0;i<3;i++){
            int x=12+i*76,y=14+(i&1)*54,which=i==slot;
            int k=(key>>(4+i*4))&15;
            int a=k/3%2*128,b=k%3*80;
            unpack_sheet(which?3079:3073);
            tile(1,x-8,(i&1)*54-1,(i&1)*96,(i/2)*96,96,96,1);
            unpack_sheet((which && k?3077:3074)+k/6);
            tile(1,x,y,a,b,80,72,1);
            tile(1,x+16,y-8,208,k?248:240,48,8,1);
            if(i){
                tile(1,x+8,y+20,a+80,b+24*(i-1),48,24,1);
                tile(1,x+56,y+20,a+80+16*i,b+48,16,24,1);
            }
        }
    }else if(mode==4){
        // Course order on each of the eight world-select sheets.
        static const u8 levels[8][12]={
            {1,2,3,5,6,12,4,7},{1,2,3,4,7,9,12,5,10},{2,4,7,11,13,15,8,5,10},
            {1,2,3,6,9,10,14,8,4,11},{1,3,7,10,13,16,18,8,5,11},
            {2,4,6,7,8,10,11,13,19,5,12},{1,3,4,6,7,16,17,8,2,5,10},
            {1,2,4,5,7,8,9,10,11,3,6,12}};
        if(key>=8 || !coin_flags)return;
        unpack_sheet(3048+key);
        tile(0,0,0,0,0,256,192,0);
        unpack_sheet(3058);
        tile(1,0,0,0,0,256,192,0);
        int total=0;
        for(int w=0;w<8;w++)for(int i=0;i<12 && levels[w][i];i++){
            int coins=coin_flags[w*25+levels[w][i]];
            for(int j=0;j<3;j++)total+=(coins>>j)&1;
        }
        int dx=42;
        for(int divisor=100;divisor;divisor/=10)if(total>=divisor || divisor==1){
            int digit=total/divisor%10;
            tile(1,dx,153,digit*24,192,23,32,1);
            dx+=21;
        }
        tile(1,dx,153,0,224,72,32,1);
        unpack_sheet(3059+key);
        tile(1,0,12,0,128,256,128,1);
        for(int i=0;i<12 && levels[key][i];i++){
            int coins=coin_flags[key*25+levels[key][i]];
            int x=61+126*(i/6),y=12+17*(i%6);
            for(int j=0;j<3;j++,x+=17)if(coins&(1<<j))tile(1,x,y,x,y,17,17,1);
        }
    }else if(mode==3){
        unsigned index=key&255,lives=(key>>8)&127;
        if(unpack_sheet(2127)<(index+1)*4)return;
        unsigned level=((UiPixel*)sheet)[index*2],world=((UiPixel*)sheet)[index*2+1];
        if(!level)level=world=2128;
        if(unpack_sheet(level)!=66048)return;
        tile(0,0,0,0,0,256,192,0);
        tile(0,10,96,(key&32768)?40:0,216,36,32,0);
        if(lives>9)tile(0,46,100,16*(lives/10),196,16,20,1);
        tile(0,lives>9?(lives<20?58:60):46,100,16*(lives%10),196,16,20,1);
        memcpy(course_main[0],panels[0],sizeof course_main[0]);
        if(unpack_sheet(level+1)!=66048)return;
        capture_edges(0);
        tile(0,0,0,32,0,128,64,0);
        tile(0,128,0,32,64,128,64,0);
        memcpy(banner,panels[0],sizeof banner);
        if(unpack_sheet(world)!=66048)return;
        tile(1,0,0,0,0,256,192,0);
        memcpy(course_main[1],panels[1],sizeof course_main[1]);
        if(unpack_sheet(world+1)!=66048)return;
        capture_edges(1);
        course_time=0;
        for(int i=0;i<2;i++)for(int y=0;y<192;y++)for(int x=0;x<256;x++)panels[i][y][x]=0x8000;
    }
    panel_mode=mode;
}
void nx_world_ui(int index,const u8 *flags){
    coin_flags=flags;
    nx_ui(index<0?0:4,index);
}

// The interpolation table is read from the verified 1.19 image.
int nx_course_anim(void){
    if(panel_mode!=3)return 1;
    int t=course_time;
    int fast=(nx_keys&1)!=0;
    if(t>=295)return 1;
    int waiting=t>=55 && t<255;
    int next=t+(fast?(waiting?5:2):1);
    course_time=t<55 && next>55?55:waiting && next>255?255:next;
    if(t<15)return 0;
    if(!waiting){
        int i=t<55?t-15:295-t;
        const u32 *curve=(const u32*)(nx_rom+33554432+0x9b490);
        int k=i*32/40;
        u32 v=curve[k];
        if(k<32)v+=(u64)(curve[k+1]-v)*(i*32%40)/40;
        int offset=(u64)288*(0xffffffffu-v)/0xffffffffu;
        for(int side=0;side<2;side++){
            int dx=(side^(t>=255))?-offset:offset;
            for(int y=0;y<192;y++)for(int x=0;x<256;x++){
                int sx=x-dx;
                UiPixel c=0x8000;
                if((unsigned)sx<256)c=course_main[side][y][sx];
                else if(sx>=-32 && sx<288)c=course_edge[side][y][sx<0?sx+32:sx-224];
                panels[side][y][x]=c;
            }
        }
    }else if(t<=85){
        static const u8 drop[]={0,7,14,22,29,36,42,48,53,58,62,65,68,70,71,72,71,71,70,70,70,69,69,68,67,66,66,65,65,65,64};
        int h=drop[t-55];
        memcpy(panels,course_main,sizeof course_main);
        for(int y=0;y<h;y++)if(y>=h-64)memcpy(panels[0][y],banner[y+64-h],512);
        if(t==85)memcpy(course_main[0],banner,sizeof banner);
    }
    return 0;
}
static UiPixel title_logo[108][256];
unsigned nx_runners;
static unsigned title_tick;
unsigned nx_opening,nx_file_music;

// The patch stores independent sequence, wave and instrument files for
// these scenes. Bind an in-memory copy of the bank to its immutable SWAR.
void nx_scene_audio(int seq,void **sequence,void **bank){
    static u32 banks[2][256];
    if(!nx_newer || !((seq==27 && nx_file_music) || seq==109))return;
    unsigned opening=seq==109,id=opening?2798:2789;
    u32 *copy=banks[opening];
    const u8 *src=newer_file(id+2);
    u32 size=((const u32*)src)[2];
    if(size<60 || size>sizeof banks[0])return;
    memcpy(copy,src,size);
    copy[6]=(u32)newer_file(id+1);
    *sequence=(void*)newer_file(id);
    *bank=copy;
    nx_log("Newer scene music",id);
}
void nx_story_frame(unsigned t){
    if(t<260 || (t>291 && t<760))return;
    int a=t>=760?790-(int)t:(int)t-259;
    const u8 *tex=newer_file(2695)+164;
    const UiPixel *pal=(const UiPixel*)(tex+32768);
    for(int y=0;y<128;y++)for(int x=0;x<256;x++){
        unsigned v=tex[y*256+x];
        panels[0][y+32][x]=(int)(v>>5)*a>7*((x*13+y*7)&31)?0x8000|pal[v&7]:0;
    }
}
static UiPixel file_old[192][256],file_target[192][256];
static int file_slide,file_dir;
void nx_file_frame(unsigned key){
    if(panel_mode!=2 || panel_key!=key){
        int first=panel_mode!=2;
        file_dir=first || (key&3)==((panel_key&3)+1)%3?1:-1;
        if(!first)memcpy(file_old,panels[0],sizeof file_old);
        nx_ui(2,key);
        memcpy(file_target,panels[0],sizeof file_target);
        if(first){
            for(int y=0;y<192;y++)for(int x=0;x<256;x++)file_old[y][x]=0x8000;
        }
        file_slide=16;
    }
    if(!file_slide)return;
    int dx=file_dir*file_slide*file_slide;
    for(int y=0;y<192;y++)for(int x=0;x<256;x++){
        int sx=x-dx;
        panels[0][y][x]=(unsigned)sx<256?file_target[y][sx]:file_old[y][sx&255];
    }
    if(!--file_slide)memcpy(panels[0],file_target,sizeof file_target);
}
int nx_title_can_enter(void){return title_tick>140;}
static int logo_height(int t){
    if(t<17)return 152-9*t;
    t-=17;
    for(int impulse=56;impulse>=32;impulse-=24){
        int height=0,speed=impulse;
        do{
            if(!t--)return height/16;
            speed-=5;
            height+=speed;
        }while(height>=0);
    }
    return 0;
}
void nx_title_frame(unsigned world){
    unsigned tick=title_tick++;
    if(tick<105){
        if(!tick || tick==65 || tick==85){
            unpack_sheet(2088);
            tile(0,0,0,0,0,256,192,0);
            unpack_sheet(2089);
            tile(1,0,0,0,0,256,192,0);
            if(tick)tile(1,213,168,tick==65?0:32,192,32,24,0);
        }
        panel_mode=5;
        return;
    }
    if(tick==105 || panel_mode!=6){
        nx_ui(1,world);
        memcpy(title_logo,panels[0]+8,sizeof title_logo);
        unpack_sheet(3089);
        tile(1,0,0,0,0,256,192,0);
        unpack_sheet(3090+world);
    }
    int t=tick-105;
    int y=-logo_height(t);
    memset(panels[0],0,sizeof panels[0]);
    if(y>-108)memcpy(panels[0]+(y>0?y:0),title_logo+(y<0?-y:0),(108+(y<0?y:0))*512);
    int x=((t>25?(t-25)*2:0)+240)&255;
    tile(1,0,0,x,216,256-x,40,0);
    tile(1,256-x,0,0,216,x,40,0);
    if(t>=35){
        int f=(t-35)/2;
        if(f>=6){f=(f-1)%24;f=f<12?6+f:29-f;}
        tile(1,64,93,f<9?0:128,(f%9)*24,128,24,0);
    }
    if(t>=55){
        const u8 *tex=newer_file(3088);
        const UiPixel *pal=(const UiPixel*)(tex+164+2048);
        for(int i=0;i<4096;i++){
            int c=(tex[164+i/2]>>((i&1)*4))&15;
            if(c && (int)t-55>((i*13)&31))panels[0][176+i/256][i%256]=0x8000|pal[c];
        }
    }
    panel_mode=6;
}
