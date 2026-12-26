#include "newer.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void read_exact(const char *path,uint8_t *dest,size_t bytes){
    FILE *f=fopen(path,"rb");
    assert(f && fread(dest,1,bytes,f)==bytes && fgetc(f)==EOF);
    fclose(f);
}
int main(int argc,char **argv){
    assert(argc==3);
    uint8_t *base=calloc(2,ROM_SIZE),*patch=malloc(PATCH_SIZE);
    assert(base && patch);
    read_exact(argv[1],base,ROM_SIZE);
    read_exact(argv[2],patch,PATCH_SIZE);
    patch[PATCH_SIZE-1]^=1;
    assert(!newer_decode(base,patch,base+ROM_SIZE));
    patch[PATCH_SIZE-1]^=1;
    assert(newer_decode(base,patch,base+ROM_SIZE));
    uint32_t *h=(void*)base,offset=h[18],size=h[19];
    newer_mount(base,true);
    assert(h[19]==3149*8);
    const uint8_t *mod=base+ROM_SIZE;
    const uint32_t *mh=(const void*)mod,*fat=(const void*)(base+h[18]),*ref=(const void*)(mod+mh[18]);
    assert(h[17]==mh[17] && !memcmp(base+h[16],mod+mh[16],mh[17]));
    for(unsigned i=0;i<h[19]/4;i+=2){
        assert(fat[i]==ROM_SIZE+ref[i] && fat[i+1]==ROM_SIZE+ref[i+1]);
        assert(ref[i]<=ref[i+1] && ref[i+1]<=NEWER_SIZE);
        assert(!memcmp(base+fat[i],mod+ref[i],ref[i+1]-ref[i]));
    }
    assert(fwrite(base,1,ROM_SIZE*2,stdout)==ROM_SIZE*2);
    newer_mount(base,false);
    assert(h[18]==offset && h[19]==size);
    read_exact(argv[1],base+ROM_SIZE,ROM_SIZE);
    assert(!memcmp(base,base+ROM_SIZE,ROM_SIZE));
    free(patch);
    free(base);
}
