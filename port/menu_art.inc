// FAT indices and VRAM tile bases for the verified USA game. Decode once,
// before any mod remaps the FAT. The DS title animation keeps its own VRAM.
#include "lz10.h"
typedef struct {
    uint8_t tiles[448*64];
    uint16_t map[64*64];
    uint32_t palette[512];
    int base;
} MenuLayer;
static MenuLayer field_sky,clouds;
static uint32_t wall[64][32];
static uint8_t pipes[8192];
static uint32_t pipe_colors[8][16];

static const uint8_t *menu_file(const uint8_t *rom,int id){
    const uint32_t *fat=(const uint32_t*)(rom+((const uint32_t*)rom)[18]);
    return rom+fat[id*2];
}
static uint32_t menu_rgb(unsigned c){
    return 0xff000000u|((c&31)*255/31)|(((c>>5)&31)*255/31<<8)|(((c>>10)&31)*255/31<<16);
}
static void menu_palette(uint32_t *out,const uint8_t *rom,int id,int count){
    uint16_t pal[512]={0};
    unpack_lz10(menu_file(rom,id),(uint8_t*)pal,sizeof pal);
    for(int i=0;i<count;i++)out[i]=menu_rgb(pal[i]);
}
static void menu_layer(MenuLayer *layer,const uint8_t *rom,int tiles,int map,int base){
    layer->base=base;
    unpack_lz10(menu_file(rom,tiles),layer->tiles,sizeof layer->tiles);
    unpack_lz10(menu_file(rom,map),(uint8_t*)layer->map,sizeof layer->map);
    menu_palette(layer->palette,rom,tiles+180,512);
}
static uint32_t layer_pixel(const MenuLayer *layer,int x,int y){
    unsigned cell=layer->map[y/8*64+x/8];
    int tile=(cell&1023)-layer->base;
    int u=(x&7)^((cell&1024)?7:0),v=(y&7)^((cell&2048)?7:0);
    unsigned index=layer->tiles[tile*64+v*8+u];
    return index?layer->palette[index+((cell>>4)&256)]:0;
}
static unsigned obj_dot(const uint8_t *tiles,int tile,int stride,int x,int y){
    tile+=y/8*stride+x/8;
    return (tiles[tile*32+(y&7)*4+(x&7)/2]>>(4*(x&1)))&15;
}
void menu_load(const uint8_t *rom){
    menu_layer(&field_sky,rom,256,594,576);
    menu_layer(&clouds,rom,289,627,256);
    unpack_lz10(menu_file(rom,2087),pipes,sizeof pipes);
    menu_palette(&pipe_colors[0][0],rom,2044,7*16);
    // Bronze variant of the inactive pipe for the fifth entry.
    memcpy(pipe_colors[7],pipe_colors[3],sizeof pipe_colors[7]);
    pipe_colors[7][3]=color(0x501e00ff);
    pipe_colors[7][4]=color(0x803e11ff);
    pipe_colors[7][5]=color(0xaf743bff);
    pipe_colors[7][6]=color(0xdd9c5aff);
    uint8_t brick[3232];
    uint32_t pal[48];
    unpack_lz10(menu_file(rom,2035),brick,sizeof brick);
    menu_palette(pal,rom,2036,48);
    for(int y=0;y<64;y++)for(int x=0;x<32;x++)
        wall[y][x]=pal[32+obj_dot(brick,1,32,(x+(y/32)*16)&31,y&31)];
}

// All menu scaling is nearest-neighbour. Clip before writing, including
// the ends of the sliding pipes and the outermost four-player arrows.
static void stamp(const uint32_t *src,int stride,int w,int h,int x,int y,int width,int height){
    for(int j=y<0?-y:0;j<height && y+j<PANEL_H;j++){
        const uint32_t *row=src+(j*h/height)*stride;
        for(int i=x<0?-x:0;i<width && x+i<PANEL_W;i++){
            uint32_t c=row[i*w/width];
            if(c>>24)surface[(y+j)*PANEL_W+x+i]=c;
        }
    }
}
static void party_background(void){
    // Stop at the lower rail, before the 512px field map ends.
    for(int y=0;y<573;y++)for(int x=0;x<PANEL_W;x++){
        int u=(x*256/359+1)&255;
        uint32_t c=layer_pixel(&field_sky,u,85+y*256/359);
        uint32_t near=layer_pixel(&clouds,u,35+y*256/359);
        if(near)c=near;
        unsigned mask=y<97?0xfefefe:0xfcfcfc;
        surface[y*PANEL_W+x]=0xff000000|((c&mask)>>(y<97?1:2));
    }
    for(int y=608;y<PANEL_H;y++)for(int x=0;x<PANEL_W;x++)
        surface[y*PANEL_W+x]=wall[((y-608)*64/86)&63][(x*32/49)&31]|0xff000000;
}
