#include <switch.h>
#include <deko3d.h>
#include <string.h>

// The game renderer produces RGBA8 pixels. The Switch GPU uploads, scales and
// composites both displays using its 2D engine, with a single synchronized upload.
static DkDevice dev;
static DkQueue queue;
static DkCmdBuf cmd;
static DkSwapchain swap;
static DkMemBlock fbmem,texmem,upload,commands;
static DkImage fb[2],tex;
static DkImageView view[2],src;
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
void display_open(void){
    DkDeviceMaker dm;
    dkDeviceMakerDefaults(&dm);
    dev=dkDeviceCreate(&dm);
    fbmem=images(fb,view,2,1280,720,true);
    texmem=images(&tex,&src,1,256,384,false);
    const DkImage *list[]={fb,fb+1};
    DkSwapchainMaker sm;
    dkSwapchainMakerDefaults(&sm,dev,nwindowGetDefault(),list,2);
    swap=dkSwapchainCreate(&sm);
    upload=block(256*384*4,DkMemBlockFlags_CpuUncached);
    commands=block(65536,DkMemBlockFlags_CpuUncached);
    DkCmdBufMaker cm;
    dkCmdBufMakerDefaults(&cm,dev);
    cmd=dkCmdBufCreate(&cm);
    dkCmdBufAddMemory(cmd,commands,0,65536);
    DkQueueMaker qm;
    dkQueueMakerDefaults(&qm,dev);
    qm.flags=DkQueueFlags_Graphics;
    queue=dkQueueCreate(&qm);
}
void display_frame(const void*pixels,int layout){
    dkQueueWaitIdle(queue);
    int slot=dkQueueAcquireImage(queue,swap);
    memcpy(dkMemBlockGetCpuAddr(upload),pixels,256*384*4);
    dkCmdBufClear(cmd);
    DkCopyBuf copy={dkMemBlockGetGpuAddr(upload),0,0};
    DkImageRect full={0,0,0,256,384,1};
    dkCmdBufCopyBufferToImage(cmd,&copy,&src,&full,0);
    dkCmdBufBindRenderTarget(cmd,&view[slot],NULL);
    dkCmdBufClearColorFloat(cmd,0,0xf,0.015f,0.020f,0.03f,1);
    dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image);
    for(int i=0;i<2;i++){
        DkImageRect r={0,192*i,0,256,192,1};
        DkImageRect d;
        if(layout==2)d=(DkImageRect){400,360*i,0,480,360,1};
        else if(i==layout)d=(DkImageRect){0,0,0,960,720,1};
        else d=(DkImageRect){960,240,0,320,240,1};
        dkCmdBufBlitImage(cmd,&src,&r,&view[slot],&d,DkBlitFlag_FilterNearest,0);
    }
    dkQueueSubmitCommands(queue,dkCmdBufFinishList(cmd));
    dkQueuePresentImage(queue,swap,slot);
}
void display_close(void){
    dkQueueWaitIdle(queue);
    dkQueueDestroy(queue);
    dkCmdBufDestroy(cmd);
    dkSwapchainDestroy(swap);
    dkMemBlockDestroy(commands);
    dkMemBlockDestroy(upload);
    dkMemBlockDestroy(texmem);
    dkMemBlockDestroy(fbmem);
    dkDeviceDestroy(dev);
}
