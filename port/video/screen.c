#include "port.h"
#include "gpu2d.h"
#include "batch.h"
#include <string.h>
#ifndef __SWITCH__
#include <pthread.h>
#include <semaphore.h>
typedef pthread_t Thread;
typedef sem_t Signal;
static void wake(Signal *s){sem_post(s);}
static void wait_signal(Signal *s){while(sem_wait(s)){}}
#endif
int g_present_prof;
const uint32_t g_vram_bank_offset[9]={0,0x20000,0x40000,0x60000,0x80000,0x90000,0x94000,0x98000,0xa0000};
const uint32_t g_vram_bank_size[9]={0x20000,0x20000,0x20000,0x20000,0x10000,0x4000,0x4000,0x8000,0x4000};
uint8_t *g_vram_banks=(uint8_t*)0x86800000u;
static FrameSnapshot frame;
static bool in_course;
const uint16_t *split_tiles;
void video_lines(unsigned course,const uint32_t *scroll){
    in_course=course!=0;
    frame.map=scroll[11];
    frame.border=course?scroll[12]:0;
    frame.newer_mode=scroll[8];
    frame.newer_panels=(const uint16_t*)(uintptr_t)scroll[9];
    split_tiles=course?(const uint16_t*)(uintptr_t)scroll[2]:NULL;
    if(course && scroll[3])memcpy(frame.sprite_x,(const void*)(uintptr_t)scroll[3],sizeof frame.sprite_x);
    else memset(frame.sprite_x,0,sizeof frame.sprite_x);
    bool level=course || frame.newer_mode==13;
    frame.scroll1=level && scroll[0];
    frame.scroll3=level && scroll[1];
    frame.castle_bg=level && scroll[4];
    frame.giant=course && scroll[10];
    frame.party_lives=course?scroll[5]:0;
    if(course && scroll[6]){
        memcpy(frame.life_tiles,(void*)(uintptr_t)scroll[6],sizeof frame.life_tiles);
        frame.party_icons=scroll[7];
    }
    if(frame.scroll1)memcpy(frame.line1,(void*)(uintptr_t)scroll[0],sizeof frame.line1);
    if(frame.scroll3)memcpy(frame.line3,(void*)(uintptr_t)scroll[1],sizeof frame.line3);
}
const FrameSnapshot *video_snapshot(void){return &frame;}
#ifndef __SWITCH__
static uint32_t layer[256*192],screens[2][256*192];
// Each worker owns a disjoint range of scanlines on both displays. The game,
// texture decoder and display upload run outside this parallel section.
typedef struct {
    Thread thread;
    Signal start, done;
    int first, end;
    bool stop;
} Worker;
static Worker workers[2];
static int active;
static void draw_rows(int first,int end){
    if(gpu_frame){
        gpu2d_split_rows(&frame,batch.pixels,first,end);
        return;
    }
    soft3d_render_rows(gx3d_displayed(),layer,first,end);
    gpu2d_render_rows(&frame,layer,screens[0],screens[1],first,end);
}
static void render_worker(void *arg){
    Worker *w=arg;
    for(;;){
        wait_signal(&w->start);
        if(w->stop)return;
        draw_rows(w->first,w->end);
        wake(&w->done);
    }
}
static void *test_worker(void *arg){render_worker(arg);return NULL;}
int video_open(void){
    for(int i=0;i<3 && active<2;i++){
        Worker *w=&workers[active];
        w->stop=false;
        if(sem_init(&w->start,0,0))break;
        if(sem_init(&w->done,0,0)){sem_destroy(&w->start);break;}
        if(pthread_create(&w->thread,NULL,test_worker,w)){
            sem_destroy(&w->start);sem_destroy(&w->done);break;
        }
        active++;
    }
    int height=192/(active+1);
    for(int i=0;i<active;i++){
        workers[i].first=(i+1)*height;
        workers[i].end=(i+2)*height;
    }
    return active;
}
void video_close(void){
    while(active){
        Worker *w=&workers[--active];
        w->stop=true;
        wake(&w->start);
        pthread_join(w->thread,NULL);
        sem_destroy(&w->start);sem_destroy(&w->done);
    }
}
#endif
void video_command(uint32_t addr,uint32_t v){
    if(addr==0x84000400)gx3d_fifo_write(v);
    else gx3d_port_write(addr,v);
}
uint32_t *video_frame(void){
    gx3d_vblank();
    memcpy(frame.io,(void*)0x84000000,sizeof frame.io);
    // Some pipes move gameplay to the lower DS screen. Keep engine A visible
    // in widescreen without changing the game's own screen and input routing.
    if(in_course && wide_course && !split_course && !(frame.io[0x67]&128))
        frame.io[0x305]|=0x80;
    memcpy(frame.palette,(void*)0x85000000,sizeof frame.palette);
    memcpy(frame.oam,(void*)0x87000000,sizeof frame.oam);
    memcpy(frame.vramcnt,frame.io+0x240,10);
    if(frame.newer_mode && (frame.io[0x1003]&128) && frame.vramcnt[3]==0x84)
        frame.vramcnt[9]=0x83;
    if(frame.newer_mode==13)frame.io[1]&=~16;
    memcpy(frame.vram,g_vram_banks,sizeof frame.vram);
    static Gx3dFrame empty;
    bool cap=(frame.io[0x67]&128)!=0;
    // Newer's Star Coin sheets cover both screens completely. The paused
    // map still submits geometry, now without the widescreen map scale cap.
    bool coins=frame.newer_mode==9 && !cap;
#ifdef __SWITCH__
    gpu_frame=!coins && ((IO32(0)&0x30188)==0x10108 || (cap&&(frame.io[0x67]&1))) && gx3d_displayed()->polygon_count;
    const Gx3dFrame *geometry=gpu_frame?gx3d_displayed():&empty;
#else
    const Gx3dFrame *geometry=coins?&empty:gx3d_displayed();
    gpu_frame=gpu_enabled && (IO32(0)&0x30188)==0x10108 && !cap && geometry->polygon_count;
#endif
    prepare_textures(geometry,&frame);
#ifdef __SWITCH__
    if(!batch_prepare(geometry,gpu2d_engine_a_on_top(&frame),cap?0:IO16(0x6c)))return NULL;
    return batch.pixels;
#else
    if((coins || gpu_frame) && !batch_prepare(geometry,gpu2d_engine_a_on_top(&frame),IO16(0x6c)))
        gpu_frame=false;
    // Display capture writes a whole VRAM bank and finishes only once.
    int n=(frame.io[0x67]&0x80) || g_present_prof ? 0 : active;
    if(!coins){
        for(int i=0;i<n;i++)wake(&workers[i].start);
        draw_rows(0,192/(n+1));
        for(int i=0;i<n;i++)wait_signal(&workers[i].done);
    }
    if(!gpu_frame && frame.newer_mode>1){
        for(int i=0;i<256*192*2;i++){
            unsigned c=frame.newer_panels[i];
            if(c&32768){
                unsigned rgb=(c&31)|((c&992)<<3)|((c&31744)<<6);
                uint32_t *dst=&screens[i/(256*192)][i%(256*192)];
                unsigned ink=0xff000000|(rgb<<3)|((rgb>>2)&0x070707);
                bool alpha=frame.newer_mode==13 || frame.newer_mode==15;
                unsigned a=alpha && i<49152?frame.newer_panels[98304+i]:31;
                if(a==31)*dst=ink;
                else{
                    unsigned out=0xff000000;
                    for(int s=0;s<24;s+=8)out|=((((ink>>s)&255)*a+((*dst>>s)&255)*(31-a))/31)<<s;
                    *dst=out;
                }
            }
        }
    }
    return screens[0];
#endif
}
