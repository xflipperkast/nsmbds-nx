// Software rasteriser for the host test build's 3D polygon lists at 256x192. Supports near-plane clipping, depth
// buffering, perspective-correct texturing and colours, modulate/decal, and opaque then translucent polygons.
#include "port.h"
#include "gpu2d.h"
#include "tex.h"
#include "batch.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct V {
    float x, y, z, w, s, t, r, g, b;
} V;

typedef struct TexEntry {
    uint32_t teximage, pltt;
    uint32_t *texels;
} TexEntry;

static TexEntry s_cache[512];
static int s_cache_count;
static const uint32_t *s_textures[GX_MAX_POLYGONS];
static unsigned offsets[GX_MAX_POLYGONS];
static unsigned texel_cursor;
static bool texture_overflow;
GpuBatch batch;
bool gpu_enabled, gpu_frame;
bool wide_course,split_course,wide_title;

static uint32_t toon_rgb(uint16_t c) {
    return (c&31)*255/31 | (((c>>5)&31)*255/31)<<8 | (((c>>10)&31)*255/31)<<16;
}

static const uint32_t *texture(const VramMap *map, const uint8_t *vram, uint32_t teximage, uint32_t pltt) {
    if (!(teximage & (7u << 26))) return NULL;
    uint32_t key = teximage & 0x3fffffff;
    for (int i = 0; i < s_cache_count; i++) {
        if (s_cache[i].teximage == key && s_cache[i].pltt == pltt) {
            return s_cache[i].texels;
        }
    }
    if (s_cache_count == 512) {
        return NULL;
    }
    uint32_t w = TEX_WIDTH(teximage), h = TEX_HEIGHT(teximage);
    // Decode directly behind the three screen layers. Nothing from the
    // preceding frame is reused, including when VRAM or palettes change.
    bool fits=w*h<=MAX_TEXELS-texel_cursor;
    uint32_t *t = fits ? batch.pixels+texel_cursor : malloc(w*h*4);
    if (!t || !tex_decode(map, vram, teximage, pltt, t)) {
        if(!fits)free(t);
        return NULL;
    }
    if(fits)texel_cursor+=w*h;
    else texture_overflow=true;
    s_cache[s_cache_count].teximage = key;
    s_cache[s_cache_count].pltt = pltt;
    s_cache[s_cache_count].texels = t;
    s_cache_count++;
    return t;
}

static void cache_clear(void) {
    if(texture_overflow)for(int i=0;i<s_cache_count;i++){
        uintptr_t address=(uintptr_t)s_cache[i].texels;
        if(address-(uintptr_t)batch.pixels>=sizeof batch.pixels)free(s_cache[i].texels);
    }
    texture_overflow=false;
    s_cache_count = 0;
}

#ifndef __SWITCH__
static float s_depth[256 * 192];

static uint32_t sample(const uint32_t *tex, uint32_t teximage, float s, float t) {
    int w = (int) TEX_WIDTH(teximage), h = (int) TEX_HEIGHT(teximage);
    int u = (int) floorf(s / 16.0f), v = (int) floorf(t / 16.0f);
    if (teximage & (1u << 16)) {
        if (teximage & (1u << 18)) {
            int p = u & (2 * w - 1);
            u = p >= w ? 2 * w - 1 - p : p;
        } else {
            u &= w - 1;
        }
    } else {
        u = u < 0 ? 0 : u >= w ? w - 1 : u;
    }
    if (teximage & (1u << 17)) {
        if (teximage & (1u << 19)) {
            int p = v & (2 * h - 1);
            v = p >= h ? 2 * h - 1 - p : p;
        } else {
            v &= h - 1;
        }
    } else {
        v = v < 0 ? 0 : v >= h ? h - 1 : v;
    }
    return tex[v * w + u];
}

