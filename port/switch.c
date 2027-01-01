#include <switch.h>
#include <switch/crypto/sha1.h>
#include <stdio.h>
#include <stdint.h>
#include <malloc.h>
#include <stdlib.h>
#include <setjmp.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include "port.h"
#include "sound.h"
#include "batch.h"
#include "gpu2d.h"
#include "settings.h"
#include "editor.h"
#include "versus.h"
#include "newer.h"

extern const u32 game_image[];
extern const u8 game_end[];
extern void enter_game(uintptr_t entry);
extern void video_command(u32,u32);
extern u32 *video_frame(void);
extern void display_open(void),display_frame(const void*),display_close(void);
static PadState pad,second,third,fourth;
static PadState *const party_pads[]={&pad,&second,&third,&fourth};
static bool sockets;
static void end_match(void){
    versus_mode=split_eye=0;
    if(sockets){versus_close();socketExit();sockets=false;}
}
static jmp_buf quit;
static u32 startup;
static unsigned frames;
static struct {
    u64 last, late, elapsed, render, present;
    unsigned ticks, shown, gpu;
    bool skipped;
} timing;
static const void *last_pixels;
static void apply_volume(void){
    sound_volume(option[MASTER],option[MUSIC],option[EFFECTS]);
}
static char error[200];
static FILE *logfile;
static struct {uintptr_t address;void*backing;size_t size;} regions[12];
static int count;

static void trace(const char *msg,u32 value){
    if(logfile){fprintf(logfile,"%u  %s  %08x\n",frames,msg,value);fflush(logfile);}
}

// Keep playback on the game thread so sound bank unloads cannot race the mixer.
// audout owns each page until it returns the corresponding buffer.
enum { AUDIO_PAGES=3, PAGE_BYTES=4096, SAMPLES=48000/60 };
static AudioOutBuffer sound_pages[AUDIO_PAGES];
static unsigned allocated_pages;
static bool audio_ready;

static void audio_close(void){
    if(!audio_ready)return;
    audoutStopAudioOut();
    audoutExit();
    free(sound_pages[0].buffer);
    audio_ready=false;
}

static void audio_open(void){
    Result rc=audoutInitialize();
    if(R_FAILED(rc)){trace("audout init failed",rc);return;}
    if(audoutGetChannelCount()!=2 || audoutGetPcmFormat()!=PcmFormat_Int16 || audoutGetSampleRate()!=48000){
        trace("unsupported audio format",audoutGetSampleRate());
        audoutExit();
        return;
    }
    u8 *pages=memalign(PAGE_BYTES,AUDIO_PAGES*PAGE_BYTES);
    if(!pages){trace("no audio memory",0);audoutExit();return;}
    for(unsigned i=0;i<AUDIO_PAGES;i++){
        sound_pages[i]=(AudioOutBuffer){.buffer=pages+i*PAGE_BYTES,.buffer_size=PAGE_BYTES,
                                        .data_size=SAMPLES*2*sizeof(s16)};
    }
    audio_ready=true;
    rc=audoutStartAudioOut();
    if(R_FAILED(rc)){trace("audout start failed",rc);audio_close();return;}
    // Prime the queue with one frame of silence to absorb presentation jitter.
    memset(pages,0,PAGE_BYTES);
    armDCacheFlush(pages,PAGE_BYTES);
    rc=audoutAppendAudioOutBuffer(&sound_pages[0]);
    if(R_FAILED(rc)){trace("audout prime failed",rc);audio_close();return;}
    allocated_pages=1;
    trace("stereo audio started",audoutGetSampleRate());
}

static AudioOutBuffer *audio_acquire(void){
    if(!audio_ready)return NULL;
    if(allocated_pages<AUDIO_PAGES)return &sound_pages[allocated_pages++];
    AudioOutBuffer *done=NULL;
    u32 count=0;
    Result rc=audoutGetReleasedAudioOutBuffer(&done,&count);
    if(R_FAILED(rc)){trace("audout release failed",rc);audio_close();return NULL;}
    if(!count){
        // Bound the wait if playback is suspended or the game runs ahead.
        rc=audoutWaitPlayFinish(&done,&count,12000000);
        if(R_FAILED(rc)||!count)return NULL;
    }
    return done;
}

