#include "port.h"
#include "gpu2d.h"
#include <string.h>
int g_present_prof;
const uint32_t g_vram_bank_offset[9]={0,0x20000,0x40000,0x60000,0x80000,0x90000,0x94000,0x98000,0xa0000};
const uint32_t g_vram_bank_size[9]={0x20000,0x20000,0x20000,0x20000,0x10000,0x4000,0x4000,0x8000,0x4000};
uint8_t *g_vram_banks=(uint8_t*)0x86800000u;
static FrameSnapshot frame;
static uint32_t layer[256*192],screens[2][256*192];
void video_command(uint32_t addr,uint32_t v){
    if(addr==0x84000400)gx3d_fifo_write(v);
    else gx3d_port_write(addr,v);
}
uint32_t *video_frame(void){
    gx3d_vblank();
    memcpy(frame.io,(void*)0x84000000,sizeof frame.io);
    memcpy(frame.palette,(void*)0x85000000,sizeof frame.palette);
    memcpy(frame.oam,(void*)0x87000000,sizeof frame.oam);
    memcpy(frame.vramcnt,frame.io+0x240,10);
    memcpy(frame.vram,g_vram_banks,sizeof frame.vram);
    const Gx3dFrame *g=gx3d_displayed();
    soft3d_render(g,&frame,layer);
    gpu2d_render(&frame,layer,screens[0],screens[1],0);
    if(IO32(0x64)>>31)gpu2d_capture(&frame,screens[gpu2d_engine_a_on_top(&frame)?0:1],layer);
    return screens[0];
}
