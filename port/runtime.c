// Native ILP32 game services. This file is linked with the original game, never libnx.
#include <stdint.h>
#include "arena.h"
typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int32_t s32;
typedef int64_t s64;
#define REG(t,x) (*(volatile t *)(0x84000000u+(x)))
extern u32 host(u32 event,u32 a,u32 b,u32 c);
extern int _Z9nsmb_mainv(void);
extern void *CreateMainHeapInBlock(void *,s32);
extern void *AllocFromCurrentHeapEx(u32,s32);
extern void _ZdlPv(void *);
extern void *memcpy(void *,const void *,u32);
extern void *memset(void *,int,u32);
u8 *nx_rom=(u8*)0x98000000u;
u32 nx_newer,nx_wallpaper;
u32 nx_keys,nx_touch;
u64 nx_ticks;
void (*nx_irq)(u32);
u8 gMenuCommonArchiveMemory[0xb99c],gMessageCommonArchiveMemory[0x4dd4],gSoundArchiveMemory[0x1d20];
void *gMicReadPtr;
static unsigned char save[8192];
static u32 dirty;
void nx_log(const char *msg,u32 value){host(2,(u32)msg,value,0);}
void nx_heap(void){CreateMainHeapInBlock((void*)0x94000000u,0x2000000);}
void * _Znaj(u32 size){return AllocFromCurrentHeapEx(size,4);}
void _ZdlPvj(void *p,u32 size){if(p)_ZdlPv(p);}
void _ZdaPvj(void *p,u32 size){if(p)_ZdlPv(p);}
void _ZdaPv(void *p){if(p)_ZdlPv(p);}
int nx_save(u32 src,u32 dst,u32 len,u32 type){
    if(len>sizeof save)return 0;
    if(type==6 && src<=sizeof save-len)memcpy((void*)dst,save+src,len);
    else if(type==8 && dst<=sizeof save-len){memcpy(save+dst,(void*)src,len); dirty=1;}
    else return 0;
    return 1;
}
u32 nx_course,nx_wide,nx_second,nx_match;
u32 nx_custom,nx_level[4096],nx_terrain[4096];
unsigned nx_home(unsigned step,unsigned row,unsigned slide,unsigned press){
    if(nx_newer || nx_custom)return 0;
    // Send the native title state alongside the editor course buffers.
    unsigned state=step?step|(row<<8)|(slide<<16)|(press<<24):0;
    nx_custom=host(16,state,(u32)nx_level,(u32)nx_terrain);
    return nx_custom;
}
unsigned nx_warp,nx_lost;
void nx_load_area(unsigned flat){
    if(nx_custom && flat<3 && !host(18,flat,(u32)nx_level,(u32)nx_terrain))host(17,0,0,0);
}
void nx_checkpoint(unsigned param){host(19,(param>>8)&255,(param>>16)&255,0);}
void nx_leave_custom(void){
    if(nx_custom && !nx_warp)host(17,nx_lost,0,0);
    nx_warp=0;
}
int nx_block(int x,int y,int original){
    unsigned col=(x>>16)-3,row=((-y)>>16)-11;
    if(!nx_custom || col>=224 || row>=20)return original;
    int v=((u8*)nx_level)[8192+row*224+col];
    if(v)nx_log("editor content",v-1);
    return v?v-1:original;
}
u32 nx_margin;
int nx_pan[2];
u32 nx_border[2];
u32 nx_party,nx_skin,nx_pads[4],nx_lives[4],nx_powers[4];
u32 nx_dead,nx_held,nx_boss,nx_leader;
extern int gLivesRemaining[];
extern u8 gSlotStoredPowers[];
void *nx_item_actor;
u32 nx_reserve[4];
void *nx_players[4];
u32 nx_roster[4]={0,1,2,3},nx_dying[4],nx_mode_step;
extern const uint16_t nx_faces[];
unsigned nx_mode(unsigned unused){
    unsigned n=host(13,(u32)nx_roster,(u32)nx_faces,0);
    if(n>=2 && n<=4){
        nx_party=n;
        nx_dead=nx_held=nx_leader=0;
        for(unsigned i=0;i<4;i++){nx_reserve[i]=0;nx_lives[i]=5;nx_powers[i]=0;nx_players[i]=0;nx_dying[i]=0;}
        return n;
    }
    return 0;
}
extern const u8 nx_icons[];
static u8 life_tiles[10944];
void nx_hud_data(const void *tiles,const void *palette){
    const u8 *src=tiles;
    memcpy(life_tiles,src,20*32);
    memcpy(life_tiles+640,src+114*32,22*32);
    memcpy(life_tiles+1344,nx_icons,608);
    memcpy(life_tiles+1952,palette,32);
    // Stock item tiles 136..407 and palettes 9..13, after the HUD metadata.
    memcpy(life_tiles+2080,src+136*32,272*32);
    memcpy(life_tiles+10784,(const u8*)palette+9*32,5*32);
    memcpy(life_tiles+1984,(const u8*)palette+224,32);
}
void nx_title(unsigned addr){
    if(nx_newer)return;
    // Replace only the lettering of the 144 x 16 tile strip in the title
    // OBJ sheet. The original sprites still handle selection and sliding.
    static const u8 letters[][7]={
        {17,27,21,21,17,17,17},{0,0,17,17,17,19,13},{12,4,4,4,4,4,14},
        {4,4,31,4,4,5,2},{4,0,12,4,4,4,14},{0,30,17,17,30,16,16},
        {12,4,4,4,4,4,14},{0,0,14,1,15,17,15},{0,17,17,15,1,17,14},
        {0,0,14,17,31,16,15},{0,0,22,25,16,16,16}
    };
    u8 *dst=(u8*)addr+0x4e*32;
    u8 px[16][144]={0};
    for(int k=0;k<11;k++)for(int j=0;j<7;j++)for(int i=0;i<5;i++){
        if(!(letters[k][j]&(16>>i)))continue;
        int x=2+k*13+i*2,y=1+j*2;
        for(int v=y-1;v<=y+2;v++)for(int u=x-1;u<=x+3;u++)
            if(!px[v][u])px[v][u]=1;
        for(int v=y;v<=y+1;v++)for(int u=x;u<=x+2;u++)px[v][u]=2;
    }
    for(int y=0;y<16;y++)for(int x=0;x<144;x+=2)
        dst[(y/8)*1024+(x/8)*32+y%8*4+x%8/2]=px[y][x]|(px[y][x+1]<<4);
}
int nx_pair(void){return host(10,(u32)nx_faces,0,0);}
void nx_marker(int x,int y){host(12,(u32)x,(u32)y,0);}
extern int gCurrentSlot,gLinkSessionKind;
int nx_search(u32 lan,u32 luigi,u32 cancel){
    int result=host(9,lan,luigi,cancel);
    if(result>0)nx_match=lan?2:1;
    return result;
}
uint16_t nx_split_tiles[SPLIT_TILES];
int16_t nx_sprite_x[128];
u32 nx_castle_bg[2];
#include "newer_ui.inc"
#include "newer_tables.inc"
extern signed char gSlotPowers[];
// 1 during map events, 2 when selectable, 3..10 while browsing.
u32 nx_map,nx_map_pressed;
// The host returns two cheat bitfields after the display snapshot.
static u32 scroll[16];
u32 nx_autosave,nx_skip_intro,nx_fixed_zoom,nx_no_contact,nx_clear_pending;
u32 nx_cheats[2],nx_cheat_frame;
#include "cheats.h"
u32 nx_cheat_input(u32 keys,u32 jump,u32 run){
    if(ACTIVE_CHEAT(RUN))keys|=2048;
    if(ACTIVE_CHEAT(NORUN))keys&=~run;
    if(ACTIVE_CHEAT(TURBO))keys=(keys&~run)|(nx_cheat_frame%6<3?2048:0);
    if(ACTIVE_CHEAT(AUTO))keys=(keys&~1u)|(nx_cheat_frame%20<2);
    if(ACTIVE_CHEAT(NOJUMP))keys&=~jump;
    if(ACTIVE_CHEAT(MIRROR))keys=(keys&~48u)|((keys&16)<<1)|((keys&32)>>1);
    if(ACTIVE_CHEAT(VERTICAL))keys=(keys&~192u)|((keys&64)<<1)|((keys&128)>>1);
    if(ACTIVE_CHEAT(RIGHT))keys=(keys&~32u)|16;
    if(ACTIVE_CHEAT(LEFT))keys=(keys&~16u)|32;
    if(ACTIVE_CHEAT(NODOWN))keys&=~128u;
    if(ACTIVE_CHEAT(NOUP))keys&=~64u;
    return keys;
}
void nx_lines(const void *bg1,const void *bg3){
    scroll[0]=(u32)bg1;
    scroll[1]=(u32)bg3;
}
void nx_frame(void){
    if(nx_match && !gLinkSessionKind){
        nx_match=0;
        host(9,0,0,1);
    }
    if(dirty && !nx_custom && host(3,(u32)save,sizeof save,0))dirty=0;
    scroll[2]=nx_course && (nx_match==1 || nx_party)?(u32)nx_split_tiles:0;
    scroll[3]=nx_course && nx_wide?(u32)nx_sprite_x:0;
    scroll[4]=nx_course && (u32)gCurrentSlot<2 && nx_castle_bg[gCurrentSlot];
    scroll[5]=nx_course && nx_party?nx_party<<24|nx_lives[1]|nx_lives[2]<<8|nx_lives[3]<<16|
        (nx_dead<<27)|(nx_boss<<31)|((gLivesRemaining[0]==0)<<7):0;
    scroll[6]=(u32)life_tiles;
    if(nx_course){
        life_tiles[2052]=gSlotStoredPowers[0];
        if(nx_match)life_tiles[2053]=gSlotStoredPowers[1];
        for(unsigned i=1;i<nx_party;i++)life_tiles[2052+i]=nx_reserve[i];
    }
    scroll[7]=(gLivesRemaining[0]&127)|(nx_boss<<7);
    scroll[8]=nx_newer|(panel_mode<<1);
    scroll[9]=(u32)panels;
    scroll[10]=nx_course && gSlotPowers[0]==3;
    for(unsigned i=0;i<4;i++)scroll[7]|=nx_roster[i]<<(8+2*i)|((nx_dying[i]!=0)<<(16+i));
    scroll[11]=nx_course || nx_demo || panel_mode?0:nx_map;
    scroll[12]=nx_course && nx_wide && !nx_demo && !nx_match && (u32)gCurrentSlot<2?nx_border[gCurrentSlot]:0;
    nx_keys=host(1,(u32)&nx_touch,nx_demo?0:nx_course,(u32)scroll);
    nx_autosave=scroll[15]&1;
    nx_skip_intro=scroll[15]&2;
    nx_fixed_zoom=scroll[15]&4;
    nx_no_contact=scroll[15]&8;
    for(unsigned i=0;i<2;i++)
        nx_cheats[i]=nx_course && !nx_demo && !nx_match && !nx_party?scroll[13+i]:0;
    nx_cheat_frame++;
    if(nx_demo==1){
        // Keep real controls out of the demonstration course.
        nx_title_input=(nx_keys&9) | (nx_touch?1:0);
        nx_touch=0;
        nx_keys=0;
    }
    if(nx_party && nx_course)host(15,(u32)nx_pads,nx_party,0);
    nx_wide=(nx_keys>>16)&1;
    static u32 last_map_keys;
    nx_map_pressed=nx_keys & ~last_map_keys & 4095;
    last_map_keys=nx_keys & 4095;
    if(nx_map>=3){
        nx_keys&=~4095u;
        nx_touch=0;
    }
    nx_margin=nx_course && nx_wide?(nx_match==1?SPLIT_MARGIN:43):0;
    nx_second=nx_keys>>20;
    if(nx_course && nx_match==1)gCurrentSlot=(nx_keys>>17)&1;
    nx_keys&=4095;
    nx_lines(0,0);
    REG(uint16_t,0x130)=~nx_keys&1023;
    *(volatile uint16_t*)0x827fffa8u=(~(nx_keys>>10)&3)|0x40;
    nx_ticks+=8753;
    if(nx_irq)nx_irq(0);
}
void nx_restart(u32 startup){
    if(dirty)host(3,(u32)save,sizeof save,0);
    host(8,startup,0,0);
}
void nx_gx(u32 addr,u32 data){host(4,addr,data,0);}
void nx_fifo(const void *src,u32 len){host(5,(u32)src,len,0);}
void nx_sub_obj(u32 from,u32 to){
    if(from==to)return;
    void *window=(void*)0x86600000u;
    void *bankD=(void*)0x86860000u,*bankI=(void*)0x868a0000u;
    if(from==8)memcpy(bankD,window,0x20000);
    if(from==256)memcpy(bankI,window,0x4000);
    if(to==8)memcpy(window,bankD,0x20000);
    if(to==256)memcpy(window,bankI,0x4000);
}
void nx_copy(const void *src,void *dst,u32 n){
    if((u32)dst>=0x06000000 && (u32)dst<0x06900000)dst=(void*)((u32)dst+0x80000000u);
    if((u32)dst>=0x84000400u && (u32)dst<0x84000600u){
        if((u32)dst==0x84000400u)nx_fifo(src,n);
        else for(u32 i=0;i<n/4;i++)nx_gx((u32)dst,((u32*)src)[i]);
    }else if(n)memcpy(dst,src,n);
}
void nx_fill(u32 value,void *dst,u32 n){for(u32 i=0;i<n/4;i++)((u32*)dst)[i]=value;}
void FillWordPairs(u32 a,u32 b,u32 *dst,u32 n){for(u32 i=0;i<n/4;i++)dst[i]=(i&1)?b:a;}
void MI_CpuFill8(void*d,u32 v,u32 n){if(n)memset(d,v,n);}
#define ALIAS(f,g) extern __typeof__(g) f __attribute__((alias(#g)))
ALIAS(MIi_CpuClear32,nx_fill); ALIAS(MIi_CpuClearFast,nx_fill);
ALIAS(MI_CpuCopy8,nx_copy); ALIAS(MIi_CpuCopy32,nx_copy); ALIAS(MIi_CpuCopyFast,nx_copy); ALIAS(MIi_CpuSend32,nx_copy);
#define COPY(n) void MI_Copy##n##B(const void*s,void*d){nx_copy(s,d,n);}
COPY(32) COPY(36) COPY(48) COPY(64)
void MI_Zero36B(void*d){memset(d,0,36);}
u32 MI_SwapWord(u32 value,u32 *ptr){u32 old=*ptr;*ptr=value;return old;}
void GX_SendFifo48B(const void*src){nx_fifo(src,48);}
struct lz {u8 *out;s32 remain;uint16_t tmp;u8 count,flags,bits,first,pending;};
int MI_ReadUncompLZ8(struct lz *s,const u8 *p,u32 n){
    while(s->remain>0 && n){
        if(!s->bits){s->flags=*p++;n--;s->bits=8;continue;}
        if(s->flags&128){
            if(!s->pending){s->first=*p++;n--;s->pending=1;continue;}
            int off=((s->first&15)<<8)+(*p++)+1;
            n--;s->pending=0;
            for(int i=3+(s->first>>4);i && s->remain>0;i--,s->remain--){*s->out=s->out[-off];s->out++;}
        }else{*s->out++=*p++;s->remain--;n--;}
        s->bits--;s->flags<<=1;
    }
    return s->remain;
}
void MI_UncompressLZ8(const u8 *src,u8*dest){
    struct lz state={dest,(src[1]|src[2]<<8|src[3]<<16)};
    MI_ReadUncompLZ8(&state,src+4,0xffffffff);
}
ALIAS(UncompressToHalfwords,MI_UncompressLZ8);
u64 nx_div(int rem){
    int mode=REG(uint16_t,0x280)&3;
    s64 a=REG(s64,0x290),b=REG(s64,0x298);
    if(!mode)a=(s32)a;
    if(mode<2)b=(s32)b;
    if(!b)return rem?a:(a<0?1:-1);
    if(b==-1)return rem?0:-(u64)a;
    return rem?a%b:a/b;
}
u32 nx_sqrt(void){
    u64 v=REG(u64,0x2b8),r=0;
    if(!(REG(uint16_t,0x2b0)&1))v=(u32)v;
    for(u64 bit=1ull<<62;bit;bit>>=2){
        if(v>=r+bit){v-=r+bit;r=(r>>1)+bit;}else r>>=1;
    }
    return r;
}
int _s32_div_f(int a,int b){return b?a/b:0;}
u32 _u32_div_f(u32 a,u32 b){return b?a/b:0;}
int OsCountZeroBits(u32 n){return n?__builtin_clz(n):32;}
#define ID(r,c) void MTX_Identity##r##c##_(s32*d){memset(d,0,4*r*c);for(int i=0;i<c;i++)d[i*(c+1)]=4096;}
ID(2,2) ID(3,3) ID(4,3) ID(4,4)
#define ROT(axis,r,i,j) void MTX_Rot##axis##r##3_(s32*d,s32 s,s32 c){ MTX_Identity##r##3_(d);d[4*i]=d[4*j]=c;d[3*i+j]=s;d[3*j+i]=-s;}
ROT(X,3,1,2) ROT(Y,3,2,0) ROT(Z,3,0,1)
ROT(X,4,1,2) ROT(Y,4,2,0) ROT(Z,4,0,1)
void MTX_Copy33To43_(const s32*s,s32*d){memcpy(d,s,36);memset(d+9,0,12);}
void MTX_Copy43To44_(const s32*s,s32*d){for(int i=3;i>=0;i--){for(int j=2;j>=0;j--)d[4*i+j]=s[3*i+j];d[4*i+3]=i==3?4096:0;}}
void MTX_Copy44To43_(const s32*s,s32*d){for(int i=0;i<4;i++)for(int j=0;j<3;j++)d[3*i+j]=s[4*i+j];}
void MTX_Scale43_(s32*d,s32 x,s32 y,s32 z){memset(d,0,48);d[0]=x;d[4]=y;d[8]=z;}
u32 OS_GetProcMode(void){return 0x1f;}
u32 OS_GetDTCMAddress(void){return 0x827e0000;}
u32 OS_GetLockID(void){return 1;}
#define EMPTY(f) int f(void){return 0;}
EMPTY(DC_FlushAll) EMPTY(DC_FlushRange) EMPTY(DC_InvalidateRange) EMPTY(DC_StoreAll)
EMPTY(DC_StoreRange) EMPTY(DC_WaitWriteBufferEmpty) EMPTY(IC_InvalidateAll) EMPTY(IC_InvalidateRange)
EMPTY(InvalidateEntireDataCache) EMPTY(EnableIrqAndFiq) EMPTY(OS_EnableInterrupts)
EMPTY(OS_DisableInterrupts) EMPTY(OS_DisableInterrupts_IrqAndFiq) EMPTY(OS_RestoreInterrupts)
EMPTY(OS_RestoreInterrupts_IrqAndFiq) EMPTY(OS_ReleaseLockID) EMPTY(OS_SpinWait) EMPTY(SVC_WaitByLoop)
EMPTY(MicWaitBusy) EMPTY(RtcWaitBusy) EMPTY(ThreadInitContext) EMPTY(OS_SaveContext)
EMPTY(OS_UnLockCartridge)
void HaltWithRegisters(void){host(0,(u32)__builtin_return_address(0),0,0);}
ALIAS(HaltWithStackSnapshot,HaltWithRegisters);
ALIAS(OS_Halt,HaltWithRegisters);
ALIAS(OS_LoadContext,HaltWithRegisters);
ALIAS(OSi_DoBoot,HaltWithRegisters);
ALIAS(DGTi_hash2_arm4_small,HaltWithRegisters);
#ifdef __aarch64__
void *memcpy(void *dst,const void *src,u32 len){
    for(u32 i=0;i<len;i++)((u8*)dst)[i]=((const u8*)src)[i];
    return dst;
}
void *memset(void *dst,int value,u32 len){
    for(u32 i=0;i<len;i++)((u8*)dst)[i]=value;
    return dst;
}
ALIAS(_Znam,_Znaj);
ALIAS(_ZdlPvm,_ZdlPvj);
ALIAS(_ZdaPvm,_ZdaPvj);
EMPTY(atexit)
void *__dso_handle;
EMPTY(__cxa_atexit)
#endif
int __cxa_guard_acquire(u8*p){return !*p;}
void __cxa_guard_release(u8*p){*p=1;}
// Read the three embedded archives from the ROM's backwards-compressed ARM9 data.
// None of the ARM9 instructions are executed.
static void archives(void){
    u32 *h=(u32*)nx_rom;
    u8 *base=(u8*)0x82000000u;
    memcpy(base,nx_rom+h[8],h[11]);
    u8 *end=base+h[11];
    u32 b=((u32*)end)[-2];
    u8 *stop=end-(b&0xffffff),*src=end-(b>>24),*dst=end+((u32*)end)[-1];
    while(src>stop){
        u8 flags=*--src;
        for(int i=0;i<8 && src>stop;i++,flags<<=1){
            if(flags&128){
                int first=*--src;
                int off=((first&15)<<8)+*--src+3;
                for(int n=3+(first>>4);n;n--){--dst;*dst=dst[off];}
            }else *--dst=*--src;
        }
    }
    memcpy(gMenuCommonArchiveMemory,base+0x26ce0,sizeof gMenuCommonArchiveMemory);
    memcpy(gMessageCommonArchiveMemory,base+0x3267c,sizeof gMessageCommonArchiveMemory);
    memcpy(gSoundArchiveMemory,base+0x37450,sizeof gSoundArchiveMemory);
    memset(base,0,0x100000);
}
void game_start(void){
    nx_newer=((u32*)nx_rom)[19]==3149*8;
    extern void nx_map_icons(void);
    if(nx_newer)nx_map_icons();
    archives();
    memset(save,255,sizeof save);
    // OSSystemWork reset parameter selects the main or minigame entry point.
    *(u32*)0x827ffc20u=host(6,(u32)save,sizeof save,0);
    REG(uint16_t,0x130)=1023;
    REG(u32,0x600)=0x06000000;
#ifdef __aarch64__
    extern void (*ctors_start[])(void),(*ctors_end[])(void);
    for(void (**fn)(void)=ctors_start;fn<ctors_end;fn++)(*fn)();
#endif
    if(nx_newer)newer_tables();
    nx_log("Starting game",0);
    extern void _Z29InitOsCardCallbackAndMainHeapv(void);
    _Z29InitOsCardCallbackAndMainHeapv();
    _Z9nsmb_mainv();
}