static void audio_frame(void){
    static s16 discard[SAMPLES*2];
    static bool logged;
    AudioOutBuffer *page=audio_acquire();
    // Keep sequence clocks and command completion working even without a device.
    s16 *pcm=page?page->buffer:discard;
    sound_mix(pcm,SAMPLES,48000);
    if(!page)return;
    bool signal=false;
    if(!logged){
        for(unsigned i=0;i<SAMPLES*2;i++)if(pcm[i]){signal=true;break;}
    }
    armDCacheFlush(pcm,page->data_size);
    Result rc=audoutAppendAudioOutBuffer(page);
    if(R_FAILED(rc)){trace("audout submit failed",rc);audio_close();return;}
    if(signal){trace("first nonzero audio submitted",frames);logged=true;}
}
// The Switch runs both halves directly. The ILP32 side needs its own stack
// and fixed virtual addresses. Map only memory allocated by this process.
static bool map_region(uintptr_t addr,size_t size,const void *data,size_t len,bool code){
    Handle proc=envGetOwnProcessHandle();
    void *p=memalign(4096,size);
    if(!p||len>size){free(p);return false;}
    memset(p,0,size);
    if(len)memcpy(p,data,len);
    if(code)armDCacheFlush(p,size);
    Result rc=svcMapProcessCodeMemory(proc,addr,(uintptr_t)p,size);
    if(R_FAILED(rc)){free(p);trace("map failed",rc);return false;}
    regions[count++]=(typeof(regions[0])){addr,p,size};
    rc=svcSetProcessMemoryPermission(proc,addr,size,code?Perm_Rx:Perm_Rw);
    if(R_FAILED(rc)){trace("permission failed",rc);return false;}
    if(code)armICacheInvalidate((void*)addr,size);
    return true;
}
static bool load(void){
    static const u8 expected[]={0xa2,0x27,0x13,0x71,0x1b,0x5c,0xd5,0x8d,0xfb,0xaf,0xc9,0x68,0x8d,0xad,0xea,0x66,0xc5,0x98,0x88,0xce};
    if(!envGetOwnProcessHandle()||!envIsSyscallHinted(0x77)||!envIsSyscallHinted(0x78)||!envIsSyscallHinted(0x73)){
        strcpy(error,"Process mapping unavailable. Use full-memory hbmenu.");return false;
    }
    strcpy(error,"Memory mapping failed. Launch from full-memory hbmenu.");
    if(!map_region(0x98000000,2*ROM_SIZE,NULL,0,false))return false;
    void *rom=(void*)0x98000000u;
    FILE *f=fopen("nsmb.nds","rb");
    if(!f){strcpy(error,"Place nsmb.nds next to NSMBDS_NX.nro.");return false;}
    bool ok=fread(rom,1,0x2000000,f)==0x2000000 && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    u8 hash[20];
    if(ok)sha1CalculateHash(hash,rom,0x2000000);
    if(!ok||memcmp(hash,expected,20)){strcpy(error,"Expected the unmodified USA A2DE ROM (32 MiB).");return false;}
    trace("ROM verified",0);
    menu_load(rom);
    size_t size=(uintptr_t)game_end-(uintptr_t)game_image;
    size_t text=game_image[1]-0x90000000;
    if(game_image[3]!=0x4e534d42||text>=size||game_image[2]<0x90000000+size)return false;
    if(!map_region(0x90000000,text,game_image,text,true)||
       !map_region(game_image[1],game_image[2]-game_image[1],(const u8*)game_image+text,size-text,false)||
       !map_region(0x93800000,0x2800000,NULL,0,false)||
       !map_region(0x82000000,0x800000,NULL,0,false)||
       !map_region(0x84000000,0x10000,NULL,0,false)||
       !map_region(0x85000000,0x1000,NULL,0,false)||
       !map_region(0x86000000,0x900000,NULL,0,false)||
       !map_region(0x87000000,0x1000,NULL,0,false))return false;
    error[0]=0;
    return true;
}

