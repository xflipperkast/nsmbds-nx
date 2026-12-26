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
#include "gpu2d.h"
#include "layers.h"
#include "tex.h"
extern void game_start(void);
extern void video_command(uint32_t,uint32_t);
extern uint32_t *video_frame(void);
static unsigned frames,limit=600;
static unsigned audible, peak, commands, signal_frames;
#include "versus.h"
static int save_fd, mini, pause_test, item_test,vs_test;
static unsigned paired,course_frames,last_course_tick,visible_ticks,hidden_ticks,rounds;
static unsigned startup,arena;
static unsigned sprite_edges;
static char **args;
static void check_castle_background(const FrameSnapshot *f){
    // Sample World 1-1 at the old swap boundary. The left 43 pixels still
    // belong to the castle map, while the right 43 already repeat the hills.
    static FrameSnapshot probe;
    static uint32_t start[342*192],middle[342*192],repeat[342*192];
    if(!f->castle_bg || f->scroll3)_Exit(35);
    probe=*f;
    for(unsigned i=0;i<3;i++){
        uint32_t x=i*256u<<8;
        memcpy(probe.io+0x38,&x,sizeof x);
        gpu2d_render_part(&probe,true,8,i==0?start:i==1?middle:repeat,NULL,43);
    }
    unsigned differences=0;
    for(int y=0;y<192;y++){
        int row=y*342;
        for(int x=0;x<86;x++)
            if(middle[row+x]!=start[row+256+x] || middle[row+256+x]!=repeat[row+x])_Exit(36);
        for(int x=43;x<299;x++){
            if(middle[row+x]!=repeat[row+x])_Exit(37);
            differences+=start[row+x]!=repeat[row+x];
        }
    }
    if(!differences)_Exit(38);
}
static void check_wide_sprites(void){
    // Check the actual GPU input, including priority order, signed X and
    // the foreground scissor. A packed DS X alone wraps at column 256.
    static uint32_t upload[LAYER_BYTES/4];
    LayerBounds bounds;
    const FrameSnapshot *f=video_snapshot();
    int margin=(batch.width-256)/2;
    upload_layers(f,upload,&bounds);
    if(!vs_test && !mini && frames==2820){
        if(!upload[0x2614/4])_Exit(35);
        check_castle_background(f);
    }
    for(int i=0;i<128;i++){
        const uint16_t *oam=(const uint16_t*)f->oam+4*i;
        int x=f->sprite_x[i], y=oam[0]&255;
        if((oam[0]&768)==512 || y<32 || y>=192 || (x>=-16 && x<256))continue;
        uint32_t info=upload[0x6600/4+i];
        int width=(info&255)*((oam[0]&768)==768?2:1);
        if((int16_t)(info>>16)!=x || (x&511)!=(oam[1]&511) || !width)_Exit(31);
        int l=x+margin,r=l+width;
        if(l<0)l=0;
        if(r>(int)batch.width)r=batch.width;
        if(l>=r || (int)bounds.left[y/16]>l || (int)bounds.right[y/16]<r)_Exit(32);
        sprite_edges|=x<0?1:2;
    }
}
int Abs(int n){return abs(n);}
unsigned host(unsigned event,unsigned a,unsigned b,unsigned c){
    if(event==10)return 1;
    if(event==9){
        if(c || !vs_test || a!=(vs_test!=1) || b!=(vs_test==3))_Exit(20);
        int result=a?versus_search(b):1;
        if(result<0)_Exit(21);
        if(result)paired=frames;
        return result;
    }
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
        split_course=b && vs_test==1 && gpu_enabled;
        wide_course=split_course || (b && gpu_enabled && getenv("NSMB_WIDE_TEST"));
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
            if(gpu_enabled && ((!mini && !vs_test && (frames==240 || frames==2340 || frames==3420)) ||
                               (mini && startup && frames==1200)) && !gpu_frame)_Exit(10);
            if(gpu_frame){
                if(wide_course && batch.top && batch.width!=(split_course?SPLIT_WIDTH:342))_Exit(13);
                if(wide_course && batch.top)check_wide_sprites();
                if(batch.count<9 || batch.count%3 || batch.opaque>batch.count ||
                   batch.used>MAX_TEXELS || batch.count>GX_MAX_POLYGONS*6+9)_Exit(11);
                for(unsigned i=9;i<batch.count;i++){
                    GpuVertex *v=batch.vertices+i;
                    if(v->format && v->offset+TEX_WIDTH(v->format)*TEX_HEIGHT(v->format)>batch.used)_Exit(12);
                }
                fprintf(stderr,"GPU batch %u triangles, %u texels\n",(batch.count-9)/3,batch.used-3*PIXELS);
            }
            char name[64];sprintf(name,"%sframe%u.rgba",mini?(startup?"mini-":"menu-"):"",frames);
            if(!gpu_enabled && !vs_test){FILE*f=fopen(name,"wb");fwrite(pixels,4,256*384,f);fclose(f);}
            const Gx3dFrame*g=gx3d_displayed();
            fprintf(stderr,"frame %u %08x %08x GX %x %u %08x %08x\n",frames,IO32(0),IO32(0x1000),g->disp3dcnt,g->polygon_count,g->polygons[0].teximage,IO32(0x240));
        }else gx3d_vblank();
        if(vs_test){
            if(frames>=limit)_Exit(22);
            if(!paired){
                if(frames==210 || (vs_test>1 && frames==510) || (vs_test==3 && frames==630))return 128;
                return frames>=300 && frames!=420 && frames%120==60;
            }
            unsigned t=frames-paired;
            if(t==150 && vs_test!=3){
                // The host's rules menu needs BG1 plus both halves of
                // the original OK label in the lower display's OAM.
                const uint16_t *sub=(const uint16_t*)0x87000400;
                unsigned halves=0;
                for(int i=0;i<128;i++,sub+=4){
                    if((sub[0]&768)==512 || (sub[0]&255)<150 || (sub[0]&255)>=192)continue;
                    if((sub[2]&1023)==0xd8)halves|=1;
                    if((sub[2]&1023)==0xe0)halves|=2;
                }
                if(!(IO32(0x1000)&512) || halves!=3){
                    fprintf(stderr,"missing rules menu OK graphics, halves=%u\n",halves);
                    _Exit(30);
                }
            }
            if(arena && t>540 && t<790){
                extern unsigned char gSelectedEntry;
                gSelectedEntry=arena;
            }
            if(t>=3400){
                // Only the first arena's scripted inputs force a rematch.
                if(vs_test==1 && (rounds<(arena==0?2:1) || visible_ticks<1500))_Exit(28);
                if(vs_test==1 && !arena && gpu_enabled && sprite_edges!=3)_Exit(33);
                _Exit(course_frames<2300?23:0);
            }
            unsigned mario=t<850?(t%120==50):16+(t%80<35);
            unsigned luigi=t<850?0:32+(t%60<25);
            unsigned keys=vs_test==3?luigi:mario;
            if(vs_test==1)keys|=(luigi<<20)|((t&1)<<17);
            else if(!versus_frame(vs_test==3,&keys))_Exit(24);
            if(b){
                extern int gViewLeft[],gSlotViewCenterPos[],gCurrentSlot;
                extern unsigned short gSlotDownBits[];
                ++course_frames;
                if(last_course_tick+1!=t){
                    rounds++;
                    hidden_ticks=0;
                }else if(gCurrentSlot!=(vs_test==1?((t-1)&1):vs_test==3))_Exit(25);
                last_course_tick=t;
                if(vs_test==1){
                    extern int gViewWidth[],gViewTop[];
                    extern unsigned gWrapMask;
                    // The shortest course repeats twice within the 1024 px ring.
                    // Compare positions modulo both the course and tile width.
                    if(!(IO32(0)&0x1f00)){
                        if(++hidden_ticks>12)_Exit(26);
                    }else{
                        hidden_ticks=0;
                        if(gViewWidth[gCurrentSlot]==256*4096){
                            int dx=(int)(IO32(0x28)>>8)-(gViewLeft[gCurrentSlot]>>12);
                            int dy=(int)(IO32(0x2c)>>8)-(gViewTop[gCurrentSlot]>>12);
                            if(!split_tiles || (dx&1023&(gWrapMask>>12)) || (dy&511))_Exit(27);
                            visible_ticks++;
                        }
                    }
                }
                // Native Vector has a vtable pointer before x, y and z.
                fprintf(stderr,"state %u %x %x %x %x %x %x %x %x\n",t,gSlotDownBits[0],gSlotDownBits[1],
                        gSlotViewCenterPos[1],gSlotViewCenterPos[2],gSlotViewCenterPos[5],gSlotViewCenterPos[6],
                        gViewLeft[0],gViewLeft[1]);
            }
            return keys|((vs_test==1 && b)?65536:0);
        }
        if(frames>=limit){
            if(!mini && gpu_enabled && getenv("NSMB_WIDE_TEST") && frames>=3600 && !(sprite_edges&2))_Exit(34);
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
        if(frames>3300)return (wide_course<<16)|16|((frames%60<25)?1:0);
        return (wide_course<<16)|(frames>=180 && frames%60<4);
    }
    return 0;
}
int main(int argc,char**argv){
    if(argc<2)return 1;
    if(argc>2)limit=atoi(argv[2]);
    args=argv;
    mini=argc>3 && !strcmp(argv[3],"mini");
    if(argc>3)vs_test=!strcmp(argv[3],"split")?1:!strcmp(argv[3],"host")?2:!strcmp(argv[3],"join")?3:0;
    if(vs_test==1 && getenv("NSMB_TEST_ARENA")){
        arena=atoi(getenv("NSMB_TEST_ARENA"));
        if(arena>=5)return 29;
    }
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