static void raster_triangle(const Gx3dFrame *frame, const V *a, const V *b, const V *c, const GxPolygon *p, const uint32_t *tex,
                            uint32_t *out, bool translucent_pass, int first, int end) {
    float area = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
    if (fabsf(area) < 1e-6f) return;
    int minx = (int) floorf(fminf(a->x, fminf(b->x, c->x))), maxx = (int) ceilf(fmaxf(a->x, fmaxf(b->x, c->x)));
    int miny = (int) floorf(fminf(a->y, fminf(b->y, c->y))), maxy = (int) ceilf(fmaxf(a->y, fmaxf(b->y, c->y)));
    if (minx < 0) minx = 0;
    if (miny < first) miny = first;
    if (maxx > 255) maxx = 255;
    if (maxy >= end) maxy = end - 1;
    if (miny > maxy || minx > maxx) return;
    uint32_t alpha = (p->attr >> 16) & 31;
    if (alpha == 0) alpha = 31; // wireframe drawn solid here
    uint32_t mode = (p->attr >> 4) & 3;
    if (mode == 3) return; // Shadow stencil is unsupported.
    bool depth_equal = p->attr & (1u << 14);
    bool update_depth = !translucent_pass || (p->attr & (1u << 11));
    for (int y = miny; y <= maxy; y++) {
        for (int x = minx; x <= maxx; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float w0 = ((b->x - px) * (c->y - py) - (b->y - py) * (c->x - px)) / area;
            float w1 = ((c->x - px) * (a->y - py) - (c->y - py) * (a->x - px)) / area;
            float w2 = 1.0f - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            float z = w0 * a->z + w1 * b->z + w2 * c->z;
            float *dz = &s_depth[y * 256 + x];
            if (depth_equal ? fabsf(z - *dz) > 1e-4f : z >= *dz) continue;
            // Perspective-correct attributes (x/y/z are already divided; w holds 1/w).
            float iw = w0 * a->w + w1 * b->w + w2 * c->w;
            float k0 = w0 * a->w / iw, k1 = w1 * b->w / iw, k2 = w2 * c->w / iw;
            float r = k0 * a->r + k1 * b->r + k2 * c->r;
            float g = k0 * a->g + k1 * b->g + k2 * c->g;
            float bl = k0 * a->b + k1 * b->b + k2 * c->b;
            uint32_t cr = (uint32_t) (r * 255 / 31), cg = (uint32_t) (g * 255 / 31), cb = (uint32_t) (bl * 255 / 31);
            if(mode==2 && !(frame->disp3dcnt&2)){
                unsigned index=(unsigned)fminf(31.f,fmaxf(0.f,r+0.0001f));
                uint32_t rgb=toon_rgb(frame->toon_table[index]);
                cr=rgb&255; cg=(rgb>>8)&255; cb=rgb>>16;
            }
            uint32_t ca = alpha;
            if (tex) {
                float s = k0 * a->s + k1 * b->s + k2 * c->s, t = k0 * a->t + k1 * b->t + k2 * c->t;
                uint32_t texel = sample(tex, p->teximage, s, t);
                uint32_t ta = texel >> 24;
                if (ta == 0) continue;
                uint32_t tr = texel & 255, tg = (texel >> 8) & 255, tb = (texel >> 16) & 255;
                if (mode == 1) { // decal
                    cr = (tr * ta + cr * (31 - ta)) / 31;
                    cg = (tg * ta + cg * (31 - ta)) / 31;
                    cb = (tb * ta + cb * (31 - ta)) / 31;
                } else {
                    cr = cr * tr / 255;
                    cg = cg * tg / 255;
                    cb = cb * tb / 255;
                    ca = ca * ta / 31;
                }
            }
            uint32_t *o = &out[y * 256 + x];
            if (ca < 31 && (*o >> 24)) {
                uint32_t d = *o;
                cr = (cr * ca + (d & 255) * (31 - ca)) / 31;
                cg = (cg * ca + ((d >> 8) & 255) * (31 - ca)) / 31;
                cb = (cb * ca + ((d >> 16) & 255) * (31 - ca)) / 31;
                uint32_t da = d >> 24;
                ca = ca > da ? ca : da;
            }
            if (update_depth) *dz = z;
            *o = cr | cg << 8 | cb << 16 | ca << 24;
        }
    }
}