static const char *switch_mod(void){
    u8 *base=(void*)0x98000000u;
    if(!newer_active){
        static const u8 expected[]={0xe0,0x6f,0x46,0xc3,0x36,0x3c,0xf6,0x7f,0x91,0x75,0xd2,0x21,0xaa,0xcd,0x36,0x4f,0xde,0xde,0x6e,0x05};
        FILE *f=fopen("Mods/NewerDS.xdelta","rb");
        if(!f)return "Missing Mods/NewerDS.xdelta";
        u8 *patch=malloc(PATCH_SIZE);
        bool ok=patch && fread(patch,1,PATCH_SIZE,f)==PATCH_SIZE && fgetc(f)==EOF && !ferror(f);
        fclose(f);
        if(ok)ok=newer_decode(base,patch,base+ROM_SIZE);
        free(patch);
        u8 hash[20];
        if(ok)sha1CalculateHash(hash,base+ROM_SIZE,NEWER_SIZE);
        if(!ok || memcmp(hash,expected,20))return "Expected Newer DS 1.19 for the USA ROM.";
    }
    newer_active=!newer_active;
    newer_mount(base,newer_active);
    trace("Newer DS",newer_active);
    return NULL;
}
#define SAVE_FILE(ext) (newer_active?"newer" ext:"nsmb" ext)
static bool write_save(const void *p,size_t n){
    FILE *f=fopen(SAVE_FILE(".tmp"),"wb");
    if(!f)return false;
    bool ok=fwrite(p,1,n,f)==n;
    if(fclose(f)!=0||!ok)return false;
    if(access(SAVE_FILE(".sav"),F_OK)==0){
        remove(SAVE_FILE(".bak"));
        if(rename(SAVE_FILE(".sav"),SAVE_FILE(".bak")))return false;
    }
    return rename(SAVE_FILE(".tmp"),SAVE_FILE(".sav"))==0;
}
static u64 held_buttons(PadState *p){
    u64 raw=padGetButtons(p);
    u32 style=padGetStyleSet(p);
    bool left=style==HidNpadStyleTag_NpadJoyLeft;
    if(!left && style!=HidNpadStyleTag_NpadJoyRight)return raw;
    static const u64 faces[2][4]={
        {HidNpadButton_X,HidNpadButton_A,HidNpadButton_Y,HidNpadButton_B},
        {HidNpadButton_Down,HidNpadButton_Left,HidNpadButton_Right,HidNpadButton_Up}};
    u64 b=0;
    if(raw&faces[left][0])b|=HidNpadButton_A;
    if(raw&faces[left][1])b|=HidNpadButton_B;
    if(raw&faces[left][2])b|=HidNpadButton_X;
    if(raw&faces[left][3])b|=HidNpadButton_Y;
    if(raw&HidNpadButton_AnySL)b|=HidNpadButton_L;
    if(raw&HidNpadButton_AnySR)b|=HidNpadButton_R|HidNpadButton_AnySR;
    if(raw&(HidNpadButton_Minus|HidNpadButton_Plus))b|=HidNpadButton_Plus;
    HidAnalogStickState stick=padGetStickPos(p,left?0:1);
    int x=left?-stick.y:stick.y,y=left?stick.x:-stick.x;
    if(x>12000)b|=HidNpadButton_Right;
    if(x<-12000)b|=HidNpadButton_Left;
    if(y>12000)b|=HidNpadButton_Up;
    if(y<-12000)b|=HidNpadButton_Down;
    return b;
}
static u64 blocked;
static u32 ds_buttons(u64 b){
    static const u64 mask[]={
        HidNpadButton_A,HidNpadButton_B,HidNpadButton_Minus,HidNpadButton_Plus,
        HidNpadButton_Right|HidNpadButton_StickLRight,HidNpadButton_Left|HidNpadButton_StickLLeft,
        HidNpadButton_Up|HidNpadButton_StickLUp,HidNpadButton_Down|HidNpadButton_StickLDown,
        HidNpadButton_R,HidNpadButton_L,HidNpadButton_X,HidNpadButton_Y};
    u32 keys=0;
    for(int i=0;i<12;i++)if(b&mask[i])keys|=1u<<i;
    return keys;
}
static bool controller_applet_available(void){
    // Match the MKDS workaround for HID resource exhaustion on 22.1.0.
    if(hosversionGet()!=MAKEHOSVERSION(22,1,0))return true;
    if(R_FAILED(pmdmntInitialize()))return false;
    u64 pid;
    Result rc=pmdmntGetProcessId(&pid,0x420000000007e51aULL);
    pmdmntExit();
    return rc==MAKERESULT(15,1);
}
static int home_pairing(int max){
    PartySelect previous=party_select;
    party_select=(PartySelect){.mode=PARTY_PAIRING,.count=max};
    int result=0;
    unsigned prev=ds_buttons(held_buttons(&pad));
    while(last_pixels){
        if(!appletMainLoop())longjmp(quit,1);
        int n=0;
        for(int i=0;i<max;i++){
            padUpdate(party_pads[i]);
            if(n==i && padIsNpadActive(party_pads[i],HidNpadIdType_No1+i))n++;
        }
        party_select.connected=n;
        unsigned now=ds_buttons(held_buttons(&pad)),down=now&~prev;
        prev=now;
        if(down&2)break;
        if(n>=2 && (down&1)){result=n;break;}
        audio_frame();
        display_frame(last_pixels);
    }
    party_select=previous;
    return result;
}
static int pair_local(int mode){
    HidLaControllerSupportArg arg;
    HidLaControllerSupportResultInfo info={0};
    hidLaCreateControllerSupportArg(&arg);
    int max=mode==PARTY_ADVENTURE?4:2;
    if(!controller_applet_available())return home_pairing(max);
    arg.hdr.player_count_min=2;
    arg.hdr.player_count_max=max;
    arg.hdr.enable_single_mode=false;
    Result rc=hidLaShowControllerSupport(&info,&arg);
    trace("Controller setup",rc);
    for(int i=0;i<4;i++)padUpdate(party_pads[i]);
    return R_SUCCEEDED(rc) && info.player_count>=2 && info.player_count<=max?info.player_count:0;
}
static u32 multiplayer(int mode,u32 *order,const uint16_t *faces){
    u32 result=0;
    menu=true;
    int count=pair_local(mode);
    if(count)party_open(mode,count,faces);
    unsigned prev[4]={0};
    bool sync=true,touched=true;
    while(count && last_pixels){
        if(!appletMainLoop())longjmp(quit,1);
        unsigned connected=0,down[4]={0};
        for(int i=0;i<count;i++){
            PadState *player=party_pads[i];
            padUpdate(player);
            if(padIsConnected(player))connected|=1u<<i;
            unsigned now=ds_buttons(held_buttons(player));
            if(!sync && (party_select.connected&(1u<<i)))down[i]=now&~prev[i];
            prev[i]=now;
        }
        HidTouchScreenState state;
        bool tap=hidGetTouchScreenStates(&state,1) && state.count;
        if(tap && !touched && !sync)party_touch(state.touches[0].x,state.touches[0].y,down);
        touched=tap;
        sync=false;
        // A remaining controller can recover pairing if P1 disconnects.
        if(!(connected&1))for(int i=1;i<count;i++)down[0]|=down[i]&1024;
        if(down[0]&1024){
            int n=pair_local(mode);
            if(n){count=n;party_open(mode,n,faces);}
            sync=true;
            continue;
        }
        int action=party_step(down,connected);
        audio_frame();
        display_frame(last_pixels);
        if(action<0)break;
        if(action>0){
            if(order)for(int i=0;i<4;i++)order[i]=party_select.who[i];
            result=mode==PARTY_ADVENTURE?count:party_select.who[0]+1;
            break;
        }
    }
    menu=false;
    party_select.mode=0;
    blocked=held_buttons(&pad);
    timing.last=0;
    return result;
}
static bool editor_resume,editor_request,editor_retry;
static unsigned editor_skip;
static unsigned checkpoint_x,checkpoint_y;

