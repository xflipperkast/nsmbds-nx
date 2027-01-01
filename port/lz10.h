#pragma once
#include <stdint.h>

// Nitro LZ10 sheets from the verified base game or mounted patch.
static inline unsigned unpack_lz10(const uint8_t *src,uint8_t *dst,unsigned capacity){
    unsigned size=(src[3]<<16)|(src[2]<<8)|src[1];
    if(src[0]!=16 || size>capacity)return 0;
    src+=4;
    unsigned pos=0;
    while(pos<size){
        int bits=*src++;
        for(int mask=128;mask && pos<size;mask>>=1){
            if(!(mask&bits)){dst[pos++]=*src++;continue;}
            unsigned pair=(src[0]<<8)|src[1],back=(pair&4095)+1;
            src+=2;
            if(back>pos)return 0;
            for(unsigned k=3+(pair>>12);k && pos<size;k--,pos++)dst[pos]=dst[pos-back];
        }
    }
    return size;
}
