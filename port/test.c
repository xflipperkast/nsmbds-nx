#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>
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
static unsigned adventure;
static unsigned title_state;
unsigned nx_portraits;
static int newer_test;
static int newer_replay;
int nx_tower_test,nx_boss_hit;
static unsigned tower_arrival,tower_entry,boss_entry,save_prompt;
int nx_test_room=-1,nx_test_entry=255,nx_test_x=-1,nx_test_y=-1;
int nx_world2_test;
static int room_case;
static int cave_test,secret_test,swim_test,door_test;
static int scan_rooms,choose_luigi,check_vine,hammer_test,pipe_test,align_test,liquid_test;
static unsigned intro_audio;
// Snapshot the map once, then let each room load its own graphics, sound
// and actors in a separate process. No render worker may span the fork.
static void run_rooms(void){
    int count=0;
    while(scanf("%d%d%d%d%d",&room_case,&nx_test_room,&nx_test_entry,&nx_test_x,&nx_test_y)==5){
        if(room_case<0 || nx_test_room<0 || nx_test_room>=185 || nx_test_entry<0 || nx_test_entry>255)_Exit(92);
        pid_t child=fork();
        if(child<0)_Exit(93);
        if(!child){
            char name[48];
            sprintf(name,"room-%03d.log",room_case);
            int fd=open(name,O_CREAT|O_TRUNC|O_WRONLY,0600);
            if(fd<0 || dup2(fd,STDERR_FILENO)<0)_Exit(94);
            close(fd);
            alarm(10);
            return;
        }
        int status=0;
        if(waitpid(child,&status,0)!=child)_Exit(95);
        dprintf(STDOUT_FILENO,"%d %d\n",room_case,WIFEXITED(status)?WEXITSTATUS(status):128+WTERMSIG(status));
        ++count;
    }
    _Exit(count?0:96);
}
static int replay_start;
int nx_test_world=-1;

static void check_empty_bg0(void){
    static FrameSnapshot f;
    static unsigned char data[LAYER_BYTES];
    LayerBounds bounds;
    batch.width=256;
    for(unsigned mode=0;mode<4;mode++){
        gpu_frame=mode&1;
        f.io[0]=(mode&2)?8:0;
        f.io[1]=f.io[0x1001]=31;
        upload_layers(&f,data,&bounds,false);
        if(data[1]!=(mode==2?30:31) || data[0x1001]!=31 || f.io[1]!=31)_Exit(89);
    }
    gpu_frame=false;
}