static void leave_editor_play(void){
    editor_playing=false;editor_resume=true;
    map_active=0;menu=course_active=wide_course=split_course=false;
    startup=0;editor_skip=600;blocked=held_buttons(&pad);
    if(last_pixels && !editor_retry){
        editor_open(true);
        display_frame(last_pixels);
    }
    longjmp(quit,2);
}
static u32 editor_run(void *data,void *terrain){
    editor_skip=0;
    HomeMenu title=home_menu;
    home_menu=(HomeMenu){0};
    if(editor_retry){
        editor_resume=false;editor_playing=true;editor_skip=180;
        return 1;
    }
    checkpoint_x=checkpoint_y=0;
    editor_open(editor_resume);
    editor_resume=editor_request=false;
    unsigned prev=ds_buttons(held_buttons(&pad)),repeat=0;
    bool touched=true;
    menu=true;
    int action=0;
    while(!action){
        if(!appletMainLoop())longjmp(quit,1);
        padUpdate(&pad);
        u64 b=held_buttons(&pad);
        unsigned held=ds_buttons(b)|((b&HidNpadButton_ZL)?4096:0)|((b&HidNpadButton_ZR)?8192:0);
        if(b&HidNpadButton_StickRLeft)held|=16384;
        if(b&HidNpadButton_StickRRight)held|=32768;
        if(b&HidNpadButton_StickR)held|=65536;
        if(b&HidNpadButton_StickL)held|=131072;
        unsigned down=held&~prev;
        if((held&240) && (prev&240)==(held&240)){
            if(++repeat>=16 && !(repeat%4))down|=held&240;
        }else repeat=0;
        prev=held;
        HidTouchScreenState state;
        int x=-1,y=-1;
        if(hidGetTouchScreenStates(&state,1) && state.count){
            x=state.touches[0].x;y=state.touches[0].y;
        }
        action=editor_step(down,held,x,y,!touched && x>=0,data,terrain);
        touched=x>=0;
        if(!action)display_frame(last_pixels);
    }
    editor_active=menu=false;
    blocked=held_buttons(&pad);timing.last=0;
    if(action>0)editor_skip=180;
    else home_menu=title;
    return action>0?action:0;
}
static unsigned reserve_touch;
static bool reserve_button(u64 buttons){
    static const u64 item_keys[]={HidNpadButton_ZR,HidNpadButton_StickR,HidNpadButton_StickL};
    return (buttons&(item_keys[option[ITEM]]|HidNpadButton_AnySR))!=0;
}
static u32 input(u32 *touch){
    reserve_touch=0;
    padUpdate(&pad);
    u64 b=held_buttons(&pad);
    if((b&HidNpadButton_Plus)&&(b&HidNpadButton_Minus))longjmp(quit,1);
    if(editor_playing && course_active)editor_retry=false;
    if(editor_playing && (padGetButtonsDown(&pad)&HidNpadButton_Minus))leave_editor_play();
    blocked&=b;
    b&=~blocked;
    if(versus_mode<2 && last_pixels && (padGetButtonsDown(&pad)&HidNpadButton_ZL)){
        menu=true;
        option[MOD]=newer_active;
        mod_status=NULL;
        while(menu){
            display_frame(last_pixels);
            if(!appletMainLoop())longjmp(quit,1);
            padUpdate(&pad);
            u64 down=padGetButtonsDown(&pad);
            if(hud_editing || (selection==EDIT_HUD && (down&HidNpadButton_A))){
                HidTouchScreenState state;
                bool tap=hidGetTouchScreenStates(&state,1) && state.count;
                u32 pressed=ds_buttons(down);
                if(down&HidNpadButton_ZL)pressed|=4096;
                if(down&HidNpadButton_ZR)pressed|=8192;
                hud_edit(pressed,ds_buttons(held_buttons(&pad)),
                    tap?(int)state.touches[0].x:-1,tap?(int)state.touches[0].y:-1,
                    (video_snapshot()->party_lives>>24)&7);
                continue;
            }
            if(down&(HidNpadButton_B|HidNpadButton_ZL)){
                menu=false;
                blocked=padGetButtons(&pad);
                if(!settings_save())trace("settings save failed",0);
                apply_volume();
                timing.last=0;
                *touch=0;
                return 0;
            }
            if(selection==MOD && (down&HidNpadButton_A)){
                if(editor_playing){mod_status="Return to the editor with Minus first.";continue;}
                if(option[MOD]==newer_active){mod_status="Already active. Use Left / Right to switch.";continue;}
                mod_status="Loading...";
                display_frame(last_pixels);
                mod_status=switch_mod();
                if(mod_status)continue;
                home_menu=(HomeMenu){0};
                editor_request=editor_resume=false;
                end_match();
                map_active=0;
                menu=course_active=wide_course=split_course=false;
                blocked=held_buttons(&pad);
                startup=0;
                last_pixels=NULL;
                settings_save();
                apply_volume();
                longjmp(quit,2);
            }
            if(down&HidNpadButton_L)settings_page(-1);
            if(down&HidNpadButton_R)settings_page(1);
            if(down&(HidNpadButton_Up|HidNpadButton_StickLUp))settings_move(-1);
            if(down&(HidNpadButton_Down|HidNpadButton_StickLDown))settings_move(1);
            if(down&(HidNpadButton_Left|HidNpadButton_StickLLeft))settings_change(-1);
            if(down&(HidNpadButton_Right|HidNpadButton_StickLRight|HidNpadButton_A))settings_change(1);
        }
    }
    if(!(course_active&&option[ITEM]==1) && (padGetButtonsDown(&pad)&HidNpadButton_StickR))option[LAYOUT]=(option[LAYOUT]+1)%5;
    u32 keys=ds_buttons(b);
    if(versus_mode==1 && course_active){
        padUpdate(&second);
        keys|=ds_buttons(held_buttons(&second))<<20;
    }
    *touch=0;
    HidTouchScreenState state;
    bool touched=hidGetTouchScreenStates(&state,1) && state.count;
    static bool home_touch;
    if(!touched)home_touch=false;
    if(home_menu.step){
        int row=touched && !home_touch?home_hit(state.touches[0].x,state.touches[0].y):-1;
        home_touch=touched;
        if(home_menu.step==2){
            if(home_menu.row<0 && (keys&0xf0))home_menu.row=0;
            if(row==4 || (keys&1024) || (home_menu.row==4 && (keys&1))){
                editor_request=true;
                return 0;
            }
            // Centers from UI_O_menu_title_d.bnbl. Let TitleMenu process
            // the tap with the same sound and transition as a pad press.
            if(row>=0)*touch=65536|(144<<8)|(56+38*row);
        }
        return keys;
    }
    if(touched && !home_touch){
        int x=state.touches[0].x,y=state.touches[0].y;
        Screen r=screen_bounds(1);
        x-=r.x;
        y-=r.y;
        if(x>=0&&x<r.w&&y>=0&&y<r.h)*touch=65536|((x*256/r.w)<<8)|(y*192/r.h);
    }
    if(course_active){
        unsigned count=(video_snapshot()->party_lives>>24)&7;
        if(reserve_button(b))reserve_touch=1;
        if(fullscreen_course() && hidGetTouchScreenStates(&state,1)&&state.count){
            int x=state.touches[0].x,y=state.touches[0].y;
            reserve_touch|=hud_touch(x,y,count);
        }else if((*touch&65536) && ((*touch>>8)&255)>=184 && (*touch&255)>=120)reserve_touch|=1;
        if(!count && reserve_button(b)) *touch=65536|(216<<8)|152;
        if(!count && fullscreen_course() && reserve_touch)*touch=65536|(216<<8)|152;
    }else if(b&HidNpadButton_ZR)*touch=65536|(128<<8)|96;
    return keys;
}
static void present_game(void){
    const u64 period=armGetSystemTickFreq()/60;
    u64 now=armGetSystemTick();
    static u64 start;
    static unsigned shown;
    u64 delta=now-timing.last;
    if(!timing.last || delta>period*6){
        // Exclude mode changes and time spent in the HOME menu.
        timing=(typeof(timing)){0};
        delta=period;
        start=now;
        shown=0;
    }
    timing.last=now;
    timing.elapsed+=delta;
    timing.ticks++;
    u64 due=timing.late+delta;
    timing.late=due>period ? due-period : 0;
    if(timing.late>2*period)timing.late=2*period;
    // Keep input, sound and the game clock running if a display deadline
    // was missed. Always render capture frames and at least every other tick.
    if(versus_mode!=1 && option[SKIP] && timing.late>=period && !timing.skipped && !(IO32(0x64)>>31)){
        gx3d_vblank();
        timing.skipped=true;
    }else{
        timing.skipped=false;
        const void *pixels=video_frame();
        if(!pixels){strcpy(error,"Scene exceeds texture budget.");longjmp(quit,1);}
        timing.gpu+=gpu_frame;
        u64 drawn=armGetSystemTick();
        last_pixels=pixels;
        display_frame(pixels);
        shown++;
        u64 elapsed=armGetSystemTick()-start;
        if(elapsed>=armGetSystemTickFreq()){
            fps=(shown*armGetSystemTickFreq()+elapsed/2)/elapsed;
            start+=elapsed;
            shown=0;
        }
        timing.render+=drawn-now;
        timing.present+=armGetSystemTick()-drawn;
        timing.shown++;
    }
    if(timing.ticks==300){
        if(logfile){
            u64 freq=armGetSystemTickFreq();
            fprintf(logfile,"%u  ticks/s %u  fps %u  render_us %u  present_us %u  gpu_frames %u\n",frames,
                (unsigned)((timing.ticks*freq+timing.elapsed/2)/timing.elapsed),
                (unsigned)((timing.shown*freq+timing.elapsed/2)/timing.elapsed),
                (unsigned)(armTicksToNs(timing.render)/1000/timing.shown),
                (unsigned)(armTicksToNs(timing.present)/1000/timing.shown),timing.gpu);
            fflush(logfile);
        }
        timing.elapsed=timing.render=timing.present=timing.ticks=timing.shown=timing.gpu=0;
    }
}