// Clips a polygon to z >= -w (the near plane), in clip space.
static int clip_near(const V *in, int n, V *out) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        const V *a = &in[i], *b = &in[(i + 1) % n];
        float da = a->z + a->w, db = b->z + b->w;
        if (da >= 0) out[m++] = *a;
        if ((da >= 0) != (db >= 0)) {
            float t = da / (da - db);
            V v;
            float *pv = &v.x;
            const float *pa = &a->x, *pb = &b->x;
            for (int k = 0; k < 9; k++) pv[k] = pa[k] + (pb[k] - pa[k]) * t;
            out[m++] = v;
        }
    }
    return m;
}

// Decode each visible texture once before sharing read-only data across rows.
#endif
static unsigned render_width(bool top){
    if(wide_title && top)return 342;
    return wide_course && top ? (split_course?SPLIT_WIDTH:342) : 256;
}
void prepare_textures(const Gx3dFrame *frame, const FrameSnapshot *f) {
    VramMap map;
    vram_map_build(&map, f->vramcnt);
    cache_clear();
    texel_cursor=2*render_width(gpu2d_engine_a_on_top(f))*192+PIXELS;
    for (uint32_t i = 0; i < frame->polygon_count; i++) {
        const GxPolygon *p = &frame->polygons[i];
        if (p->hidden) continue;
        s_textures[i] = (frame->disp3dcnt & 1) ? texture(&map, f->vram, p->teximage, p->pltt) : NULL;
    }
}

// Leaves and castle embers repeat across the screen. Bound the visible
// texels in disjoint cells and clip each repetition at its UV seams.
typedef struct { int l,t,r,b; } ParticleRect;
typedef struct { const uint32_t *pixels; int count; ParticleRect rect[16]; } ParticleSheet;
static ParticleSheet particles[6];
static unsigned sheets;

static bool particle_grid(const GpuVertex *v,unsigned remaining){
    unsigned fmt=v->format&0x3fff0000,attr=v->attr&0x1fffff;
    bool leaves=attr==0x198080 && fmt==0x05c30000;
    bool embers=attr==0x1e8080 && (fmt==0x2a430000 || fmt==0x2ac30000);
    if(!leaves && !embers)return false;
    int height=TEX_HEIGHT(v->format);
    if(v[2].s-v->s!=128 || (v[2].t-v->t!=height && !(leaves && v[2].t-v->t==128)) ||
       v->x!=v[1].x || v->y!=v[3].y || v[2].x!=v[3].x || v[2].y!=v[1].y ||
       v->s!=v[1].s || v->t!=v[3].t || v[2].s!=v[3].s || v[2].t!=v[1].t)return false;
    for(int i=1;i<4;i++)
        if(v[i].w!=v->w || v[i].z!=v->z || v[i].color!=v->color)return false;
    const uint32_t *pixels=batch.pixels+v->offset;
    unsigned n=0;
    while(n<sheets && particles[n].pixels!=pixels)n++;
    if(n==sizeof particles/sizeof particles[0])return false;
    ParticleSheet *sheet=particles+n;
    if(n==sheets){
        sheets++;
        sheet->pixels=pixels;
        sheet->count=0;
        for(int y=0;y<height;y+=16)for(int x=0;x<128;x+=16){
            ParticleRect a={128,height,0,0};
            for(int j=y;j<y+16;j++)for(int i=x;i<x+16;i++){
                if(!(pixels[j*128+i]>>24))continue;
                if(i<a.l)a.l=i;
                if(j<a.t)a.t=j;
                if(i>=a.r)a.r=i+1;
                if(j>=a.b)a.b=j+1;
            }
            if(a.r){
                if(sheet->count==16){sheet->count=17;return false;}
                sheet->rect[sheet->count++]=a;
            }
        }
    }
    if(sheet->count>16 || batch.count+6*(remaining+6*sheet->count)>GX_MAX_POLYGONS*6+9)return false;
    float dx=(v[2].x-v->x)/128,dy=(v[2].y-v->y)/(v[2].t-v->t);
    for(int y=(int)floorf(v->t/height)*height;y<v[2].t;y+=height)
    for(int x=(int)floorf(v->s/128)*128;x<v[2].s;x+=128)
    for(int i=0;i<sheet->count;i++){
        ParticleRect a=sheet->rect[i];
        float l=fmaxf(v->s,x+a.l),r=fminf(v[2].s,x+a.r);
        float t=fmaxf(v->t,y+a.t),b=fminf(v[2].t,y+a.b);
        if(l>=r || t>=b)continue;
        GpuVertex *out=batch.vertices+batch.count;
        for(int k=0;k<4;k++){
            GpuVertex p=*v;
            p.s=k>=2?r:l;
            p.t=k==1 || k==2?b:t;
            p.x=v->x+dx*(p.s-v->s);
            p.y=v->y+dy*(p.t-v->t);
            out[k==3?5:k]=p;
        }
        out[3]=out[0];
        out[4]=out[2];
        batch.count+=6;
    }
    return true;
}