// The patched DS and the native game boot at different times. Start on
// the same 1-1 timer tick, after the camera settles. Sample before input.
static unsigned replay_newer(int course){
    extern int gCurrentFlatItemIndex,gTimeRemaining,gSlotViewCenterPos[],gViewLeft[],gViewTop[];
    extern unsigned gCoinCounts[],gScores[];
    extern int gLivesRemaining[];
    extern unsigned short gSlotDownBits[];
    if(!replay_start){
        if(!course || gCurrentFlatItemIndex!=0 || gTimeRemaining!=400*4096-108*92){
            if(frames>4000){fprintf(stderr,"Missed Newer 1-1 replay start\n");_Exit(87);}
            return 0;
        }
        replay_start=frames;
    }
    unsigned keys;
    int result=scanf("%u",&keys);
    if(check_vine){
        unsigned tick=frames-replay_start;
        static unsigned char colors[32];
        if(tick==0 || tick==2850 || tick==3000){
            extern unsigned short gMatTexPlttBaseTable[];
            const FrameSnapshot *frame=video_snapshot();
            VramMap map;
            vram_map_build(&map,frame->vramcnt);
            unsigned offset=gMatTexPlttBaseTable[0]*16u;
            const unsigned char *palette=vram_ptr(&map,frame->vram,VR_TEXPAL,offset);
            if(!palette || (offset&16383)>16384-sizeof colors)_Exit(100);
            if(!tick)memcpy(colors,palette,sizeof colors);
            else if(gCurrentFlatItemIndex!=1 || memcmp(colors,palette,sizeof colors)){
                fprintf(stderr,"Cloud room or player palette changed at tick %u\n",tick);
                _Exit(101);
            }
        }
        if(result==EOF && (tick!=3444 || !course || gCurrentFlatItemIndex!=0 || gLivesRemaining[0]!=5))_Exit(102);
    }
    if(result==EOF && feof(stdin)){
        video_close();
        _Exit(0);
    }
    if(result!=1 || keys>4095)_Exit(88);
    fprintf(stderr,"replay %u %u %u %d %d %d %d %d %d %u %u %d\n",
        frames-replay_start,keys,gSlotDownBits[0],gCurrentFlatItemIndex,gTimeRemaining,
        gSlotViewCenterPos[1],gSlotViewCenterPos[2],gViewLeft[0],gViewTop[0],
        gCoinCounts[0],gScores[0],gLivesRemaining[0]);
    return keys;
}
static void check_sprite_data(const char *label,const unsigned char *data,unsigned length){
    unsigned digest=2166136261u;
    for(unsigned i=0;i<length;i++)digest=(digest^data[i])*16777619u;
    fprintf(stderr,"Newer %s %08x\n",label,digest);
}
extern unsigned nx_party;
extern void *nx_players[4];
extern int nx_party_y[4];
extern int nx_party_probe(unsigned);
static int baseline_y[4];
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
// Water, poison and lava share polygon ID 4 at different opacities.
static void check_liquid(unsigned alpha,int castle){
    float embers=0;
    float left=1,right=-1;
    for(unsigned i=9;i<batch.count;i++){
        GpuVertex *v=batch.vertices+i;
        if(castle && i%3==0 && (v->attr&0x1fffff)==0x1e8080){
            embers+=__builtin_fabsf((v[1].x-v->x)*(v[2].y-v->y)-
                (v[2].x-v->x)*(v[1].y-v->y))/(8*v->w*v->w);
        }
        if((v->attr&0x3f1f0000)!=(0x04000000|(alpha<<16)) || v->w<=0)continue;
        float x=v->x/v->w;
        if(x<left)left=x;
        if(x>right)right=x;
    }
    if(frames==limit)fprintf(stderr,"liquid edges %.4f %.4f, ember area %.6f\n",left,right,embers);
    if(castle && (embers<=0 || embers>0.02f))_Exit(124);
    if(!gpu_frame || batch.width!=342 || left>-1 || right<1)_Exit(104);
}
static void check_wide_sprites(void){
    // Check the actual GPU input, including priority order, signed X and
    // the foreground scissor. A packed DS X alone wraps at column 256.
    static uint32_t upload[LAYER_BYTES/4];
    LayerBounds bounds;
    const FrameSnapshot *f=video_snapshot();
    int margin=(batch.width-256)/2;
    if(f->border){
        upload_layers(f,upload,&bounds,false);
        if(upload[0x2620/4])_Exit(138);
    }
    upload_layers(f,upload,&bounds,true);
    if(upload[0x2620/4]!=f->border || f->border>(adventure?170:43))_Exit(131);
    if(adventure && split_tiles){
        unsigned offset=upload[0x2610/4];
        if(!offset || offset>LAYER_BYTES-2*SPLIT_TILES ||
           memcmp((unsigned char*)upload+offset,split_tiles,2*SPLIT_TILES))_Exit(192);
    }
    if(f->border && (batch.width!=342 || bounds.left[0] || bounds.right[0]!=342))_Exit(132);
    if(!vs_test && !mini && !nx_tower_test && !liquid_test && !cave_test && !secret_test && !swim_test && !getenv("NX_EDIT_TEST") && frames==2820){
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
#include "editor.h"
static int edit_test,edit_active,edit_room,edit_visits,edit_checks;
static Level edit_level;
unsigned host(unsigned event,unsigned a,unsigned b,unsigned c){
    if(event==16){
        title_state=a;
        if(!edit_test || (a&255)!=2)return 0;
        level_new(&edit_level);
        Room *r=edit_level.rooms;
        r->theme=edit_test-1;
        if(getenv("NX_LINK")){
            int kind=atoi(getenv("NX_LINK"));
            if(sized_enemy(kind)){
                r->grid[pokey_height(kind)?18:15][9]=kind;
            }else if(kind>=EXTRA && kind<PART_END){
                if(boss_part(kind)){r->grid[16][2]=kind;r->sy=15;}
                else{
                    int y=pipe_part(kind)?16:kind>=WATER_LINE?15:
                        kind==FLYING_BLOCK || kind==BIG_THWOMP || kind==SWOOP || kind==BIG_SWOOP || kind==LAKITU?13:
                        kind==IRON_BALL || kind==FIRE_PLANT || kind==PLANT || kind==SPIKE || kind==SHARK || kind==BASS || kind==BIG_FISH || kind==BOO || kind==BLOOPER || kind==AMP?15:18;
                    r->grid[y][9]=kind;
                    if(kind==SWOOP || kind==BIG_SWOOP)r->grid[y-1][9]=STONE;
                    if(kind==SKEETER)r->grid[16][1]=WATER_LINE;
                }
            }else if(kind==1){r->grid[16][2]=UNDERPIPE;r->sy=15;}
            if(kind==2)r->grid[18][2]=VINE;
            if(kind==4){r->grid[18][6]=CHECKPOINT;memset(r->grid[19]+10,0,10);}
            if(kind==3){r->grid[18][6]=CHECKPOINT;r->grid[18][10]=CHECKPOINT;}
            if(kind==6 || kind==7){
                int w=kind==6?1:2;
                r->grid[18][6]=kind==6?RAMP_A:GENTLE_A;
                for(int x=6+w;x<10+w;x++)r->grid[18][x]=GROUND;
                r->grid[18][10+w]=kind==6?RAMP_B:GENTLE_B;
            }
            if(kind>=PICKUP && kind<=LIFT_X)r->grid[18][6]=kind;
            if(kind>=64 && kind<EXTRA)r->grid[14][2]=kind;
            if(kind==QBASE+3 || kind==BBASE+3){
                for(int y=6;y<19;y++)r->grid[y][9]=STONE;
            }
            for(int i=1;i<=2;i++){edit_level.rooms[i].gx=6;edit_level.rooms[i].sx=6;edit_level.rooms[i].sy=15;}
        }
        if(getenv("NX_EDIT_ART")){
            int id=atoi(getenv("NX_EDIT_ART"));
            if(id>=RAMP_A && id<TOOLS)r->grid[19-part_height(id)][9]=id;
            if(id>=FLOWER && id<=FENCE)r->grid[19-part_height(id)][9]=id;
            if(id>EMPTY && id<START)r->grid[id==PIPE?16:id==THWOMP?13:id==STARCOIN?15:18][9]=id;
        }
        if(getenv("NX_EDIT_ITEMS")){
            for(int id=GROUND;id<=PIPE;id++)r->grid[13][id+3]=id;
            for(int id=GOOMBA;id<=STARCOIN;id++)r->grid[18][12+(id-GOOMBA)*4]=id;
            r->grid[16][7]=GOOMBA_PIPE;
            r->grid[12][10]=SWOOP;
            r->grid[11][10]=STONE;
            r->grid[18][11]=POKEY;
        }
        if(level_build(&edit_level,(void*)0x98000000u,(void*)b,(void*)c))_Exit(152);
        fprintf(stderr,"custom start %d at %u\n",edit_test,frames);
        edit_active=1;
        return 1;
    }
    if(event==18){
        edit_room=a;edit_visits++;
        fprintf(stderr,"custom area %d at %u\n",a,frames);
        int ok=!level_area(&edit_level,a,(void*)0x98000000u,(void*)b,(void*)c);
        if(ok && !a && getenv("NX_LINK") && atoi(getenv("NX_LINK"))==5)level_checkpoint((void*)b,6,18);
        return ok;
    }
    if(event==19){fprintf(stderr,"check %u %u\n",a,b);edit_checks++;return 0;}
    if(event==17 && getenv("NX_LINK") && atoi(getenv("NX_LINK"))==4){
        if(!a || edit_checks!=1)_Exit(157);
        setenv("NX_LINK","5",1);
        execl("/proc/self/exe",args[0],args[1],args[2],(char*)NULL);
        _Exit(158);
    }
    if(event==17){fprintf(stderr,"custom exit %u\n",frames);_Exit(getenv("NX_EDIT_CLEAR") && frames>1400?0:155);}
    if(event==13){
        nx_portraits=getenv("NX_PORTRAITS")!=NULL;
        if(adventure==2 && getenv("NX_LUIGI_FIRST")){
            unsigned pair[]={1,3,2,0};
            memcpy((void*)a,pair,sizeof pair);
        }else if(adventure && getenv("NX_REVERSE_ROSTER")){
            for(unsigned i=0;i<4;i++)((unsigned*)a)[i]=3-i;
        }else if(adventure==2){((unsigned*)a)[1]=3;((unsigned*)a)[3]=1;}
        return adventure?adventure:1;
    }
    if(event==15){
        if(b!=adventure || b>4)_Exit(40);
        unsigned *keys=(unsigned*)a;
        if(frames>=3430 && getenv("NX_ITEM_TEST")){
            for(unsigned i=0;i<b;i++)keys[i]=frames==(i%2?3436:3448)?4096:0;
            return 0;
        }
        for(unsigned i=1;i<b;i++){
            if(door_test){keys[i]=frames>(door_test==1?3260:3180)?64:0;continue;}
            unsigned start=3180+i*70;
            keys[i]=frames>=start && frames<start+25;
            if(frames==start)memcpy(baseline_y,nx_party_y,sizeof baseline_y);
            if(frames==start+16)for(unsigned j=0;j<b;j++){
                int moved=abs(nx_party_y[j]-baseline_y[j])>8*4096;
                if(moved!=(j==i))_Exit(45);
            }
        }
    }
    if(event==10)return getenv("NX_LUIGI_FIRST")?2:1;
    if(event==9){
        if(c || !vs_test || a!=(vs_test!=1) || b!=(vs_test==3 || (vs_test==1 && getenv("NX_LUIGI_FIRST"))))_Exit(20);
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
        if(getenv("NX_GAMEPLAY_TEST"))((uint32_t*)c)[15]=atoi(getenv("NX_GAMEPLAY_TEST"));
        if(adventure && getenv("NX_MAP_MENU")){
            extern unsigned char gWindowDrawMode,gMenuSubState,gIsMapPaused;
            extern int gWindowScale;
            if(frames==120){
                // Quit to title from an open confirmation window.
                gWindowDrawMode=gIsMapPaused=1;
                gMenuSubState=3;
                gWindowScale=4096;
            }
            if(frames==2810 && (gWindowDrawMode || gIsMapPaused || gWindowScale || gMenuSubState))_Exit(202);
            if(frames==2930 && (gWindowDrawMode!=1 || !gIsMapPaused || gWindowScale!=4096 || gMenuSubState))_Exit(203);
        }
        split_course=b && vs_test==1 && gpu_enabled;
        wide_title=(title_state&255) && !b && gpu_enabled && !(IO32(0x64)>>31);
        wide_course=split_course || ((b || ((const uint32_t*)c)[11]) && gpu_enabled && getenv("NSMB_WIDE_TEST"));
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
        if(choose_luigi && frames>=3000 && frames<3190 && max>128)intro_audio++;
        ++frames;
        // Sample the open and restored map batches even between 60-frame captures.
        static int map_tick;
        if((mini && getenv("NX_TRAMPOLINE") && frames>=1195) ||
           map_tick==34 || map_tick==54 || (liquid_test && frames>=2800) || frames%60==0 || frames==1 || frames==limit || (scan_rooms && room_case==205 && frames==3370) ||
           (nx_tower_test && tower_entry && frames==tower_entry+15)){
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
            if(adventure && getenv("NX_MAP_MENU")){
                if(frames==1200 && (((uint32_t*)c)[15]&2) && !video_snapshot()->map)_Exit(206);
                if(frames==2940 && !gpu_enabled){
                    unsigned white=0;
                    for(int y=68;y<122;y++)for(int x=96;x<160;x++){
                        unsigned p=pixels[y*256+x];
                        white+=(p&255)>225 && ((p>>8)&255)>225 && ((p>>16)&255)>225;
                    }
                    if(white<100)_Exit(207);
                }
            }
            if(mini && startup && getenv("NX_TRAMPOLINE") && frames>=1197){
                // The lower screen alternates between live geometry and BG2.
                static unsigned previous[256*192];
                unsigned changed=0;
                for(int i=0;i<256*192;i++)changed+=previous[i]!=pixels[256*192+i];
                if(frames>1197 && changed>256*48)_Exit(204);
                memcpy(previous,pixels+256*192,sizeof previous);
                if(!(IO32(0x1000)&0x1400) || (IO32(0x1000)&7)!=5)_Exit(205);
            }
            if(scan_rooms && room_case==229 && frames==3420){
                // World 1 castle, raised bridge switch. Palette 4 gives
                // blue stripes where the gold face should be (palette 8).
                unsigned gold=0,blue=0;
                for(int y=104;y<128;y++)for(int x=220;x<243;x++){
                    unsigned c=pixels[y*256+x],r=c&255,g=(c>>8)&255,b=(c>>16)&255;
                    gold+=r>220 && g>150 && b<100;
                    blue+=b>180 && r<80;
                }
                if(gold<100 || blue>5)_Exit(192);
            }
            if(adventure==2 && frames>=3300 && getenv("NX_SPREAD_CAPTURE")){
                static Gx3dFrame scene;
                static unsigned above[192][342],below[192][342],plane[192][256];
                gpu2d_render_part(video_snapshot(),true,GPU2D_KEEP_ALL,*above,*below,43);
                for(int half=0;half<2;half++){
                    scene=*gx3d_displayed();
                    scene.clear_color=0;
                    for(unsigned j=0;j<scene.vertex_count;j++){
                        GxVertex *v=scene.vertices+j;
                        v->x+=(long long)v->w*(half?-43:43)/128;
                    }
                    soft3d_render_rows(&scene,*plane,0,192);
                    for(int y=0;y<192;y++)for(int x=171*half;x<171*(half+1);x++){
                        unsigned c=plane[y][x-half*86];
                        if(!(above[y][x]>>24))above[y][x]=c>>24?c:below[y][x];
                    }
                }
                char path[64];sprintf(path,"spread%u.rgba",frames);
                FILE *out=fopen(path,"wb");
                if(!out || fwrite(above,sizeof above,1,out)!=1 || fclose(out))_Exit(189);
            }
            if(adventure && frames==limit && getenv("NX_MAP_MENU"))_Exit(0);
            if(adventure && frames==limit && getenv("NX_PORTRAITS")){
                static Gx3dFrame scene;
                static uint32_t portrait[192][256];
                for(int seat=1;seat<=4;seat++){
                    scene=*gx3d_displayed();
                    scene.clear_color=0;
                    float l=1,r=-1,t=-1,bottom=1;
                    for(unsigned i=0;i<scene.polygon_count;i++){
                        GxPolygon *p=scene.polygons+i;
                        if(p->obj!=seat)p->hidden=1;
                        if(p->hidden)continue;
                        for(int k=0;k<p->count;k++){
                            GxVertex *v=scene.vertices+p->first+k;
                            float x=(float)v->x/v->w,y=(float)v->y/v->w;
                            if(x<l)l=x;
                            if(x>r)r=x;
                            if(y>t)t=y;
                            if(y<bottom)bottom=y;
                        }
                    }
                    if(t<=bottom || r<=l)_Exit(175);
                    float scale=1.86f/(t-bottom);
                    for(unsigned j=0;j<scene.vertex_count;j++){
                        GxVertex *v=scene.vertices+j;
                        v->x=(v->x-v->w*(l+r)*0.5f)*scale;
                        v->y=(v->y-v->w*(t+bottom)*0.5f)*scale;
                    }
                    soft3d_render_rows(&scene,&portrait[0][0],0,192);
                    if(fwrite(portrait,sizeof portrait,1,stdout)!=1)exit(176);
                }
                exit(0);
            }
            if(edit_test && getenv("NX_EDIT_ART") && frames==limit){
                static unsigned plane[256*192],obj[256*192];
                const FrameSnapshot *f=video_snapshot();
                gpu2d_render_part(f,true,2|8|GPU2D_KEEP_BD,plane,NULL,0);
                if(fwrite(plane,sizeof plane,1,stdout)!=1)exit(154);
                gpu2d_render_part(f,true,4,plane,NULL,0);
                if(fwrite(plane,sizeof plane,1,stdout)!=1)exit(154);
                soft3d_render_rows(gx3d_displayed(),plane,0,192);
                gpu2d_render_part(f,true,GPU2D_KEEP_OBJ,obj,NULL,0);
                for(int i=0;i<256*192;i++){
                    if(plane[i]>>24)plane[i]|=0xff000000;
                    else plane[i]=obj[i];
                }
                if(fwrite(plane,sizeof plane,1,stdout)!=1)exit(154);
                exit(0);
            }
            if(swim_test && frames>=2820){
                unsigned first=batch_water_start();
                if(!gpu_frame || batch.width!=342 || first>=batch.count || first<batch.opaque)_Exit(129);
                if(batch.opaque>9){
                    GpuVertex *v=batch.vertices+9;
                    float z=v->z;
                    v->z=-v->w;
                    if(batch_water_start()!=batch.count)_Exit(130);
                    v->z=z;
                }
                fprintf(stderr,"water grid triangles %u\n",(batch.count-first)/3);
            }
            if(liquid_test && frames>=2800)check_liquid(liquid_test==66?24:31,liquid_test==17);
            if(nx_tower_test && newer_test && tower_entry && !gpu_enabled && frames==tower_entry+15){
                unsigned black=0;
                for(int i=0;i<256*192;i++)black+=(pixels[i]&0xffffff)==0;
                if(black<5000 || black>47000)_Exit(110);
            }
            // Tower runs are on the 2D level card at the usual map sample.
            if(!edit_test && gpu_enabled && ((!mini && !vs_test && (frames==240 || (frames==2340 && !nx_tower_test) || frames==3420)) ||
                               (mini && startup && frames==1200)) && !gpu_frame)_Exit(10);
            if(pipe_test==2 && frames==3300){
                extern int gCurrentFlatItemIndex;
                // The underground entrance puts engine A on the lower DS screen.
                if(!b || gCurrentFlatItemIndex!=2 || (IO32(0x304)&0x8000) ||
                   !gpu_frame || batch.top!=wide_course || batch.width!=(wide_course?342:256))_Exit(140);
            }
            if(gpu_frame){
                if(wide_course && batch.top && batch.width!=(split_course?SPLIT_WIDTH:342))_Exit(13);
                if(wide_course && batch.top && b)check_wide_sprites();
                if(batch.count<9 || batch.count%3 || batch.opaque>batch.count ||
                   batch.used>MAX_TEXELS || batch.count>GX_MAX_POLYGONS*6+9)_Exit(11);
                for(unsigned i=9;i<batch.count;i++){
                    GpuVertex *v=batch.vertices+i;
                    if(v->format && v->offset+TEX_WIDTH(v->format)*TEX_HEIGHT(v->format)>batch.used)_Exit(12);
                }
                fprintf(stderr,"GPU batch %u triangles, %u texels\n",(batch.count-9)/3,batch.used-3*PIXELS);
            }
            char name[64];sprintf(name,"%sframe%u.rgba",mini?(startup?"mini-":"menu-"):"",frames);
            if(scan_rooms)sprintf(name,"room-%03d-%u.rgba",room_case,frames);
            if(!gpu_enabled && !vs_test && (!scan_rooms || frames==limit || (nx_test_x>=0 && frames>=3300))){
                FILE*f=fopen(name,"wb");
                if(!f || fwrite(pixels,4,256*384,f)!=256*384 || fclose(f))_Exit(97);
            }
            const Gx3dFrame*g=gx3d_displayed();
            fprintf(stderr,"frame %u %08x %08x GX %x %u %08x %08x\n",frames,IO32(0),IO32(0x1000),g->disp3dcnt,g->polygon_count,g->polygons[0].teximage,IO32(0x240));
        }else gx3d_vblank();
        if(vs_test){
            if(frames>=limit)_Exit(22);
            if(!paired){
                if(frames==210 || frames==460 || (vs_test>1 && frames==630) || (vs_test==3 && frames==750))return 128;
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
        if(edit_test){
            extern int gSlotViewCenterPos[];
            if(frames%60==0)fprintf(stderr,"custom %d %u %u %d %d\n",edit_active,frames,b,gSlotViewCenterPos[1]/4096,-gSlotViewCenterPos[2]/4096);
            if(getenv("NX_LINK")){
                int kind=atoi(getenv("NX_LINK"));
                if((kind>=EXTRA && kind<PART_END) || sized_enemy(kind)){
                    extern int gCurrentFlatItemIndex;
                    static const int arenas[]={19,15,42,64,86,105,127,150,172,175,62};
                    if(frames>=limit)_Exit(!b || (boss_part(kind) &&
                        gCurrentFlatItemIndex!=arenas[kind-BOWSER])?164:0);
                    if(!boss_part(kind))return 0;
                    if(getenv("NX_EDIT_ART") && frames==500){
                        // Skip the approach to the bridge and the wall-jump shaft for portraits.
                        if(kind==CHEEPSKIPPER){nx_test_x=512;nx_test_y=272;}
                        if(kind==THUNDER){nx_test_x=528;nx_test_y=192;}
                    }
                    return gCurrentFlatItemIndex?16|(frames%65<24):128;
                }
                if(kind==PICK_STAR || kind==QBASE+3 || kind==BBASE+3){
                    extern short gInvincibleTimers[];
                    static int peak,shades,previous=-1;
                    int timer=gInvincibleTimers[0];
                    if(timer>peak)peak=timer;
                    if(timer>30 && !(frames%60)){
                        const Gx3dFrame *g=gx3d_displayed();
                        int visible=0;
                        for(unsigned i=0;i<g->polygon_count;i++)
                            if(!g->polygons[i].hidden && (g->polygons[i].attr&48)==32)visible++;
                        if(!visible)_Exit(160);
                        if(gpu_enabled){
                            unsigned base=0;
                            for(unsigned i=9;i<batch.count;i++)if((batch.vertices[i].attr&48)==32){
                                base=(batch.vertices[i].bright>>16)*32;
                                break;
                            }
                            if(!gpu_frame || !base || base+32>batch.used)_Exit(161);
                            for(int i=0;i<32;i++){
                                unsigned c=g->toon_table[i];
                                unsigned rgb=((c&31)*255/31)|(((c>>5&31)*255/31)<<8)|(((c>>10&31)*255/31)<<16);
                                if(batch.pixels[base+i]!=rgb)_Exit(162);
                            }
                        }
                        if(previous!=g->toon_table[0])shades++;
                        previous=g->toon_table[0];
                    }
                    if(frames>=limit){
                        fprintf(stderr,"Star peak %d palette changes %d remaining %d\n",peak,shades,timer);
                        _Exit(peak<599 || shades<2 || (limit>=1380 && timer)?163:0);
                    }
                    if(kind!=PICK_STAR && frames<=555)return frames>520?65:0;
                    return (frames>(kind==PICK_STAR?510:555) && frames<715?2064:0) | (frames>575 && frames<597);
                }
                if(kind==6 || kind==7 || (kind>=PICKUP && kind<=LIFT_X)){
                    static int rose;
                    int x=gSlotViewCenterPos[1]/4096,y=-gSlotViewCenterPos[2]/4096;
                    if(x>=184 && x<=207 && y==464)rose=1;
                    if(frames>=limit)_Exit(x<290 || (kind<=7 && (!rose || y!=480))?159:0);
                    return frames>510?16|2048:0;
                }
                if(kind==5){
                    if(frames>=limit)_Exit(gSlotViewCenterPos[1]/4096!=152 || gSlotViewCenterPos[2]/4096!=-480);
                    return 0;
                }
                if(frames>=limit)_Exit(kind==3?edit_checks!=2:kind>=64?0:edit_visits<6 || edit_room);
                if(kind==3 || kind==4)return frames>520?16:0;
                if(edit_room)return 128;
                if(edit_visits>4)return 0;
                if(kind==1)return 128;
                return frames>520?64|(kind>=64 && frames<550):0;
            }
            if(frames>=limit)_Exit(!edit_active || !b || getenv("NX_EDIT_CLEAR") ||
                gSlotViewCenterPos[2]/4096!=-480?153:0);
            if(getenv("NX_EDIT_CLEAR") && frames>520)
                return (wide_course<<16)|16|2048|(edit_test==8?
                    (gSlotViewCenterPos[1]>1260*4096 && frames%18==0):(frames>938 && frames<964));
            return wide_course<<16;
        }
        if(adventure && frames==3180){
            if(nx_party!=adventure || !wide_course)_Exit(41);
            for(unsigned i=0;i<adventure;i++){
                if(!nx_players[i])_Exit(42);
                for(unsigned j=0;j<i;j++)if(nx_players[i]==nx_players[j])_Exit(43);
            }
            if(gx3d_displayed()->polygon_count<300*adventure)_Exit(44);
        }
        if(door_test && frames>=3120){
            extern int gCurrentFlatItemIndex;
            if(frames==3450 && gCurrentFlatItemIndex!=15)_Exit(137);
            if(frames<limit)return (wide_course<<16)|(frames>(door_test==1?3180:3260)?64:0);
            if(gCurrentFlatItemIndex!=15)_Exit(137);
        }
        if(adventure==2 && frames>=3300 && getenv("NX_CAMERA_TEST")){
            extern int nx_camera_probe(unsigned);
            int failure=nx_camera_probe(frames-3300);
            if(failure)_Exit(failure);
        }
        if(adventure==2 && frames>=3300 && getenv("NX_SPREAD_TEST")){
            extern int nx_spread_probe(unsigned,int);
            int failure=nx_spread_probe(frames-3300,getenv("NX_SPREAD_TEST")[0]=='y');
            if(failure)_Exit(failure);
            extern int gViewLeft[],gViewTop[],nx_pan[],gViewWidth[];
            int x=(gViewLeft[0]+nx_pan[0])>>12,y=gViewTop[0]>>12;
            int dx=((x-(IO32(0x28)>>8)+512)&1023)-512;
            int dy=((y-(IO32(0x2c)>>8)+256)&511)-256;
            if(!split_tiles || abs(dx)>1 || abs(dy)>1){
                fprintf(stderr,"camera terrain drift frame %u at %d,%d delta %d,%d scale %d\n",
                        frames,x,y,dx,dy,gViewWidth[0]/256);
                _Exit(191);
            }
        }
        if(adventure==4 && frames>=3430 && getenv("NX_STOMP_TEST")){
            extern int nx_stomp_probe(unsigned,unsigned);
            int failure=nx_stomp_probe(frames-3430,atoi(getenv("NX_STOMP_TEST"))-1);
            if(failure)_Exit(failure);
        }else if(adventure==4 && frames>=3430 && getenv("NX_ITEM_TEST")){
            extern int nx_item_probe(unsigned);
            int failure=nx_item_probe(frames-3430);
            if(failure)_Exit(failure);
        }else if(adventure==4 && frames>=3430 && getenv("NX_MEGA_TEST")){
            extern int nx_mega_probe(unsigned,unsigned);
            int failure=nx_mega_probe(frames-3430,atoi(getenv("NX_MEGA_TEST"))-1);
            if(failure)_Exit(failure);
        }else if(!door_test && adventure && frames>=3430 && frames<=4100 && limit>=4100){
            int failure=nx_party_probe(frames-300);
            if(failure)_Exit(failure);
        }
        if(getenv("NX_TITLE_IDLE")){
            static unsigned animated,previous,changes;
            if((title_state&255)==2 && frames%60==0){
                unsigned polys=gx3d_displayed()->polygon_count;
                if(gpu_frame && (!batch.top || batch.width!=342))_Exit(167);
                fprintf(stderr,"idle title %u polygons %u\n",frames,polys);
                if(gpu_frame){
                    static unsigned input[LAYER_BYTES/4];
                    LayerBounds bounds;
                    upload_layers(video_snapshot(),input,&bounds,false);
                    if(input[0x2600/4]!=342 || input[0x2624/4])_Exit(168);
                    unsigned hash=0;
                    for(unsigned y=0;y<192;y++)for(unsigned x=256;x<342;x++)
                        hash=hash*33+batch.pixels[y*342+x];
                    if(previous && previous!=hash)changes++;
                    previous=hash;
                    if(batch.count>300)animated++;
                    if(frames==840 && !animated)_Exit(170);
                    if(getenv("NX_TITLE_DUMP")){
                        char path[64];
                        snprintf(path,sizeof path,"wide-title-%u.rgba",frames);
                        FILE *out=fopen(path,"wb");
                        if(!out || fwrite(batch.pixels,4,342*192*2,out)!=342*192*2 || fclose(out))_Exit(169);
                    }
                }
            }
            if(frames>=limit)_Exit(animated<2 || changes<2?166:0);
            return 0;
        }
        if(frames>=limit){
            if(nx_world2_test && nx_world2_test!=3)_Exit(116);
            if(nx_tower_test && nx_tower_test!=4)_Exit(107);
            if(nx_tower_test){
                unsigned char save[8192];
                if(pread(save_fd,save,sizeof save,0)!=sizeof save)_Exit(111);
                int found=0;
                for(int i=0;i<3;i++){
                    const unsigned char *slot=save+0x10a+i*0x500;
                    if(!memcmp(slot,"7000",4) && (slot[0x74]&0x90)==0x90 &&
                       (slot[0x13d]&0xc0)==0xc0){
                        for(int world=1;world<8;world++)
                            for(int road=1;road<30;road++)
                                if(slot[0x138+world*30+road])_Exit(117);
                        found=1;
                    }
                }
                if(!found)_Exit(112);
                fprintf(stderr,"Tower normal clear and road saved, reached 1-4\n");
            }
            if(scan_rooms && nx_test_room==42){
                extern int gCurrentFlatItemIndex;
                extern unsigned boss_particles(void) __asm__("_Z26LookupSecondResourceFileIdv");
                unsigned bank=boss_particles();
                fprintf(stderr,"Newer Mega Goomba particle bank %x\n",bank);
                if(gCurrentFlatItemIndex!=42 || bank!=0x6c5)_Exit(191);
            }
            if(scan_rooms && room_case==226 && gpu_enabled){
                // Newer 1-4, below two descending Scuttlebugs.
                unsigned silk=0;
                for(unsigned i=9;i<batch.count;i+=3){
                    const GpuVertex *v=batch.vertices+i;
                    if(!v->format && (v->attr&0x1fffff)==0x1f00c0)silk++;
                }
                fprintf(stderr,"Scuttlebug silk triangles %u\n",silk);
                if(!gpu_frame || silk<4 || !batch_can_modulate())_Exit(190);
            }
            if(scan_rooms && room_case==214 && gpu_enabled){
                float area=0;
                for(unsigned i=9;i+2<batch.count;i+=3){
                    const GpuVertex *v=batch.vertices+i;
                    if((v->attr&0x1fffff)!=0x198080)continue;
                    area+=__builtin_fabsf((v[1].x-v->x)*(v[2].y-v->y)-
                                          (v[2].x-v->x)*(v[1].y-v->y))/(8*v->w*v->w);
                }
                fprintf(stderr,"leaf area %.3f screens\n",area);
                if(area<=0 || area>=1)_Exit(108);
            }
            if(scan_rooms && room_case==215){
                extern int gCurrentGroupId,gLoadedSoundGroup;
                fprintf(stderr,"tower group %d loaded %d\n",gCurrentGroupId,gLoadedSoundGroup);
                if(gCurrentGroupId!=57 || gLoadedSoundGroup!=57)_Exit(109);
            }
            if(hammer_test){
                extern int gLivesRemaining[];
                extern unsigned gScores[];
                if(gLivesRemaining[0]!=6 || gScores[0]<200)_Exit(103);
            }
            if(scan_rooms || choose_luigi){
                if(scan_rooms && wide_course && (room_case==224 || room_case==225) && video_snapshot()->border!=43)_Exit(139);
                if(scan_rooms && wide_course && room_case>=216 && room_case<=221){
                    extern int gCurrentViewLeft,gViewWidth[],gSlotRectLeftRightFixed[2][2];
                    int pad=43*(gViewWidth[0]>>8);
                    int left=gCurrentViewLeft-pad, right=left+gViewWidth[0]+2*pad;
                    int lo=gSlotRectLeftRightFixed[0][0],hi=gSlotRectLeftRightFixed[0][1];
                    fprintf(stderr,"wide span %d..%d, room %d..%d\n",left,right,lo,hi);
                    if(room_case==218){
                        if(left+right!=lo+hi || right-left<=hi-lo || video_snapshot()->border!=43)_Exit(121);
                    }else if(video_snapshot()->border)_Exit(133);
                    else if(room_case==216 || room_case==221){
                        if(left!=lo || right>hi)_Exit(122);
                    }else if(right!=hi || left<lo)_Exit(123);
                }
                extern int gCurrentFlatItemIndex;
                extern unsigned char gSlotCharacters[],gCharacterIndex;
                fprintf(stderr,"entered %d character %d HUD %d\n",gCurrentFlatItemIndex,gSlotCharacters[0],gCharacterIndex);
                extern int gSlotViewCenterPos[];
                fprintf(stderr,"player %d %d\n",gSlotViewCenterPos[1]/4096,-gSlotViewCenterPos[2]/4096);
                if(!b || gCurrentFlatItemIndex!=(scan_rooms?nx_test_room:0))_Exit(98);
                if(choose_luigi && (gSlotCharacters[0]!=1 || gCharacterIndex!=1 || intro_audio<30))_Exit(99);
            }
            if(scan_rooms && (room_case==206 || room_case==222 || room_case==223))
                check_liquid(room_case==206?15:room_case==222?24:31,0);
            if(!mini && !adventure && !nx_tower_test && gpu_enabled && getenv("NSMB_WIDE_TEST") && frames>=3600 && !(sprite_edges&2))_Exit(34);
            if(mini && (!startup || !(IO32(0)&8) || !gx3d_displayed()->polygon_count))_Exit(8);
            video_close();
            _Exit(0);
        }
        if(mini){
            if(!startup){
                if(getenv("NX_HOME_TEST")){
                    // Visit all five rows, then tap the Minigames pipe.
                    if(frames>=210 && frames<=310 && frames%20==10){
                        unsigned row=(frames-210)/20;
                        if((title_state&255)!=2 || ((title_state>>8)&255)!=(row<5?row:3))_Exit(165);
                        if(row<4)return 128;
                        if(row==4)return 64;
                        *(unsigned*)a=0x10000 | 144<<8 | 132;
                    }else *(unsigned*)a=0;
                    return 0;
                }
                if(frames==210 || frames==252)return 128;
                return frames>=300 && frames<304;
            }
            // Tap 1 Player, then the first action game and its start button.
            unsigned touch=0;
            if(frames==180 || frames==181)touch=0x10000 | 124<<8 | 140;
            if(frames==420 || frames==421 || frames==540 || frames==541)touch=0x10000 | 108<<8 | 72;
            if(getenv("NX_TRAMPOLINE")){
                if(frames==420 || frames==421)touch=0x10000 | 40<<8 | 168;
                if(frames==480 || frames==481)touch=0x10000 | 168<<8 | 128;
                if(frames==600 || frames==601)touch=0x10000 | 108<<8 | 72;
            }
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
        if(nx_world2_test==99)_Exit(118);
        if(nx_world2_test==4){
            if(!save_prompt)save_prompt=frames;
            return frames==save_prompt+60?1:16;
        }
        if(nx_world2_test==3){
            if(getenv("NSMB_MAP_TEST")){
                const FrameSnapshot *map=video_snapshot();
                if(map->map>=2 || map_tick){
                    int tick=++map_tick;
                    if(tick==35 && newer_test){
                        if(map->map || map->newer_mode!=9)_Exit(119);
                        for(int i=0;i<2*256*192;i++)
                            if(!(map->newer_panels[i]&0x8000))_Exit(119);
                        fprintf(stderr,"Star Coins gpu=%d vertices=%u\n",gpu_frame,batch.count);
                        if(gpu_frame || batch.count!=9)_Exit(119);
                    }else if(tick==35 && map->map!=4)_Exit(119);
                    if(tick==55 && (map->map!=2 || !wide_course || batch.width!=342))_Exit(120);
                    if(tick==56)fprintf(stderr,"World Select opened and closed\n");
                    return (wide_course<<16)|(tick==10?4:tick==40?2:0);
                }
            }
            return (wide_course<<16)|16;
        }
        if(nx_tower_test==99)_Exit(113);
        if(nx_tower_test==3)return 16;
        if(nx_tower_test==5){
            if(!tower_arrival){
                tower_arrival=frames;
                nx_test_room=14;
                nx_test_entry=0;
                nx_test_x=newer_test?432:320;
                nx_test_y=newer_test?184:200;
                fprintf(stderr,"Tower arrival %u\n",frames);
            }
            extern int gCurrentFlatItemIndex;
            if(b && !tower_entry){
                tower_entry=frames;
                nx_test_x=nx_test_y=-1;
            }
            if(b && gCurrentFlatItemIndex==15 && !boss_entry){
                boss_entry=frames;
                fprintf(stderr,"Boss entry %u\n",frames);
            }
            if(boss_entry && frames==boss_entry+120 && gpu_enabled && getenv("NSMB_WIDE_TEST")){
                fprintf(stderr,"boss room border %u\n",video_snapshot()->border);
                if(video_snapshot()->border!=43)_Exit(134);
            }
            if(boss_entry && frames==boss_entry+240)nx_boss_hit=1;
            return (wide_course<<16)|(tower_entry?(!boss_entry && frames%20<12?64:0):
                                        (frames-tower_arrival)%60==1);
        }
        if(nx_tower_test==2){
            if(!save_prompt)save_prompt=frames;
            unsigned elapsed=frames-save_prompt;
            if(getenv("NX_GAMEPLAY_TEST") && (atoi(getenv("NX_GAMEPLAY_TEST"))&1))
                return elapsed>=360 && elapsed<390?16:0;
            if(elapsed==40 || elapsed==240)return 1;
            return elapsed>=360 && elapsed<390?16:0;
        }
        if(nx_tower_test==4)return 0;
        if(newer_test){
            if(hammer_test && frames==2820){
                extern signed char gSlotPowers[];
                gSlotPowers[0]=5;
            }
            if(hammer_test && frames>3300){
                if(frames==3450){
                    extern void nx_test_drop(void);
                    nx_test_drop();
                }
                return (frames>=3420?16:0) | (frames>=3430 && frames<3475?2048:0) |
                    (frames==3480?2048:0) | (frames==3540?2048|64:0);
            }
            if(scan_rooms && frames==2820)run_rooms();
            if(scan_rooms && room_case==231 && frames==2821){
                extern signed char gSlotPowers[];
                gSlotPowers[0]=1;
            }
            if(scan_rooms && (room_case==230 || room_case==231) && frames>=3410){
                // Jump from the brick platform under Newer 2-1's first ? block.
                extern int gSlotViewCenterPos[],gLivesRemaining[];
                extern unsigned GetTileValueAtFixedPos(int,int) __asm__("_Z22GetTileValueAtFixedPosii");
                int y=-gSlotViewCenterPos[2]>>12;
                if(y<575 || y>625 || gLivesRemaining[0]!=5)_Exit(193);
                if(frames==3420 && GetTileValueAtFixedPos(760<<12,-(568<<12))!=0x50435)_Exit(194);
                if(frames==limit-1 && (y!=624 || GetTileValueAtFixedPos(760<<12,-(568<<12))!=0x80000))_Exit(195);
                return (wide_course<<16)|(frames>=3421 && frames<3445);
            }
            if(scan_rooms && room_case==214 && frames==3370){
                extern unsigned long long gFlags;
                gFlags|=1;
            }
            if(choose_luigi && frames>=2960){
                if(frames==3060)return 4;
                if(frames>=3070 && frames<3085)return 16;
                if(frames==3130)return 1;
                return 0;
            }
            if(scan_rooms && (room_case==227 || room_case==228) && frames>=3360){
                // 1-4 zooms out at entry. BG2 wraps every 512 world pixels.
                extern int gCurrentViewLeft,gViewWidth[],nx_pan[];
                int drift=(((int)(IO32(0x28)>>8)-(gCurrentViewLeft>>12)+256)&511)-256;
                if(abs(drift)>1 || (room_case==227 ? nx_pan[0]<=0 : nx_pan[0]>=0) ||
                   (room_case==227 && frames==3420 && gViewWidth[0]<=256*4096)){
                    fprintf(stderr,"camera drift %d pan %d width %d\n",drift,nx_pan[0],gViewWidth[0]);
                    _Exit(191);
                }
            }
            if(scan_rooms && frames>2900)return wide_course<<16;
            if(newer_replay && frames>3300)return (wide_course<<16)|replay_newer(b);
            // Verify the live room, graphics format and camera after landing.
            if(frames==600 || (nx_test_world>=0 && frames==4680)){
                extern int gCurrentFlatItemIndex,gViewLeft[],gSlotViewCenterPos[];
                extern unsigned nx_title_world,nx_title_time,nx_demo;
                static const int rooms[8]={155,22,44,66,88,116,130,165};
                unsigned world=nx_test_world<0?0:nx_test_world;
                const FrameSnapshot *f=video_snapshot();
                if(world>=8 || nx_demo!=1 || nx_title_world!=world ||
                   gCurrentFlatItemIndex!=rooms[world] || nx_title_time<190 ||
                   f->newer_mode!=13 || gViewLeft[0]<=0 ||
                   abs(((gSlotViewCenterPos[1]-gViewLeft[0])>>12)-156)>3)_Exit(85);
                unsigned opaque=0;
                for(int i=0;i<256*160;i++)opaque+=f->newer_panels[i]>>15;
                if(opaque<7000)_Exit(86);
                fprintf(stderr,"Title world %u room %d camera %d logo %u\n",world+1,
                        gCurrentFlatItemIndex,gViewLeft[0]>>12,opaque);
            }
            if(nx_test_world>=0)return 0;
            if(frames==3300){
                extern unsigned short *gHandleOrKindEntries[10];
                unsigned base=gHandleOrKindEntries[0][2]&1023;
                const unsigned char *obj=(const unsigned char*)0x86400000;
                check_sprite_data("power-ups",obj+0x8a00,0xf00);
                check_sprite_data("scores",obj+base*128,0xa00);
                check_sprite_data("item palettes",(const unsigned char*)video_snapshot()->vram+0x90c00,0x1400);
                for(unsigned i=0;i<10;i++){
                    unsigned short *e=gHandleOrKindEntries[i];
                    if(e[0]!=0x40f8 || e[1]!=0x81f0 || (e[2]&0xf3ff)!=(0x1000+base+2*i)){
                        fprintf(stderr,"score %u: %x %x %x\n",i,e[0],e[1],e[2]);
                        _Exit(75);
                    }
                }
            }
            // Hold the title long enough to see the runners, then open a fresh file.
            if(frames==420 && (video_snapshot()->newer_mode!=13 || !gx3d_displayed()->polygon_count))_Exit(73);
            if(frames<600)return 0;
            if(frames==720)return 16;
            if(frames==840)return 32;
            if(frames>610 && frames<960){
                if(frames==780 && video_snapshot()->newer_mode!=5)_Exit(71);
                return 0;
            }
            if(frames==1320 && video_snapshot()->newer_mode!=15)_Exit(74);
            if(frames==3000 && video_snapshot()->newer_mode!=7)_Exit(72);
            if(frames>2760 && frames<2860)return 16;
            if(frames==4530)return 4;
            if(frames==4560 && video_snapshot()->newer_mode!=9)_Exit(70);
            // Walk into the first enemy. Jump timing depends on how long
            // the level card stayed up and could miss the return to map.
            if(frames>3300)return frames<3800?16:0;
            if(frames==1080 && video_snapshot()->newer_mode!=15)_Exit(75);
            return frames%60<4;
        }
        if(swim_test && frames>2640)return (wide_course<<16)|(frames>2920?16:0);
        if(secret_test && frames>2640){
            // Walk from the actual exit pipe. Starting beside the flag
            // bypasses the initial object scan that used to miss it.
            if(frames==3200){
                extern unsigned char gRevealSetIndices[];
                extern int gCurrentFlatItemIndex,gSlotViewCenterPos[];
                if(!b || gCurrentFlatItemIndex!=4 || gRevealSetIndices[0]!=1 ||
                   (gSlotViewCenterPos[1]>>12)!=1344)_Exit(128);
                fprintf(stderr,"1-2 secret pole grabbed, exit row 1\n");
            }
            return (wide_course<<16)|(frames>2920?16:0)|(frames>=3083 && frames<3110);
        }
        if(cave_test && frames>=2710){
            // Drop down the entrance or jump past a moving scroll limit.
            // A temporary stop must never pull the wide view backwards.
            extern int gCurrentViewLeft,gViewLeft[],gSlotRightBounds[],gSlotViewCenterPos[];
            static int previous_limit,reset_seen;
            int x=gViewLeft[0]>>12,limit_x=gSlotRightBounds[0]>>12;
            int expected=x<43?43:x;
            if(previous_limit-limit_x>128)reset_seen=1;
            previous_limit=limit_x;
            if(!b || (gCurrentViewLeft>>12)!=expected || ((expected-(IO32(0x28)>>8))&511)){
                fprintf(stderr,"1-2 frame %u expected %d got %d\n",frames,expected,gCurrentViewLeft>>12);
                _Exit(126);
            }
            if(frames==2830 && (!reset_seen || (cave_test==2 && (gSlotViewCenterPos[1]>>12)<1545)))_Exit(127);
            return (wide_course<<16)|16|2048|(frames%53<24);
        }
        if(liquid_test && frames>=2800)return (wide_course<<16)|16;
        if(align_test && frames>2500){
            extern int gViewLeft[],gViewTop[],nx_pan[],gCurrentViewLeft,gSlotRectLeftRightFixed[2][2];
            if(frames>=2800 && frames<3250){
                // Run across 1-1. Compare terrain against the current camera
                // every tick, including the wrap of the 512-pixel tile map.
                int x=(gViewLeft[0]+nx_pan[0])>>12,y=gViewTop[0]>>12;
                int first=(gSlotRectLeftRightFixed[0][0]>>12)+43;
                int normal=gViewLeft[0]>>12;
                if(x!=(normal<first?first:normal) || x!=(gCurrentViewLeft>>12))_Exit(119);
                if(frames==2800 && normal!=first-43)_Exit(120);
                if(!b || ((x-(IO32(0x28)>>8))&511) || ((y-(IO32(0x2c)>>8))&511)){
                    fprintf(stderr,"terrain drift at %d, camera %d,%d, BG2 %u,%u\n",
                        frames,x,y,(IO32(0x28)>>8)&511,(IO32(0x2c)>>8)&511);
                    _Exit(114);
                }
                if(frames==3249 && x<512)_Exit(115);
            }
            return (wide_course<<16)|(frames>=2730?16|((frames%60<25)?1:0):0);
        }
        if(pipe_test==2 && frames==2950)nx_test_x=-1; // Use the real destination entry.
        if(pipe_test && frames>2500)return (wide_course<<16)|(frames>=2980 && frames<3050?128:0);
        if(adventure && getenv("NX_MAP_MENU") && frames>2500)
            return (wide_course<<16)|(frames==2820?8:0);
        if(adventure && frames<240)return frames>=210 && frames<=214?128:0;
        if(adventure && frames>=3040)return wide_course<<16;
        if(adventure && frames>2640 && frames<2780)return 16;
        if(!adventure && frames>2340 && frames<2440)return 16;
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
    if(getenv("NX_EDIT_TEST"))edit_test=atoi(getenv("NX_EDIT_TEST"));
    mini=argc>3 && !strcmp(argv[3],"mini");
    if(argc>4 && !strcmp(argv[3],"adventure")){
        adventure=atoi(argv[4]);
        if(adventure<2 || adventure>4 || (limit<3500 && !getenv("NX_PORTRAITS") && !getenv("NX_MAP_MENU")))return 40;
    }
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
    newer_test=getenv("NSMB_NEWER_TEST")!=NULL;
    if(getenv("NSMB_SWIM_TEST")){
        swim_test=nx_test_room=atoi(getenv("NSMB_SWIM_TEST"));
        nx_test_entry=0;
    }
    if(getenv("NSMB_DOOR_TEST"))door_test=atoi(getenv("NSMB_DOOR_TEST"));
    if(door_test){nx_test_room=14;nx_test_entry=0;nx_test_x=320;nx_test_y=200;}
    secret_test=!newer_test && getenv("NSMB_SECRET_TEST");
    if(secret_test){nx_test_room=4;nx_test_entry=1;}
    pipe_test=!newer_test && getenv("NSMB_PIPE_TEST");
    align_test=!newer_test && getenv("NSMB_ALIGN_TEST");
    if(!newer_test && getenv("NSMB_CAVE_TEST")){
        cave_test=atoi(getenv("NSMB_CAVE_TEST"));
        nx_test_room=3;nx_test_entry=0;
        if(cave_test==2){nx_test_x=1440;nx_test_y=416;}
    }
    if(!newer_test && getenv("NSMB_LIQUID_TEST"))liquid_test=atoi(getenv("NSMB_LIQUID_TEST"));
    if(liquid_test){
        nx_test_room=liquid_test;nx_test_entry=0;
        switch(liquid_test){
            case 17:nx_test_x=804;nx_test_y=365;break;
            case 34:nx_test_x=340;nx_test_y=416;break;
            case 66:nx_test_x=480;nx_test_y=720;break;
            default:return 125;
        }
    }
    if(pipe_test && !strcmp(getenv("NSMB_PIPE_TEST"),"underground")){
        pipe_test=2;
        nx_test_room=0;nx_test_entry=0;
        nx_test_x=2360;nx_test_y=416;
    }else if(pipe_test){
        nx_test_room=14;nx_test_entry=0;
        nx_test_x=280;nx_test_y=1240;
    }
    scan_rooms=newer_test && getenv("NSMB_SCAN_ROOMS");
    nx_tower_test=getenv("NSMB_TOWER_TEST")!=NULL;
    if(getenv("NSMB_WORLD2_TEST"))nx_world2_test=atoi(getenv("NSMB_WORLD2_TEST"));
    choose_luigi=newer_test && getenv("NSMB_LUIGI_TEST");
    hammer_test=newer_test && getenv("NSMB_HAMMER_TEST");
    newer_replay=newer_test && getenv("NSMB_NEWER_REPLAY")!=NULL;
    check_vine=newer_replay && getenv("NSMB_VINE_TEST")!=NULL;
    if(newer_replay)check_empty_bg0();
    if(newer_test && getenv("NSMB_TITLE_WORLD"))nx_test_world=atoi(getenv("NSMB_TITLE_WORLD"));
    if(mmap(base,0x1a000000,3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)!=base)return 2;
    FILE*f=fopen(argv[1],"rb");
    size_t bytes=newer_test?67108864:33554432;
    if(!f || fread((void*)0x98000000u,1,bytes,f)!=bytes)return 3;
    fclose(f);
    gx3d_init();
    gpu_enabled=getenv("NSMB_BATCH_TEST")!=NULL;
    if(!scan_rooms && !getenv("NSMB_SERIAL"))fprintf(stderr,"render workers %d\n",video_open());
    game_start();
}
