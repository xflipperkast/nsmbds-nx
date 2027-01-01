#pragma once
#include "gx.h"
#include "../arena.h"

enum { PIXELS=256*192, MAX_TEXELS=2048*1024 };
typedef struct {
    float x,y,z,w, s,t;
    uint32_t color,attr,format,offset,bright,kind;
} GpuVertex;
_Static_assert(sizeof(GpuVertex)==48,"shader stride");

typedef struct {
    GpuVertex vertices[GX_MAX_POLYGONS*6+12];
    uint32_t pixels[MAX_TEXELS];
    unsigned count,opaque,used,width;
    bool top;
} GpuBatch;
extern GpuBatch batch;
// Ordinary textured and solid polygons can share the same shader. Decal,
// toon, shadow and master brightness still need the full scene shader.
static inline bool batch_can_modulate(void){
    if(batch.vertices[0].bright>>14)return false;
    for(unsigned i=9;i<batch.count;i+=3)
        if(batch.vertices[i].attr&48)return false;
    return true;
}
extern bool gpu_enabled, gpu_frame;
extern bool wide_course;
extern bool wide_title;
extern bool split_course;
extern const uint16_t *split_tiles;
void video_lines(unsigned course,const uint32_t *scroll);
unsigned batch_water_start(void);
bool batch_prepare(const Gx3dFrame *g, bool top, uint16_t brightness);