// The last two underwater light grids are translucent A5I3 sheets.
// Draw them at output resolution only if nothing opaque can cover them.
// Keep the original draw order and depth test for every other batch.
unsigned batch_water_start(void){
    unsigned first=batch.count,layers=0;
    while(first>batch.opaque){
        const GpuVertex *v=&batch.vertices[first-3];
        unsigned id=v->attr>>24,style=v->attr&0xffffff;
        if((id!=10 && id!=11) || (style!=0x168080 && style!=0x1e8080) ||
           (v->format&0x3fff0000)!=0x1a430000)break;
        for(int i=0;i<3;i++){
            if(v[i].w<=0 || v[i].z> -0.98f*v[i].w)return batch.count;
        }
        layers|=1u<<(id-10);
        first-=3;
    }
    if(layers!=3)return batch.count;
    for(unsigned i=9;i<batch.opaque;i++){
        const GpuVertex *v=&batch.vertices[i];
        if(v->w<=0 || v->z<= -0.98f*v->w)return batch.count;
    }
    return first;
}

// Three full-screen triangles provide the background, foreground and
// independent second screen. Polygon lists start at vertex nine.
bool batch_prepare(const Gx3dFrame *g, bool top, uint16_t brightness) {
    batch.top=top;
    sheets=0;
    batch.count=9;
    batch.width=render_width(top);
    if(texture_overflow)return false;
    batch.used=texel_cursor;
    // All screen layers and decoded textures are multiples of 32 texels.
    // The upper half of bright carries the table offset in 32-texel units.
    unsigned toon_base=0;
    for(int k=0;k<3;k++){
        for(int i=0;i<3;i++){
            float s=i==1?2:0, t=i==2?2:0;
            batch.vertices[k*3+i]=(GpuVertex){
                .x=2*s-1,.y=1-2*t,.w=1,.s=s*(k==2?256:batch.width),.t=t*192,
                .format=k==2?256:batch.width,.offset=k*batch.width*192,.kind=k+1,.bright=k==2?0:brightness};
        }
    }
    for(unsigned i=0;i<g->polygon_count;i++){
        const GxPolygon *p=g->polygons+i;
        if(p->hidden || !s_textures[i])continue;
        offsets[i]=s_textures[i]-batch.pixels;
    }
    for(int pass=0;pass<2;pass++){
        for(unsigned i=0;i<g->polygon_count;i++){
            const GxPolygon *p=g->polygons+i;
            if(p->hidden || ((p->attr>>4)&3)==3)continue;
            unsigned a=(p->attr>>16)&31, fmt=(p->teximage>>26)&7;
            if(!a)a=31;
            if((a<31 || fmt==1 || fmt==6)!=pass)continue;
            unsigned light=brightness;
            if((p->attr&48)==32 && !(g->disp3dcnt&2)){
                if(!toon_base){
                    if(batch.used>MAX_TEXELS-32 || (batch.used&31))return false;
                    toon_base=batch.used;
                    for(unsigned j=0;j<32;j++)batch.pixels[batch.used++]=toon_rgb(g->toon_table[j]);
                }
                light|=(toon_base>>5)<<16;
            }
            const uint8_t *vp=p->viewport;
            float width=(vp[2]-vp[0]+1)/256.f, height=(vp[3]-vp[1]+1)/192.f;
            GpuVertex v[4];
            for(unsigned k=0;k<p->count;k++){
                const GxVertex *src=g->vertices+p->first+k;
                float w=src->w/4096.f;
                v[k]=(GpuVertex){
                    width*src->x/4096.f+(width+vp[0]/128.f-1)*w,
                    height*src->y/4096.f+(height+vp[1]/96.f-1)*w,
                    src->z/4096.f,w,src->s/16.f,src->t/16.f,
                    (src->r*255u/31) | (src->g*255u/31)<<8 | (src->b*255u/31)<<16 | (a*255u/31)<<24,
                    p->attr,s_textures[i]?p->teximage:0,offsets[i],light,0};
                v[k].x*=256.f/batch.width;
                // Keep the title actors aligned with the left-anchored logo.
                if(wide_title && top)v[k].x-=w*(86.f/342.f);
            }
            if(pass && p->count==4 && particle_grid(v,g->polygon_count-i-1))continue;
            static const unsigned index[]={0,1,2,0,2,3};
            for(unsigned k=0;k<(p->count==3?3:6);k++)batch.vertices[batch.count++]=v[index[k]];
        }
        if(!pass)batch.opaque=batch.count;
    }
    return true;
}

