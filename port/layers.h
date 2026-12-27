#pragma once
#include "gpu2d.h"
enum { LAYER_BYTES=0x200000 };
typedef struct {
    unsigned left[12],right[12];
    bool black;
} LayerBounds;
void upload_layers(const FrameSnapshot *frame,void *dst,LayerBounds *bounds,bool room_edges);
