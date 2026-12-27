// Host only. Build the editor's local artwork from the native test renderer.
#include "editor_art.h"
#include <stdio.h>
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
    FILE *out=fopen(ART_FILE,"wb");
    assert(out && fwrite(&art,sizeof art,1,out)==1 && !fclose(out));
}