#ifndef __SWITCH__
void soft3d_render_rows(const Gx3dFrame *frame, uint32_t *out, int first, int end) {
    uint32_t clear = frame->clear_color;
    uint32_t cr = clear & 31, cg = (clear >> 5) & 31, cb = (clear >> 10) & 31, ca = (clear >> 16) & 31;
    uint32_t clear_px = (cr * 255 / 31) | (cg * 255 / 31) << 8 | (cb * 255 / 31) << 16 | ca << 24;
    for (int i = 256 * first; i < 256 * end; i++) {
        out[i] = clear_px;
        s_depth[i] = 1e30f;
    }
    for (int pass = 0; pass < 2; pass++) {
        for (uint32_t i = 0; i < frame->polygon_count; i++) {
            if (frame->polygons[i].hidden) continue;
            const GxPolygon *p = &frame->polygons[i];
            uint32_t alpha = (p->attr >> 16) & 31;
            bool fmt_alpha = ((p->teximage >> 26) & 7) == 1 || ((p->teximage >> 26) & 7) == 6;
            bool translucent = (alpha != 0 && alpha != 31) || fmt_alpha;
            if (translucent != (pass == 1)) continue;
            const uint32_t *tex = s_textures[i];
            V v[4], clipped[8];
            for (int k = 0; k < p->count; k++) {
                const GxVertex *gv = &frame->vertices[p->first + k];
                v[k] = (V) {gv->x / 4096.0f, gv->y / 4096.0f, gv->z / 4096.0f, gv->w / 4096.0f,
                            gv->s,           gv->t,           gv->r,           gv->g,
                            gv->b};
            }
            int n = clip_near(v, p->count, clipped);
            if (n < 3) continue;
            float x1 = p->viewport[0], y1 = p->viewport[1], x2 = p->viewport[2], y2 = p->viewport[3];
            for (int k = 0; k < n; k++) {
                V *c = &clipped[k];
                float w = c->w > 1e-6f ? c->w : 1e-6f;
                float nx = c->x / w, ny = c->y / w, nz = c->z / w;
                c->x = (nx + 1) * 0.5f * (x2 - x1 + 1) + x1;
                c->y = 192.0f - ((ny + 1) * 0.5f * (y2 - y1 + 1) + y1);
                c->z = nz;
                c->w = 1.0f / w;
            }
            for (int k = 1; k + 1 < n; k++) {
                raster_triangle(frame, &clipped[0], &clipped[k], &clipped[k + 1], p, tex, out, pass == 1, first, end);
            }
        }
    }
}
#endif
