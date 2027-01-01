#include <switch.h>
#include <deko3d.h>
#include <string.h>
#include "batch.h"
#include "settings.h"
#include "editor.h"
#include "layers.h"
enum { SPLIT_SCALE=5, MAX_W=SPLIT_WIDTH*SPLIT_SCALE, MAX_H=192*8, TARGET_H=MAX_H+192 };
_Static_assert(MAX_W>=342*8,"supersampled solo view must fit");
static DkMemBlock scene_mem,ui_mem,ui_upload;
static DkImage scene,ui;
static DkImageView target,panel;

// The graphics queue draws the 3D scene between two layers of DS pixels.
// A compute dispatch supplies both layers and the touch screen.
static DkDevice dev;
static DkQueue queue;
static DkCmdBuf cmd;
static struct {
    DkCmdBuf list;
    DkMemBlock commands,upload,geometry,texels,ui_upload;
    DkFence fence;
    bool submitted;
} ring[2];
static DkSwapchain swap;
static DkMemBlock fbmem,readback,upload;
static DkImage fb[3];
static DkImageView view[3];
static DkMemBlock pair_mem;
static DkImage pair_image;
static DkImageView pair_view;
static unsigned valid_views;
static DkMemBlock code, geometry, texels, zmem;
static DkImage zimage;
static DkImageView zview;
static DkShader vert,frag,modulate,layers,hud_shader;
extern const u8 scene_vert[],scene_frag[],scene_modulate[],scene_layers[],scene_hud[],scene_end[];
static DkMemBlock block(uint32_t n,uint32_t flags){
    DkMemBlockMaker m;
    dkMemBlockMakerDefaults(&m,dev,(n+4095)&~4095);
    m.flags=flags|DkMemBlockFlags_GpuCached;
    return dkMemBlockCreate(&m);
}
static DkMemBlock images(DkImage*i,DkImageView*v,int n,int w,int h,bool present){
    DkImageLayoutMaker m;
    dkImageLayoutMakerDefaults(&m,dev);
    m.flags=DkImageFlags_UsageRender|DkImageFlags_Usage2DEngine|(present?DkImageFlags_UsagePresent:0);
    m.format=DkImageFormat_RGBA8_Unorm;
    m.dimensions[0]=w;m.dimensions[1]=h;
    DkImageLayout l;
    dkImageLayoutInitialize(&l,&m);
    uint32_t mask=dkImageLayoutGetAlignment(&l)-1;
    uint32_t stride=(dkImageLayoutGetSize(&l)+mask)&~mask;
    DkMemBlock b=block(n*stride,DkMemBlockFlags_Image);
    for(int k=0;k<n;k++){
        dkImageInitialize(i+k,&l,b,k*stride);
        dkImageViewDefaults(v+k,i+k);
    }
    return b;
}
static void open_scene(void){
    u32 bytes=(uintptr_t)scene_end-(uintptr_t)scene_vert;
    code=block((bytes+DK_SHADER_CODE_UNUSABLE_SIZE+4095)&~4095,
               DkMemBlockFlags_Code|DkMemBlockFlags_CpuUncached);
    memcpy(dkMemBlockGetCpuAddr(code),scene_vert,bytes);
    DkShaderMaker sh;
    dkShaderMakerDefaults(&sh,code,0);
    dkShaderInitialize(&vert,&sh);
    dkShaderMakerDefaults(&sh,code,(uintptr_t)scene_frag-(uintptr_t)scene_vert);
    dkShaderInitialize(&frag,&sh);
    dkShaderMakerDefaults(&sh,code,(uintptr_t)scene_modulate-(uintptr_t)scene_vert);
    dkShaderInitialize(&modulate,&sh);
    dkShaderMakerDefaults(&sh,code,(uintptr_t)scene_layers-(uintptr_t)scene_vert);
    dkShaderInitialize(&layers,&sh);
    dkShaderMakerDefaults(&sh,code,(uintptr_t)scene_hud-(uintptr_t)scene_vert);
    dkShaderInitialize(&hud_shader,&sh);
    DkImageLayoutMaker lm;
    dkImageLayoutMakerDefaults(&lm,dev);
    lm.flags=DkImageFlags_UsageRender|DkImageFlags_HwCompression;
    lm.format=DkImageFormat_ZF32;
    lm.dimensions[0]=MAX_W;lm.dimensions[1]=TARGET_H;
    scene_mem=images(&scene,&target,1,MAX_W,TARGET_H,false);
    ui_mem=images(&ui,&panel,1,PANEL_W,PANEL_H,false);
    DkImageLayout l;
    dkImageLayoutInitialize(&l,&lm);
    zmem=block((dkImageLayoutGetSize(&l)+4095)&~4095,DkMemBlockFlags_Image);
    dkImageInitialize(&zimage,&l,zmem,0);
    dkImageViewDefaults(&zview,&zimage);
    gpu_enabled=dkShaderIsValid(&vert)&&dkShaderIsValid(&frag)&&dkShaderIsValid(&layers)&&dkShaderIsValid(&hud_shader);
}
static void scale_screen(int slot,int i,DkImageView *from,DkImageRect r){
    Screen b=screen_bounds(i);
    if(!b.w)return;
    if((fullscreen_course() || fullscreen_map()) && batch.width==256)b=(Screen){160,0,960,720};
    DkImageRect d={b.x,b.y,0,b.w,b.h,1};
    dkCmdBufBlitImage(cmd,from,&r,&view[slot],&d,
        option[FILTER]?DkBlitFlag_FilterLinear:DkBlitFlag_FilterNearest,0);
}
static void viewport(DkImageRect r){
    DkViewport vp={r.x,r.y,r.width,r.height,0,1};
    DkScissor sc={r.x,r.y,r.width,r.height};
    dkCmdBufSetViewports(cmd,0,&vp,1);
    dkCmdBufSetScissors(cmd,0,&sc,1);
}
// Draw only 16-pixel strips containing foreground. A map's 2D layer is
// almost entirely transparent except for the counters along its edges.
static LayerBounds bounds;
static void draw_foreground(unsigned scale){
    for(unsigned j=0;j<12;j++){
        unsigned left=bounds.left[j],right=bounds.right[j];
        if(right<=left)continue;
        DkScissor sc={left*scale,j*16*scale,(right-left)*scale,16*scale};
        dkCmdBufSetScissors(cmd,0,&sc,1);
        dkCmdBufDraw(cmd,DkPrimitive_Triangles,3,1,3,0);
    }
}
static void draw_scene(int slot,bool capture){
    const FrameSnapshot *f=video_snapshot();
    bool split=split_course && batch.top && batch.width==SPLIT_WIDTH && !capture;
    bool map=fullscreen_map() && batch.top && batch.width==342 && !capture;
    bool hud=map || split || (fullscreen_course() && batch.top && batch.width==342 && option[HUD]);
    bool only3d=capture && (f->io[0x67]&1);
    // Keep the 2D artwork in output space. Only the polygon pass needs
    // supersampling; its premultiplied RGBA resolves over the backdrop.
    bool wide=gpu_frame && batch.width==342 && (fullscreen_course() || map) && !capture;
    if(hud){
        for(int i=0;i<3;i++){
            GpuVertex v=batch.vertices[6+i];
            v.s*=1280.f/256;v.t*=(split?360.f:720.f)/192;
            v.bright=split?(0x80000000u|(split_eye<<16)):option[STARS]|(option[LIVES]<<1);
            if(!split && f->party_lives){
                v.bright|=16|(option[LIVES]?4:0);
                v.kind=f->party_lives;
            }
            if(map){
                v.bright=8;
                v.kind=f->map;
            }
            if(split){
                v.format=batch.width;
                v.attr=SPLIT_TOP;
                v.kind=split_marker;
            }
            batch.vertices[batch.count+i]=v;
        }
    }
    u32 vb=(batch.count+(hud?3:0))*sizeof(GpuVertex),pb=batch.used*4;
    memcpy(dkMemBlockGetCpuAddr(geometry),batch.vertices,vb);
    u32 first=2*batch.width*192+PIXELS;
    memcpy((uint32_t*)dkMemBlockGetCpuAddr(texels)+first,batch.pixels+first,pb-first*4);
    upload_layers(f,dkMemBlockGetCpuAddr(upload),&bounds,wide && !map && option[ROOM_EDGES]);
    const DkShader *compute=&layers;
    dkCmdBufBindShaders(cmd,DkStageFlag_Compute,&compute,1);
    dkCmdBufBindStorageBuffer(cmd,DkStage_Compute,0,dkMemBlockGetGpuAddr(upload),LAYER_BYTES);
    dkCmdBufBindStorageBuffer(cmd,DkStage_Compute,1,dkMemBlockGetGpuAddr(texels),pb);
    dkCmdBufDispatchCompute(cmd,(batch.width+15)/16,24,2);
    dkCmdBufBarrier(cmd,DkBarrier_Primitives,DkInvalidateFlags_Shader);
    int scale=gpu_frame && !capture?option[SCALE]:1;
    // At 4x the widened map already covers 1368x768. Limit overdraw
    // from the overlapping terrain and scenery without changing courses.
    if(map && scale>4)scale=4;
    if(split && scale>SPLIT_SCALE)scale=SPLIT_SCALE;
    DkImageRect main={0,0,0,batch.width*scale,192*scale,1};
    DkImageRect sub={0,MAX_H,0,256,192,1};
    dkCmdBufBindRenderTarget(cmd,&target,&zview);
    viewport(main);
    dkCmdBufClearColorFloat(cmd,0,15,0,0,0,(only3d||wide)?0:1);
    dkCmdBufClearDepthStencil(cmd,true,1,0,0);
    const DkShader *pipeline[]={&vert,&frag};
    dkCmdBufBindShaders(cmd,DkStageFlag_GraphicsMask,pipeline,2);
    dkCmdBufBindStorageBuffer(cmd,DkStage_Vertex,0,dkMemBlockGetGpuAddr(geometry),vb);
    dkCmdBufBindStorageBuffer(cmd,DkStage_Fragment,0,dkMemBlockGetGpuAddr(texels),pb);
    DkRasterizerState rs;
    dkRasterizerStateDefaults(&rs);
    rs.cullMode=DkFace_None;
    dkCmdBufBindRasterizerState(cmd,&rs);
    DkColorWriteState cw;
    dkColorWriteStateDefaults(&cw);
    dkCmdBufBindColorWriteState(cmd,&cw);
    DkColorState color;
    dkColorStateDefaults(&color);
    dkCmdBufBindColorState(cmd,&color);
    DkDepthStencilState depth;
    dkDepthStencilStateDefaults(&depth);
    depth.depthTestEnable=depth.depthWriteEnable=0;
    dkCmdBufBindDepthStencilState(cmd,&depth);
    if(!fullscreen_course() && !map){
        viewport(sub);
        dkCmdBufDraw(cmd,DkPrimitive_Triangles,3,1,6,0);
    }
    viewport(main);
    if(!wide && !only3d && (!bounds.black || batch.vertices[0].bright>>14==1))
        dkCmdBufDraw(cmd,DkPrimitive_Triangles,3,1,0,0);
    depth.depthTestEnable=depth.depthWriteEnable=1;
    dkCmdBufBindDepthStencilState(cmd,&depth);
    bool simple=dkShaderIsValid(&modulate) && !(batch.vertices[0].bright>>14);
    for(unsigned i=9;simple && i<batch.count;i+=3){
        const GpuVertex *v=&batch.vertices[i];
        simple=(v->format&0x1c000000) && !(v->attr&48);
    }
    if(simple){
        pipeline[1]=&modulate;
        dkCmdBufBindShaders(cmd,DkStageFlag_GraphicsMask,pipeline,2);
    }
    if(batch.opaque>9)dkCmdBufDraw(cmd,DkPrimitive_Triangles,batch.opaque-9,1,9,0);
    DkBlendState blend;
    dkBlendStateDefaults(&blend);
    if(wide)blend.dstAlphaBlendFactor=DkBlendFactor_InvSrcAlpha;
    dkColorStateSetBlendEnable(&color,0,true);
    dkCmdBufBindColorState(cmd,&color);
    dkCmdBufBindBlendState(cmd,0,&blend);
    depth.depthWriteEnable=0;
    dkCmdBufBindDepthStencilState(cmd,&depth);
    unsigned water=wide && !map && scale>4?batch_water_start():batch.count;
    if(water>batch.opaque)
        dkCmdBufDraw(cmd,DkPrimitive_Triangles,water-batch.opaque,1,batch.opaque,0);
    depth.depthTestEnable=0;
    dkCmdBufBindDepthStencilState(cmd,&depth);
    if(simple){
        pipeline[1]=&frag;
        dkCmdBufBindShaders(cmd,DkStageFlag_GraphicsMask,pipeline,2);
    }
    if(gpu_frame && !only3d && !wide)draw_foreground(scale);
    if(capture){
        dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image);
        DkCopyBuf dst={dkMemBlockGetGpuAddr(readback),0,0};
        dkCmdBufCopyImageToBuffer(cmd,&target,&main,&dst,0);
    }
    dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image);
    dkCmdBufBindRenderTarget(cmd,&view[slot],NULL);
    viewport((DkImageRect){0,0,0,1280,720,1});
    if(hud && !map){
        const unsigned at=LAYER_BYTES;
        u8 *data=(u8*)dkMemBlockGetCpuAddr(upload)+at;
        memcpy(data,f->life_tiles,sizeof f->life_tiles);
        memcpy(data+2048,&f->party_icons,4);
        dkCmdBufBindStorageBuffer(cmd,DkStage_Fragment,1,dkMemBlockGetGpuAddr(upload)+at,sizeof f->life_tiles+sizeof(ReserveArt));
    }
    if(!split)valid_views=0;
    if(split){
        // The game updates both players every tick and draws one camera.
        // Retain the other half independently of the swapchain image.
        DkImageRect half={0,360*split_eye,0,1280,360,1};
        // Keep every row below the repositioned HUD, including the floor.
        main.y=SPLIT_TOP*scale;
        main.height=SPLIT_HEIGHT*scale;
        dkCmdBufBlitImage(cmd,&target,&main,&pair_view,&half,
            option[FILTER]?DkBlitFlag_FilterLinear:0,0);
        dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image);
        dkCmdBufBindRenderTarget(cmd,&pair_view,NULL);
        viewport(half);
        pipeline[1]=&hud_shader;
        dkCmdBufBindShaders(cmd,DkStageFlag_GraphicsMask,pipeline,2);
        dkCmdBufDraw(cmd,DkPrimitive_Triangles,3,1,batch.count,0);
        dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image);
        dkCmdBufBindRenderTarget(cmd,&view[slot],NULL);
        viewport((DkImageRect){0,0,0,1280,720,1});
        valid_views|=1u<<split_eye;
        dkCmdBufClearColorFloat(cmd,0,15,0.015f,0.020f,0.03f,1);
        dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image);
        if(valid_views==3)half=(DkImageRect){0,0,0,1280,720,1};
        dkCmdBufBlitImage(cmd,&pair_view,&half,&view[slot],&half,0,0);
    }else if(wide){
        DkImageRect screen={0,0,0,1280,720,1};
        dkColorStateSetBlendEnable(&color,0,false);
        dkCmdBufBindColorState(cmd,&color);
        dkCmdBufDraw(cmd,DkPrimitive_Triangles,3,1,0,0);
        dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image);
        dkCmdBufBlitImage(cmd,&target,&main,&view[slot],&screen,
            DkBlitFlag_ModePremultBlend | (option[FILTER]?DkBlitFlag_FilterLinear:0),0xffffffffu);
        dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image);
        dkColorStateSetBlendEnable(&color,0,true);
        dkCmdBufBindColorState(cmd,&color);
        // Same texture scroll and alpha, after the 3D resolve but below
        // the foreground tiles, counters and HUD.
        if(water<batch.count)
            dkCmdBufDraw(cmd,DkPrimitive_Triangles,batch.count-water,1,water,0);
        // Centre exactly 256 x 192 DS pixels in 960 x 720. The remaining
        // background spans the full width, including fractional edge texels.
        DkViewport vp={-1.25f,0,1282.5f,720,0,1};
        dkCmdBufSetViewports(cmd,0,&vp,1);
        dkCmdBufDraw(cmd,DkPrimitive_Triangles,3,1,3,0);
        dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image);
    }else{
        dkCmdBufClearColorFloat(cmd,0,15,0.015f,0.020f,0.03f,1);
        dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image);
        if(home_menu.step && !menu && !editor_active){
            DkImageRect live={0,0,0,1280,720,1};
            dkCmdBufBlitImage(cmd,&target,batch.top?&main:&sub,&view[slot],&live,
                option[FILTER]?DkBlitFlag_FilterLinear:0,0);
        }else{
            scale_screen(slot,batch.top?0:1,&target,main);
            scale_screen(slot,batch.top?1:0,&target,sub);
        }
    }
    if(hud && !split){
        dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image);
        pipeline[1]=&hud_shader;
        dkCmdBufBindShaders(cmd,DkStageFlag_GraphicsMask,pipeline,2);
        viewport((DkImageRect){0,0,0,1280,720,1});
        int players=(f->party_lives>>24)&7;
        // The Mega Mushroom destruction meter occupies the same central area.
        int n=map?(f->map>=3?2:1):(f->giant?3:4);
        for(int i=0;i<n;i++){
            int id=map?HUD_MAP_LIFE+i:i;
            Screen src=hud_source(id,players),dst=hud_bounds(id,players);
            if(!dst.w)continue;
            float sx=(float)dst.w/src.w,sy=(float)dst.h/src.h;
            DkViewport vp={dst.x-src.x*sx,dst.y-src.y*sy,1280*sx,720*sy,0,1};
            DkScissor clip={dst.x,dst.y,dst.w,dst.h};
            dkCmdBufSetViewports(cmd,0,&vp,1);
            dkCmdBufSetScissors(cmd,0,&clip,1);
            dkCmdBufDraw(cmd,DkPrimitive_Triangles,3,1,batch.count,0);
        }
        dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image);
    }
}
void display_open(void){
    DkDeviceMaker dm;
    dkDeviceMakerDefaults(&dm);
    dm.flags|=DkDeviceFlags_DepthMinusOneToOne;
    dev=dkDeviceCreate(&dm);
    open_scene();
    fbmem=images(fb,view,3,1280,720,true);
    pair_mem=images(&pair_image,&pair_view,1,1280,720,false);
    readback=block(PIXELS*4,DkMemBlockFlags_CpuUncached);
    const DkImage *list[]={fb,fb+1,fb+2};
    DkSwapchainMaker sm;
    dkSwapchainMakerDefaults(&sm,dev,nwindowGetDefault(),list,3);
    swap=dkSwapchainCreate(&sm);
    for(int i=0;i<2;i++){
        ring[i].geometry=block(sizeof batch.vertices,DkMemBlockFlags_CpuUncached);
        ring[i].texels=block(sizeof batch.pixels,DkMemBlockFlags_CpuUncached);
        ring[i].ui_upload=block(PANEL_W*PANEL_H*4,DkMemBlockFlags_CpuUncached);
        size_t art=LAYER_BYTES+sizeof(video_snapshot()->life_tiles);
        ring[i].upload=block(art+sizeof(ReserveArt),DkMemBlockFlags_CpuUncached);
        reserve_art((ReserveArt*)((u8*)dkMemBlockGetCpuAddr(ring[i].upload)+art));
        ring[i].commands=block(65536,DkMemBlockFlags_CpuUncached);
        DkCmdBufMaker cm;
        dkCmdBufMakerDefaults(&cm,dev);
        ring[i].list=dkCmdBufCreate(&cm);
        dkCmdBufAddMemory(ring[i].list,ring[i].commands,0,65536);
    }
    DkQueueMaker qm;
    dkQueueMakerDefaults(&qm,dev);
    qm.flags=DkQueueFlags_Graphics|DkQueueFlags_Compute;
    queue=dkQueueCreate(&qm);
}
static void composite(int slot,uint32_t *pixels,int h,DkImageRect r,DkImageRect d,bool alpha){
    memcpy(dkMemBlockGetCpuAddr(ui_upload),pixels,PANEL_W*h*4);
    DkCopyBuf copy={dkMemBlockGetGpuAddr(ui_upload),0,0};
    DkImageRect all={0,0,0,PANEL_W,h,1};
    dkCmdBufCopyBufferToImage(cmd,&copy,&panel,&all,0);
    dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image);
    dkCmdBufBlitImage(cmd,&panel,&r,&view[slot],&d,alpha?DkBlitFlag_ModeAlphaBlend:0,255);
}
static void overlay(int slot){
    static uint32_t bitmap[PANEL_W*PANEL_H];
    bool hud=fullscreen_course() && option[HUD];
    if(menu || home_menu.step || editor_active){
        if(editor_active)editor_draw(bitmap);
        else if(!menu)home_draw(bitmap);
        else settings_draw(bitmap);
        DkImageRect r={0,0,0,1280,720,1};
        if(!menu && !editor_active)r=(DkImageRect){896,0,0,384,464,1};
        composite(slot,bitmap,r.height,r,r,!editor_active && (!menu || !party_select.mode));
        return;
    }
    unsigned hint=fullscreen_map() && map_active>=2?(map_active==2?1:2):0;
    Screen help=hud_bounds(HUD_HINT,0);
    if(!help.w)hint=0;
    if(option[FPS] || hint){
        int x=option[CORNER]&1?1172:12;
        int y=option[CORNER]&2?676:12;
        if(fullscreen_course()){
            if(hud && (option[CORNER]&1) && y>500)y=550;
            if(hud && y<100)y=video_snapshot()->party_lives && x<256?252:72;
        }else if(fullscreen_map()){
            y=y<100?122:510;
        }else if(versus_mode==1 && course_active){x=12;y=312;}
        else if(option[LAYOUT]<2 && !(option[CORNER]&1))x=972;
        static int previous=-1;
        static uint32_t counter[PANEL_W*32];
        static unsigned last_hint;
        if(fps!=previous || last_hint!=hint){settings_draw(counter);previous=fps;last_hint=hint;}
        DkImageRect r={0,0,0,96,32,1},d={x,y,0,96,32,1};
        if(hint){
            DkImageRect src={100,0,0,320,32,1},dst={help.x,help.y,0,help.w,help.h,1};
            composite(slot,counter,32,src,dst,true);
            if(option[FPS])dkCmdBufBlitImage(cmd,&panel,&r,&view[slot],&d,0,255);
        }else composite(slot,counter,32,r,d,false);
    }
}
void display_frame(const void*pixels){
    // CPU writes only to a retired frame. The GPU can finish the previous
    // scene while the CPU submits the next one.
    static unsigned cursor;
    typeof(ring[0]) *entry=&ring[cursor++&1];
    if(entry->submitted)dkFenceWait(&entry->fence,-1);
    cmd=entry->list;
    geometry=entry->geometry;
    texels=entry->texels;
    ui_upload=entry->ui_upload;
    upload=entry->upload;
    int slot=dkQueueAcquireImage(queue,swap);
    dkCmdBufClear(cmd);
    (void)pixels;
    bool capture=!menu && (video_snapshot()->io[0x67]&128);
    // Cache the pipe overlay, never the animated scene beneath it.
    static PartySelect drawn;
    static HomeMenu title;
    bool home=!menu && home_menu.step && !editor_active;
    bool opaque=!capture && menu && party_select.mode;
    if(!opaque)draw_scene(slot,capture);
    if(home || opaque){
        if(home?memcmp(&title,&home_menu,sizeof title):memcmp(&drawn,&party_select,sizeof drawn)){
            overlay(slot);
            title=home?home_menu:(HomeMenu){0};
            drawn=home?(PartySelect){0}:party_select;
        }else{
            DkImageRect r=home?(DkImageRect){896,0,0,384,464,1}:(DkImageRect){0,0,0,PANEL_W,PANEL_H,1};
            dkCmdBufBlitImage(cmd,&panel,&r,&view[slot],&r,home?DkBlitFlag_ModeAlphaBlend:0,255);
        }
    }else{
        drawn.mode=0;
        title.step=0;
        if(menu||editor_active||option[FPS]||fullscreen_map())overlay(slot);
    }
    dkQueueSubmitCommands(queue,dkCmdBufFinishList(cmd));
    dkQueueSignalFence(queue,&entry->fence,true);
    entry->submitted=true;
    if(capture){
        dkQueueFlush(queue);
        dkFenceWait(&entry->fence,-1);
        const uint32_t *data=dkMemBlockGetCpuAddr(readback);
        gpu2d_capture(video_snapshot(),data,data);
    }
    dkQueuePresentImage(queue,swap,slot);
}
void display_close(void){
    dkQueueWaitIdle(queue);
    dkQueueDestroy(queue);
    for(int i=0;i<2;i++){
        dkCmdBufDestroy(ring[i].list);
        dkMemBlockDestroy(ring[i].commands);
        dkMemBlockDestroy(ring[i].upload);
        dkMemBlockDestroy(ring[i].ui_upload);
        dkMemBlockDestroy(ring[i].geometry);
        dkMemBlockDestroy(ring[i].texels);
    }
    dkSwapchainDestroy(swap);
    dkMemBlockDestroy(readback);
    dkMemBlockDestroy(fbmem);
    dkMemBlockDestroy(pair_mem);
    dkMemBlockDestroy(scene_mem);
    dkMemBlockDestroy(ui_mem);
    dkMemBlockDestroy(zmem);
    dkMemBlockDestroy(code);
    dkDeviceDestroy(dev);
}
