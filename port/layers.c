#include <string.h>
#include "layers.h"
#include "batch.h"

// Byte offsets shared with layers.comp. Each 16x16 tile has a 128-bit
// sprite mask. Keep OAM indices intact to preserve equal-priority ordering.
typedef struct {
    uint8_t io[0x1100],palette[2048],oam[2048];
    uint16_t line1[256];
    int32_t line3[192];
    uint32_t width,scroll1,scroll3,poly;
    uint32_t terrain,castle_bg;
    uint32_t panels;
    uint32_t title_alpha;
    uint32_t border;
    uint32_t origin;
    uint8_t pad[216];
    VramMap pages;
    uint8_t reserved[0x900-sizeof(VramMap)];
    uint32_t sprites[2][12][(SPLIT_WIDTH+15)/16][4];
    uint32_t info[2][128];
} LayerInput;
_Static_assert(__builtin_offsetof(LayerInput,info)==0x6600,"sprite offset");
_Static_assert(__builtin_offsetof(LayerInput,terrain)==0x2610,"terrain offset");
_Static_assert(__builtin_offsetof(LayerInput,castle_bg)==0x2614,"castle background offset");
_Static_assert(__builtin_offsetof(LayerInput,border)==0x2620,"room border offset");
_Static_assert(__builtin_offsetof(LayerInput,origin)==0x2624,"scene origin offset");
_Static_assert(__builtin_offsetof(LayerInput,pages)==0x2700,"page offset");
static void bins(LayerInput *in,int e,LayerBounds *b,const int16_t *sprite_x,bool map){
    static const int w[12]={8,16,32,64,16,32,32,64,8,8,16,32};
    static const int h[12]={8,16,32,64,8,8,16,32,16,32,32,64};
    int width=e?256:in->width,margin=e?0:in->origin;
    const uint16_t *oam=(const uint16_t*)(in->oam+e*1024);
    for(int i=0;i<128;i++){
        unsigned a=oam[4*i],c=oam[4*i+1];
        int shape=(a>>14)*4+(c>>14);
        if(shape>=12 || (a&768)==512)continue;
        int scale=(a&768)==768?2:1;
        int x=(int)(c&255)-(int)(c&256),y=a&255;
        // A world sprite at x=300 otherwise decodes as x=-212.
        if(margin && (sprite_x[i]&511)==(c&511))x=sprite_x[i];
        // Anchor only the map counters and item ring. Keep dialogs centered.
        if(map && margin){
            if(x>=0 && x<96 && (y<=24 || (y>=160 && y<192)))x-=margin;
            if(x>=208 && y>=144 && y<192)x+=margin;
        }
        int bw=w[shape]*scale,bh=h[shape]*scale;
        if(x>=width-margin || x+bw<=-margin)continue;
        in->info[e][i]=w[shape]|(h[shape]<<8)|((unsigned)x<<16);
        int l=x+margin,r=l+bw;
        if(l<0)l=0;
        if(r>width)r=width;
        for(int j=0;j<12;j++){
            int dy=(16*j-y)&255;
            if(dy>=bh && dy<=240)continue;
            for(int k=l/16;k*16<r;k++)in->sprites[e][j][k][i/32]|=1u<<(i%32);
            if(!e){
                if(l<(int)b->left[j])b->left[j]=l;
                if(r>(int)b->right[j])b->right[j]=r;
            }
        }
    }
}
void upload_layers(const FrameSnapshot *f,void *dst,LayerBounds *b,bool room_edges){
    static LayerInput in;
    memset(&in,0,sizeof in);
    memcpy(in.io,f->io,sizeof f->io);
    // Engine A's BG0 is still a 3D plane on frames with no polygons
    // (e.g. while the player blinks). Never sample its VRAM as a 2D map.
    if((in.io[0]&8) && !gpu_frame)in.io[1]&=~1;
    memcpy(in.palette,f->palette,sizeof f->palette);
    memcpy(in.oam,f->oam,sizeof f->oam);
    memcpy(in.line1,f->line1,sizeof f->line1);
    memcpy(in.line3,f->line3,sizeof f->line3);
    in.scroll1=f->scroll1;
    in.scroll3=f->scroll3;
    in.castle_bg=f->castle_bg;
    in.width=batch.width;
    in.origin=wide_title?0:(in.width-256)/2;
    in.border=room_edges && in.width==342?f->border:0;
    in.poly=gpu_frame;
    bool full=in.border || (in.io[1]&224) || ((in.io[80]&129)==129);
    for(int i=1;i<4;i++)if((in.io[1]&(1<<i)) && (in.io[8+i*2]&3)<(in.io[8]&3))full=true;
    b->black=gpu_frame && !(in.io[1]&14) && !(in.palette[0]|in.palette[1]);
    for(int j=0;j<12;j++){b->left[j]=full?0:in.width;b->right[j]=full?in.width:0;}
    bins(&in,0,b,f->sprite_x,f->map!=0);
    bins(&in,1,b,NULL,false);
    VramMap map;
    vram_map_build(&map,f->vramcnt);
    unsigned offset=sizeof in;
    if(split_tiles){
        in.terrain=offset;
        memcpy((uint8_t*)dst+offset,split_tiles,SPLIT_TILES*sizeof *split_tiles);
        offset+=SPLIT_TILES*sizeof *split_tiles;
    }
    for(int r=0;r<VR_REGION_COUNT;r++)for(int p=0;p<48;p++){
        in.pages.page[r][p]=-1;
        if(r==VR_TEX || r==VR_TEXPAL)continue;
        const uint8_t *src=vram_ptr(&map,f->vram,r,p*16384);
        if(!src)continue;
        in.pages.page[r][p]=offset;
        memcpy((uint8_t*)dst+offset,src,16384);
        offset+=16384;
    }
    bool panel_alpha=f->newer_mode==13 || f->newer_mode==15;
    unsigned panel_bytes=(panel_alpha?3:2)*256*192*2;
    if(f->newer_mode>1 && offset+panel_bytes<=LAYER_BYTES-4096){
        in.panels=offset;
        if(panel_alpha)in.title_alpha=offset+2*256*192*2;
        memcpy((uint8_t*)dst+offset,f->newer_panels,panel_bytes);
        b->black=false;
        for(int j=0;j<12;j++){b->left[j]=0;b->right[j]=in.width;}
    }
    memcpy(dst,&in,sizeof in);
}
