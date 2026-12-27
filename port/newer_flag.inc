// The two Newer flags use textured quads in world coordinates. The files
// come from the mounted patch, including the character-specific coin atlas.
#include "autoload_3/transition_view_and_toon_state.h"
#include "fixed12.h"
#include "registers.h"
#include "geometry_flush_and_node_opcodes.h"
#include "background_pointer_getters.h"
#include "main/emitter_managers.h"
#include "main/model_render.h"
#include "main/frame_counter.h"
#include "main/smoothed_value.h"
#include "particle_system.h"
extern "C" unsigned nx_newer;

static void nx_flag_quad(unsigned file,unsigned image,int x,int y,int z,
                         int width,int height,int u,int v,int row,int angle,int palette=-1,
                         int scaleX=0x80000,int scaleY=0x80000){
    NNSG3dResFileHeader *resource=FindSlotFileData(file);
    if(!resource)return;
    NNSG3dResTex *tex=NNS_G3dGetTex(resource);
    u32 texture,base;
    if(!tex || !TryReadTextureImageParam(tex,image,&texture) ||
       !TryReadTexturePaletteBase(tex,palette<0?image:palette,&base))return;
    NNS_G3dGeFlushBuffer();
    G3_LoadMtx43(&gViewMatrix);
    reg_G3_MTX_MODE=3;
    reg_G3_MTX_IDENTITY=0;
    reg_G3_MTX_MODE=2;
    reg_G3_POLYGON_ATTR=0x001f3880;
    reg_G3_TEXIMAGE_PARAM=texture;
    reg_G3_TEXPLTT_BASE=base;
    reg_G3_COLOR=0x7fff;
    int sine=FX_SinIdx((u16)angle),cosine=FX_CosIdx((u16)angle);
    reg_G3_MTX_TRANS=x;
    reg_G3_MTX_TRANS=y;
    reg_G3_MTX_TRANS=z;
    reg_G3_MTX_SCALE=scaleX;
    reg_G3_MTX_SCALE=scaleY;
    reg_G3_MTX_SCALE=0x1000;
    reg_G3_BEGIN_VTXS=1;
    for(unsigned i=0;i<4;i++){
        int right=i==0 || i==3,top=i<2;
        int dx=right*width,dy=top*height;
        int vx=(dx*cosine-dy*sine)>>7,vy=(dx*sine+dy*cosine)>>7;
        reg_G3_TEXCOORD=(right*u<<4)|((row+!top)*v<<20);
        reg_G3_VTX_16=(u16)vx|((u32)(u16)vy<<16);
        reg_G3_VTX_16=0;
    }
    reg_G3_END_VTXS=0;
}
