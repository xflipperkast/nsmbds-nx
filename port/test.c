#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include "port.h"
#include "gx.h"
#include "sound.h"
#include "batch.h"
#include "tex.h"
extern void game_start(void);
extern void video_command(uint32_t,uint32_t);
extern uint32_t *video_frame(void);
static unsigned frames,limit=600;
static unsigned audible, peak, commands, signal_frames;
static int save_fd, mini, pause_test, item_test;
static unsigned startup;
static char **args;
int Abs(int n){return abs(n);}
unsigned host(unsigned event,unsigned a,unsigned b,unsigned c){
    if(event==0){fprintf(stderr,"halt at %08x frame %u\n",a,frames);abort();}
    if(event==2)fprintf(stderr,"%s %08x\n",(char*)a,b);
    if(event==3){
        if(pwrite(save_fd,(const void*)a,b,0)!=(ssize_t)b)_Exit(5);
        return 1;
    }
    if(event==6){
        if(startup && pread(save_fd,(void*)a,b,0)!=(ssize_t)b)_Exit(5);
        return startup;
    }
    if(event==8){
        if(!mini || startup || a!=0x10101)_Exit(6);
        // Start with fresh game globals and carry only the in-memory save.
        char fd[16];
        snprintf(fd,sizeof fd,"%d",save_fd);
        execl("/proc/self/exe",args[0],args[1],args[2],"mini",fd,(char*)NULL);
        _Exit(7);
    }
    if(event==4)video_command(a,b);
    if(event==5)for(unsigned i=0;i<b/4;i++)gx3d_fifo_write(((unsigned*)a)[i]);
    if(event==7){sound_commands(a);commands++;}
    if(event==1){
        wide_course=b && gpu_enabled && getenv("NSMB_WIDE_TEST");
        video_lines(b,(const uint32_t*)c);
        int16_t pcm[1600];
        sound_mix(pcm,800,48000);
        unsigned max=0;
        for(unsigned i=0;i<1600;i++)if(abs(pcm[i])>max)max=abs(pcm[i]);
        if(pause_test && frames>=3510 && frames<3630 && max){
            fprintf(stderr,"unexpected paused audio at %u, peak %u\n",frames,max);
            _Exit(9);
        }
        if(max>peak)peak=max;
        if(max>0)audible++;
        if(max>128)signal_frames++;
        if(++frames%60==0 || frames==1 || frames==limit){
            if(pause_test && frames==3720 && !audible)_Exit(10);
            fprintf(stderr,"audio %u lists, %u active frames, peak %u\n",commands,audible,peak);
            audible=peak=0;
            // Check sustained output during both the menus and World 1-1.
            if(frames%600==0){
                if((frames==600 || frames==3600) && signal_frames<60){
                    fprintf(stderr,"audio missing at frame %u\n",frames);
                    _Exit(4);
                }
                signal_frames=0;
            }
            unsigned *pixels=video_frame();
            if(gpu_enabled && ((!mini && (frames==240 || frames==2340 || frames==3420)) ||
                               (mini && startup && frames==1200)) && !gpu_frame)_Exit(10);
            if(gpu_frame){
                if(wide_course && batch.top && batch.width!=342)_Exit(13);
                if(batch.count<9 || batch.count%3 || batch.opaque>batch.count ||
                   batch.used>MAX_TEXELS || batch.count>GX_MAX_POLYGONS*6+9)_Exit(11);
                for(unsigned i=9;i<batch.count;i++){
                    GpuVertex *v=batch.vertices+i;
                    if(v->format && v->offset+TEX_WIDTH(v->format)*TEX_HEIGHT(v->format)>batch.used)_Exit(12);
                }
                fprintf(stderr,"GPU batch %u triangles, %u texels\n",(batch.count-9)/3,batch.used-3*PIXELS);
            }
            char name[64];sprintf(name,"%sframe%u.rgba",mini?(startup?"mini-":"menu-"):"",frames);
            if(!gpu_enabled){FILE*f=fopen(name,"wb");fwrite(pixels,4,256*384,f);fclose(f);}
            const Gx3dFrame*g=gx3d_displayed();
            fprintf(stderr,"frame %u %08x %08x GX %x %u %08x %08x\n",frames,IO32(0),IO32(0x1000),g->disp3dcnt,g->polygon_count,g->polygons[0].teximage,IO32(0x240));
        }else gx3d_vblank();
        if(frames>=limit){
            if(mini && (!startup || !(IO32(0)&8) || !gx3d_displayed()->polygon_count))_Exit(8);
            video_close();
            _Exit(0);
        }
        if(mini){
            if(!startup){
                if(frames==210 || frames==252)return 128;
                return frames>=300 && frames<304;
            }
            // Tap 1 Player, then the first action game and its start button.
            unsigned touch=0;
            if(frames==180 || frames==181)touch=0x10000 | 124<<8 | 140;
            if(frames==420 || frames==421 || frames==540 || frames==541)touch=0x10000 | 108<<8 | 72;
            *(unsigned*)a=touch;
            return 0;
        }
        if(item_test && frames>3000){
            // Fixture for the in-memory save only. Check both the item
            // being present and the game's own consumption after a tap.
            extern void SetSlotStoredPower(int,int);
            extern int GetSlotStoredPower(int);
            if(frames==3050)SetSlotStoredPower(0,1);
            if(frames==3200 && GetSlotStoredPower(0)!=1)_Exit(14);
            *(unsigned*)a=(frames==3200||frames==3201)?(65536|216<<8|152):0;
            if(frames==3260 && GetSlotStoredPower(0)!=0)_Exit(15);
            return 0;
        }
        if(frames>2340 && frames<2440)return 16;
        if(pause_test){
            if(frames==3450 || frames==3630)return 8;
            if(frames>3450 && frames<3650)return 0;
        }
        if(frames>3300)return 16|((frames%60<25)?1:0);
        if(frames>=180 && frames%60<4)return 1;
    }
    return 0;
}
int main(int argc,char**argv){
    if(argc<2)return 1;
    if(argc>2)limit=atoi(argv[2]);
    args=argv;
    mini=argc>3 && !strcmp(argv[3],"mini");
    pause_test=argc>3 && !strcmp(argv[3],"pause");
    item_test=argc>3 && !strcmp(argv[3],"item");
    startup=mini && argc>4 ? 0x10101 : 0;
    save_fd=startup?atoi(argv[4]):memfd_create("nsmb-test",0);
    if(save_fd<0)return 5;
    void*base=(void*)0x82000000u;
    if(mmap(base,0x18000000,3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)!=base)return 2;
    FILE*f=fopen(argv[1],"rb");
    if(!f || fread((void*)0x98000000u,1,33554432,f)!=33554432)return 3;
    fclose(f);
    gx3d_init();
    gpu_enabled=getenv("NSMB_BATCH_TEST")!=NULL;
    if(!getenv("NSMB_SERIAL"))fprintf(stderr,"render workers %d\n",video_open());
    game_start();
}
