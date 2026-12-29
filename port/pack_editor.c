// Host only. Build the editor's local artwork from the native test renderer.
#include "editor_art.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
static Art art;
static uint32_t layers[3][192][256];
static void load(const char *kind,int i){
    char file[64];sprintf(file,"%s%d.bin",kind,i);
    FILE *f=fopen(file,"rb");
    assert(f && fread(layers,sizeof layers,1,f)==1 && fgetc(f)==EOF);
    fclose(f);
}
static uint32_t pixel(int x,int y){
    uint32_t p=layers[2][y][x];
    return p>>24?p:layers[1][y][x];
}
static void extract(int id,int left,int top,int right,int bottom){
    int l=256,t=192,r=-1,b=-1;
    for(int y=top;y<bottom;y++)for(int x=left;x<right;x++)if(pixel(x,y)>>24){
        if(l>x)l=x;
        if(t>y)t=y;
        if(r<x)r=x;
        if(b<y)b=y;
    }
    Part *p=art.parts+id;
    p->w=r-l+1;p->h=b-t+1;
    assert(p->w && p->h && p->w<=48 && p->h<=48);
    for(int y=t;y<=b;y++)for(int x=l;x<=r;x++)p->rgba[(y-t)*48+x-l]=pixel(x,y);
}
// Large enemies and arena bosses get a fitted thumbnail from their
// native foreground layer. Preserve the layout of the original art pack.
static Part extras[PART_END-EXTRA];
static void thumbnail(int id,int x,int y,int right,int bottom){
    int l=right,t=bottom,r=-1,b=-1;
    for(int v=y;v<bottom;v++)for(int u=x;u<right;u++)if(layers[2][v][u]>>24){
        if(l>u)l=u;
        if(t>v)t=v;
        if(r<u)r=u;
        if(b<v)b=v;
    }
    if(l>r || t>b){fprintf(stderr,"Missing preview %d\n",id);exit(1);}
    int w=r-l+1,h=b-t+1,span=w>h?w:h;
    if(span<48)span=48;
    Part *p=extras+id-EXTRA;
    p->w=(w*48+span-1)/span;p->h=(h*48+span-1)/span;
    for(unsigned j=0;j<p->h;j++)for(unsigned i=0;i<p->w;i++)
        p->rgba[j*48+i]=layers[2][t+j*h/p->h][l+i*w/p->w];
}
static void pack_extra(void){
    for(int id=EXTRA;id<RED_PIPE;id++){
        load("extra",id);
        int x=80,y=32,r=232,b=176;
        if(id==SWOOP || id==BIG_SWOOP)y=80;
        if(id==SKEETER){x=110;r=175;b=132;}
        if(id==SPIDER)y=134;
        if(id>=WATER_LINE){x=124;r=172;b=160;}
        thumbnail(id,x,y,r,b);
    }
    static const unsigned char crops[][4]={
        {110,16,197,105},{139,132,180,176},{170,40,232,160},
        {60,130,130,192},{58,18,170,145},{119,59,221,176},
        {28,125,109,176},{163,0,210,53},{100,56,192,132},
        {68,90,145,160},{154,79,200,130}};
    for(int id=BOWSER;id<PART_END;id++){
        const unsigned char *c=crops[id-BOWSER];
        load("extra",id);
        thumbnail(id,c[0],c[1],c[2],c[3]);
    }
}
int main(void){
    art.version=ART_VERSION;
    for(int i=0;i<SCENES;i++){
        load("theme",i+1);
        memcpy(art.scenes[i].sky,layers[0],sizeof layers[0]);
        for(int y=0;y<16;y++)memcpy(art.scenes[i].ground[y],layers[1][y+176]+96,64);
    }
    for(int id=GROUND;id<START;id++){
        load("tool",id);
        extract(id,80,32,220,176);
    }
    extract(START,20,130,64,176);
    for(int id=FLOWER;id<=FENCE;id++){
        load("tool",id);
        extract(id,80,32,220,176);
    }
    for(int id=RAMP_A;id<TOOLS;id++){
        load("tool",id);
        extract(id,80,40,220,176);
    }
    pack_extra();
    FILE *out=fopen(ART_FILE,"wb");
    assert(out && fwrite(&art,sizeof art,1,out)==1 &&
           fwrite(extras,sizeof extras,1,out)==1 && !fclose(out));
}