static u32 service(u32 event,u32 a,u32 b,u32 c){
    void *p=(void*)(uintptr_t)a;
    switch(event){
    case 16:
        if(newer_active || versus_mode)a=0;
        home_update(a);
        if(home_menu.step==2 && (editor_request || editor_resume) && last_pixels)
            return editor_run((void*)(uintptr_t)b,(void*)(uintptr_t)c);
        if(home_menu.step!=2)editor_request=false;
        return 0;
    case 17:editor_retry=a && checkpoint_y;leave_editor_play();return 0;
    case 18:{
        void *data=(void*)(uintptr_t)b;
        int ok=editor_area(a,data,(void*)(uintptr_t)c);
        if(ok && !a && editor_retry)level_checkpoint(data,checkpoint_x,checkpoint_y);
        return ok;
    }
    case 19:checkpoint_x=a;checkpoint_y=b;return 0;
    case 13:return multiplayer(PARTY_ADVENTURE,p,(const uint16_t*)(uintptr_t)b);
    case 15:
        ((u32*)p)[0]=(reserve_touch&1)?4096:0;
        for(unsigned i=1;i<b && i<4;i++){
            padUpdate(party_pads[i]);
            u64 buttons=held_buttons(party_pads[i]);
            ((u32*)p)[i]=ds_buttons(buttons);
            if(reserve_button(buttons) || (reserve_touch&(1u<<i)))((u32*)p)[i]|=4096;
        }
        return 0;
    case 0:
        snprintf(error,sizeof error,"Game stopped at %08x on frame %u.",a,frames);
        trace("halt",a);longjmp(quit,1);
    case 1:
        if(!appletMainLoop())longjmp(quit,1);
        course_active=b!=0;
        memcpy((uint32_t*)(uintptr_t)c+13,cheat_bits,sizeof cheat_bits);
        ((uint32_t*)(uintptr_t)c)[15]=option[AUTO_SAVE]|(option[SKIP_INTRO]<<1)|
            (!option[PARTY_ZOOM]<<2)|(!option[PARTY_CONTACT]<<3);
        video_lines(b,(const uint32_t*)(uintptr_t)c);
        map_active=video_snapshot()->map;
        frames++;
        if(frames==1||frames==2||frames==10||frames==60||frames==180||!(frames%600))
            trace("frame",IO32(0));
        // Rebuild game state without presenting the boot sequence between tests.
        // Keep audio clocks and display captures advancing until the next scene.
        if(editor_skip && (editor_resume || (editor_playing && !course_active))){
            static s16 silent[SAMPLES*2];
            editor_skip--;
            *(u32*)p=0;
            sound_mix(silent,SAMPLES,48000);
            if(IO32(0x64)>>31)video_frame();else gx3d_vblank();
            return 0;
        }
        editor_skip=0;
        u32 keys=input(p);
        if(versus_mode>=2){
            *(u32*)p=0;
            if(!versus_frame(versus_mode==3,&keys)){
                trace("LAN disconnected",frames);
                end_match();
                startup=0;
                longjmp(quit,2);
            }
        }
        audio_frame();
        split_course=versus_mode==1 && course_active && !(IO32(0x64)>>31);
        wide_title=home_menu.step && !course_active && !(IO32(0x64)>>31);
        wide_course=(fullscreen_course() || fullscreen_map() || split_course) && !(IO32(0x64)>>31);
        present_game();
        if(frames==1)trace("presented first frame",gpu_frame);
        if(versus_mode==1 && course_active)split_eye^=1;
        else split_eye=0;
        return keys | (wide_course<<16) | (split_eye<<17);
    case 10:return multiplayer(PARTY_VERSUS,NULL,p);
    case 12:split_marker=a<SPLIT_WIDTH && b<192?a|(b<<16):0;break;
    case 9:{
        if(c){end_match();return -1;}
        if(!a){versus_mode=1;return 1;}
        if(newer_active)return -1;
        if(!sockets){
            if(R_FAILED(socketInitializeDefault()))return -1;
            sockets=true;
        }
        int result=versus_search(b);
        if(result<0)end_match();
        if(result>0)versus_mode=2+b;
        return result;
    }
    case 2:trace(p,b);break;
    case 3:
        if(editor_playing || editor_resume)return 1;
        if(!write_save(p,b)){
            strcpy(error,"Save failed. Check space on the SD card.");longjmp(quit,1);
        }
        trace("saved",b);return 1;
    case 4:video_command(a,b);break;
    case 5:for(u32 i=0;i<b/4;i++)gx3d_fifo_write(((u32*)p)[i]);break;
    case 6:{
        FILE *f=fopen(SAVE_FILE(".sav"),"rb");
        if(!f&&errno==ENOENT)f=fopen(SAVE_FILE(".bak"),"rb");
        if(!f&&errno==ENOENT)return startup;
        bool ok=f&&fread(p,1,b,f)==b&&fgetc(f)==EOF&&!ferror(f);
        if(f)fclose(f);
        if(!ok){strcpy(error,"Cannot read save. Expected 8192 bytes.");longjmp(quit,1);}
        return startup;
    }
    case 7:sound_commands(a);break;
    case 8:
        trace("switch mode",a);
        startup=a;
        longjmp(quit,2);
    }
    return 0;
}
// The original game reboots between the two independent main loops. Restore
// the native data image from the NRO on the host stack. Keep SD and ROM intact.
static void restart_game(void){
    sound_reset();
    timing.last=0;
    uintptr_t data=game_image[1];
    size_t text=data-0x90000000;
    size_t len=(uintptr_t)game_end-(uintptr_t)game_image-text;
    memcpy((void*)data,(const u8*)game_image+text,len);
    memset((void*)(data+len),0,game_image[2]-data-len);
    for(int i=0;i<count;i++){
        uintptr_t addr=regions[i].address;
        if(addr<0x90000000 || addr==0x93800000)memset((void*)addr,0,regions[i].size);
    }
}

