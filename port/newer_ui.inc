// Patch-only ENPG sheets. Coordinates and file groups follow the Newer
// Team's FileSel, NewTS and CRSIN layouts. Pixels remain RGB555 on upload.
#include "lz10.h"
typedef uint16_t UiPixel;
// The third plane carries 5-bit title and story opacity for the main screen.
static UiPixel panels[3][192][256];
static u8 sheet[0x10400];
static u32 panel_mode,panel_key;
static const u8 *coin_flags;

static const u8 *newer_file(unsigned id){
    u32 *fat=(u32*)(nx_rom+((u32*)nx_rom)[18]);
    return nx_rom+fat[2*id];
}
static int unpack_sheet(unsigned id){
    if(id<2088 || id>=3149)return 0;
    return unpack_lz10(newer_file(id),sheet,sizeof sheet);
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
static int course_time,drop_time,blink,choosing,held,arrow,character;
unsigned nx_intro_active;
extern void nx_intro_sound(unsigned);
extern void nx_intro_character(unsigned);
// The course archive is separate from the main SDAT. The bank's first
// wave link is a native pointer, so bind it in a writable copy.
void *nx_intro_effect(int bank){
    static u32 copy[36];
    if(!bank)return (void*)newer_file(2847);
    memcpy(copy,newer_file(2846),sizeof copy);
    copy[6]=(u32)newer_file(2845);
    return copy;
}
static void course_prompt(void){
    int lives=(panel_key>>8)&127;
    int x=46+(lives%10<2?12:14)+(lives<10?0:lives<20?12:14);
    tile(0,10,96,character?40:0,216,36,32,0);
    tile(0,8,128,8,160,64,9,0);
    if(choosing){
        tile(0,14,129,134,233,10,8,0);
        tile(0,24,128,144,232,44,9,0);
        tile(0,0,100,arrow==32?112:88,220,10,20,0);
        tile(0,x,100,arrow==16?104:80,220,8,20,1);
    }else{
        tile(0,x,100,x,164,8,20,0);
        tile(0,0,100,0,164,10,20,0);
        tile(0,20,129,blink<30?136:128,217,8,8,0);
        tile(0,30,128,146,216,34,9,0);
    }
}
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
static unsigned file_counts,file_stars,file_score;
static void file_number(unsigned value,int x,int y,int sy,int digits){
    unsigned divisor=1;
    for(int i=1;i<digits;i++)divisor*=10;
    if(digits==8){
        for(unsigned d=divisor;d;d/=10)x-=value/d%10<2?6:7;
    }else while(divisor>1 && divisor>value)divisor/=10;
    for(;divisor;divisor/=10){
        unsigned digit=value/divisor%10;
        tile(0,x,y,16*digit,sy,16,sy==180?40:32,1);
        x+=digit<2?12:14;
    }
}
static void file_preview(unsigned world){
    // The world card is split across the eight rows of Newer's ENPG atlas.
    unsigned col=world%4,row=world/4;
    unpack_sheet(3070);
    tile(0,32,32,0,0,64,16,1);
    tile(0,0,96,0,16,16,32,1);
    tile(0,16,112,16,32,48,32,1);
    tile(0,0,64,16,16,16,16,1);
    tile(0,0,80,16*col,64+16*row,16,16,1);
    tile(0,96,48,16*col,96+80*row,16,80,1);
    tile(0,16,48,64+80*row,64*col,80,64,1);
    tile(0,64,112,224,32*world,32,32,1);
    if(world==4)tile(0,32,112,32,16,32,16,1);
    unpack_sheet(3069);
    tile(0,112,32,112,32,112,96,1);
    if((file_counts&255)==99){
        tile(0,128,32,128,0,32,32,1);
        tile(0,150,44,160,156,28,20,1);
    }else file_number(file_counts&255,150,32,144,2);
    file_number((file_counts>>8)&255,220,32,144,2);
    if(file_stars==240){
        tile(0,160,80,160,16,32,16,1);
        tile(0,182,78,160,190,40,20,1);
    }else file_number(file_stars,182,68,180,3);
    file_number(file_score,180,112,224,8);
}
void nx_ui(unsigned mode,unsigned key){
    if(!nx_newer || (mode==panel_mode && key==panel_key))return;
    nx_intro_active=0;
    panel_mode=0;
    panel_key=key;
    if(!mode)return;
    memset(panels,0,sizeof panels);
    if(mode==7){
        opening_art();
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
        }else file_preview(world-1);
        unpack_sheet(3072);
        tile(1,0,0,0,0,256,192,0);
        for(int pass=1;pass<=3;pass++){
            int i=(slot+pass)%3;
            int x=12+i*76,y=14+(i&1)*54,which=i==slot;
            int k=(key>>(4+i*4))&15;
            int frame=k+3*which,base=which?3075:3074;
            int a=frame/3%2*128,b=frame%3*80;
            unpack_sheet(which?3079:3073);
            tile(1,x-8,(i&1)*54-1,(i&1)*96,(i/2)*96,96,96,1);
            unpack_sheet(base+frame/6);
            tile(1,x,y,a,b,80,72,1);
            if(i){
                tile(1,x+8,y+20,a+80,b+24*(i-1),48,24,1);
                tile(1,x+56,y+20,a+80+16*i,b+48,16,24,1);
            }
            int stars=(key>>(16+3*i))&7;
            if(stars&2)tile(1,x+32,y+52,a+80,b+48,16,24,1);
            for(int j=0;j<2;j++)if(stars&(1<<(2*j))){
                tile(1,x+20+36*j,y+44,a+96,b+72,4,4,1);
                for(int r=0;r<2;r++)tile(1,x+8+40*j,y+48+8*r,a+48*j+24*r,b+72,24,8,1);
            }
            if(frame>=6)unpack_sheet(base);
            tile(1,x+16,y-8,208,k?248:240,48,8,1);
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
        character=(key>>15)&1;
        blink=choosing=held=arrow=drop_time=0;
        course_prompt();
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
        // Keep the correct level's prompt and both heads for live swaps.
        if(unpack_sheet(level)!=66048)return;
        nx_intro_active=1;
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
    int fast=(nx_keys&256)!=0;
    if(t>=295){nx_intro_active=0;return 1;}
    if(!(nx_keys&0x37) && !nx_touch)held=0;
    int waiting=t>=55 && t<255;
    int next=t+(fast && t>=15?(waiting?5:2):1);
    course_time=t<55 && next>55?55:waiting && next>255?255:next;
    if(t==14)nx_intro_sound(282); // Slide in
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
    }else{
        static const u8 drop[]={0,7,14,22,29,36,42,48,53,58,62,65,68,70,71,72,71,71,70,70,70,69,69,68,67,66,66,65,65,65,64};
        memcpy(panels,course_main,sizeof course_main);
        if(drop_time<=30){
            int h=drop[drop_time++];
            nx_intro_sound(283); // Banner, unless already playing
            for(int y=0;y<h;y++)if(y>=h-64)memcpy(panels[0][y],banner[y+64-h],512);
            if(drop_time==31)memcpy(course_main[0],banner,sizeof banner);
        }
        if(choosing){
            course_time=t;
            if(!held){
                arrow=0;
                if(nx_keys&48){
                    arrow=(nx_keys&32)?32:16;
                    held=1;
                    nx_intro_sound(229);
                    character^=1;
                    nx_intro_character(character);
                }
                if(nx_keys&1){
                    nx_intro_sound(233);
                    nx_intro_sound(character?291:290);
                    choosing=arrow=0;
                    held=1;
                    blink=30;
                    course_time=55;
                }
            }
        }else if(!held && (nx_keys&4)){
            choosing=held=1;
            course_time=t;
            nx_intro_sound(289);
        }else{
            blink=(blink+1)%60;
            if(blink==30)nx_intro_sound(279);
            if(course_time==255){
                nx_intro_sound(284);
                nx_intro_sound(282);
            }
        }
        course_prompt();
        memcpy(course_main[0][96],panels[0][96],41*512);
    }
    return 0;
}
static UiPixel title_logo[160][256];
static UiPixel logo_alpha[160][256];
static void decode_title_logo(unsigned world){
    int size=unpack_sheet(3080+world);
    memset(title_logo,0,sizeof title_logo);
    if(size<65764)return;
    // The eighth NSBTX uses 256 indexed colors with transparent index
    // zero. The other seven store 3-bit alpha and a 5-bit index.
    unsigned format=(sheet[103]>>2)&7;
    if(format!=1 && !(format==4 && size>=66212))return;
    const UiPixel *pal=(const UiPixel*)(sheet+164+65536);
    for(unsigned y=0;y<160;y++)for(unsigned x=0;x<256;x++){
        unsigned texel=sheet[164+y*256+x];
        unsigned a=format==4?(texel?7:0):texel>>5;
        logo_alpha[y][x]=(a<<2)|(a>>1);
        if(a)title_logo[y][x]=0x8000|pal[format==4?texel:texel&31];
    }
}
// 1 loads and plays the title course, 2 returns to the file menu.
unsigned nx_demo,nx_title_input,nx_title_world,nx_title_time,nx_title_confirm;
static unsigned title_tick;
unsigned nx_opening,nx_file_music;

// Bind the patched confirmation SSAR, SBNK and SWAR without modifying ROM.
void *nx_title_effect(int bank){
    static u32 copy[19];
    if(!bank)return (void*)newer_file(2792);
    memcpy(copy,newer_file(2793),74);
    copy[6]=(u32)newer_file(2794);
    nx_log("Newer title effect",2792);
    return copy;
}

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
    if(t<260 || (t>290 && t<760) || t>790)return;
    int a=t>=760?790-(int)t:(int)t-259;
    const u8 *tex=newer_file(2695)+164;
    const UiPixel *pal=(const UiPixel*)(tex+32768);
    for(int y=0;y<128;y++)for(int x=0;x<256;x++){
        unsigned v=tex[y*256+x];
        unsigned opacity=((v>>5)*a+3)/7;
        panels[0][y+24][x]=opacity?0x8000|pal[v&31]:0;
        panels[2][y+24][x]=opacity;
    }
}
static UiPixel file_old[192][256],file_target[192][256];
static int file_slide,file_dir;
void nx_file_frame(unsigned key,unsigned counts,unsigned stars,unsigned score){
    if(panel_mode==2 && panel_key==key && (counts!=file_counts || stars!=file_stars || score!=file_score))
        panel_key=~key;
    file_counts=counts;
    file_stars=stars;
    file_score=score;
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
int nx_title_can_enter(void){return title_tick>=105;}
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
        decode_title_logo(world);
        unpack_sheet(3089);
        tile(1,0,0,0,0,256,192,0);
        unpack_sheet(3090+world);
    }
    int t=tick-105;
    int departure=t>3800?t-3800:0;
    int y=t<68?-160:-logo_height(t-68)-3*departure;
    memset(panels[0],0,sizeof panels[0]);
    if(y>-160){
        memcpy(panels[0],title_logo-y,(160+y)*512);
        memcpy(panels[2],logo_alpha-y,(160+y)*512);
    }
    int x=((t>93?(t-93)*2:0)+240)&255;
    tile(1,0,0,x,216,256-x,40,0);
    tile(1,256-x,0,0,216,x,40,0);
    if(t>=190){
        int f=(t-190)/2;
        if(f>=6){f=(f-1)%24;f=f<12?6+f:29-f;}
        if(nx_title_confirm || departure)f=5-(int)(nx_title_confirm?nx_title_confirm:departure)/2;
        if(f>=0)tile(1,64,93,f<9?0:128,(f%9)*24,128,24,0);
    }
    if(t>=159 && departure<31){
        const u8 *tex=newer_file(3088);
        const UiPixel *pal=(const UiPixel*)(tex+164+2048);
        for(int i=0;i<4096;i++){
            int c=(tex[164+i/2]>>((i&1)*4))&15;
            if(c){
                panels[0][176+i/256][i%256]=0x8000|pal[c];
                panels[2][176+i/256][i%256]=t>=189?31-departure:t-158;
            }
        }
    }
    panel_mode=6;
}
void nx_title_reset(void){
    title_tick=105;
    nx_title_time=nx_title_input=nx_title_confirm=0;
}
void nx_title_transition(void){
    for(unsigned s=0;s<2;s++)for(unsigned y=0;y<192;y++)
        for(unsigned x=0;x<256;x++)panels[s][y][x]=0x8000;
    panel_mode=5;
}
