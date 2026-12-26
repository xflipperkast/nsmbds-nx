#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include "port.h"
#include "gx.h"
#include "sound.h"
extern void game_start(void);
extern void video_command(uint32_t,uint32_t);
extern uint32_t *video_frame(void);
static unsigned frames,limit=600;
static unsigned audible, peak, commands, signal_frames;
static int save_fd, mini;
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
        int16_t pcm[1600];
        sound_mix(pcm,800,48000);
        unsigned max=0;
        for(unsigned i=0;i<1600;i++)if(abs(pcm[i])>max)max=abs(pcm[i]);
        if(max>peak)peak=max;
        if(max>0)audible++;
        if(max>128)signal_frames++;
        if(++frames%60==0 || frames==1 || frames==limit){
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
            char name[64];sprintf(name,"%sframe%u.rgba",mini?(startup?"mini-":"menu-"):"",frames);
            FILE*f=fopen(name,"wb");fwrite(pixels,4,256*384,f);fclose(f);
            const Gx3dFrame*g=gx3d_displayed();
            fprintf(stderr,"frame %u %08x %08x GX %x %u %08x %08x\n",frames,IO32(0),IO32(0x1000),g->disp3dcnt,g->polygon_count,g->polygons[0].teximage,IO32(0x240));
        }else gx3d_vblank();
        if(frames>=limit){
            if(mini && (!startup || !(IO32(0)&8) || !gx3d_displayed()->polygon_count))_Exit(8);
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
        if(frames>2340 && frames<2440)return 16;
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
    startup=mini && argc>4 ? 0x10101 : 0;
    save_fd=startup?atoi(argv[4]):memfd_create("nsmb-test",0);
    if(save_fd<0)return 5;
    void*base=(void*)0x82000000u;
    if(mmap(base,0x18000000,3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)!=base)return 2;
    FILE*f=fopen(argv[1],"rb");
    if(!f || fread((void*)0x98000000u,1,33554432,f)!=33554432)return 3;
    fclose(f);
    gx3d_init();
    game_start();
}