int main(int argc,char **argv){
    char path[1024]="sdmc:/switch/NSMBDS_NX";
    if(argc&&argv[0]&&strrchr(argv[0],'/')&&strlen(argv[0])<sizeof path){
        strcpy(path,argv[0]);
        *strrchr(path,'/')=0;
    }
    padConfigureInput(4,HidNpadStyleSet_NpadStandard);
    hidSetNpadJoyHoldType(HidNpadJoyHoldType_Horizontal);
    padInitializeDefault(&pad);
    padInitialize(&second,HidNpadIdType_No2);
    padInitialize(&third,HidNpadIdType_No3);
    padInitialize(&fourth,HidNpadIdType_No4);
    hidInitializeTouchScreen();
    if(chdir(path)!=0)strcpy(error,"Could not open the NRO folder.");
    else {
        logfile=fopen("NSMBDS_NX.log","w");
        if(load()){
            settings_load();
            settings_open();
            apply_volume();
            display_open();
            if(!gpu_enabled)strcpy(error,"Could not initialize deko3d shaders.");
            audio_open();
            // Avoid blocking on renderer worker events from the game's
            // mapped stack. The graphics queue still draws the scene.
            trace("single-thread submission",0);
            if(!error[0])switch(setjmp(quit)){
            case 2:
                restart_game();
                // fall through
            case 0:
                *(uintptr_t*)(uintptr_t)game_image[1]=(uintptr_t)service;
                gx3d_init();
                enter_game(game_image[0]);
            }
            end_match();
            audio_close();
            display_close();
            settings_close();
        }
    }
    while(count){
        --count;
        if(R_SUCCEEDED(svcUnmapProcessCodeMemory(envGetOwnProcessHandle(),regions[count].address,
                       (uintptr_t)regions[count].backing,regions[count].size)))free(regions[count].backing);
    }
    if(error[0]){
        trace(error,0);
        consoleInit(NULL);
        printf("\n  NSMBDS_NX   /   1.0.0\n\n  %s\n\n  Press + to exit.\n",error);
        while(appletMainLoop()){padUpdate(&pad);if(padGetButtonsDown(&pad)&HidNpadButton_Plus)break;consoleUpdate(NULL);}
        consoleExit(NULL);
    }
    if(logfile)fclose(logfile);
    return 0;
}
