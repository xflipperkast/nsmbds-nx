// Default VCDIFF instruction decoder adapted from the supplied MKDS Switch port.
// Newer 1.19 uses uncompressed source windows with Adler-32 checksums.
#include "newer.h"
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>



typedef struct {
    const uint8_t *next, *end;
} Bytes;

typedef struct {
    unsigned type, size, mode;
} Instruction;

enum { RUN, ADD, COPY };

static void code_table(Instruction table[256][2]) {
    unsigned code = 0;
    table[code++][0] = (Instruction) {RUN, 0, 0};
    for (unsigned size = 0; size <= 17; size++) table[code++][0] = (Instruction) {ADD, size, 0};
    for (unsigned mode = 0; mode < 9; mode++) {
        table[code++][0] = (Instruction) {COPY, 0, mode};
        for (unsigned size = 4; size <= 18; size++) table[code++][0] = (Instruction) {COPY, size, mode};
    }
    for (unsigned mode = 0; mode < 9; mode++) {
        for (unsigned add = 1; add <= 4; add++) {
            for (unsigned copy = 4; copy <= (mode < 6 ? 6u : 4u); copy++) {
                table[code][0] = (Instruction) {ADD, add, 0};
                table[code++][1] = (Instruction) {COPY, copy, mode};
            }
        }
    }
    for (unsigned mode = 0; mode < 9; mode++) {
        table[code][0] = (Instruction) {COPY, 4, mode};
        table[code++][1] = (Instruction) {ADD, 1, 0};
    }
}

static int next_byte(Bytes *bytes) {
    return bytes->next == bytes->end ? EOF : *bytes->next++;
}

static bool varint(Bytes *bytes, uint32_t *value) {
    uint32_t result = 0;
    for (unsigned i = 0; i < 5; i++) {
        int byte = next_byte(bytes);
        if (byte == EOF || result > UINT32_MAX >> 7) return false;
        result = (result << 7) | (byte & 127);
        if (!(byte & 128)) {
            *value = result;
            return true;
        }
    }
    return false;
}

static bool decode_instructions(const Instruction table[256][2], Bytes sections[3], const uint8_t *source,
                                uint32_t source_size, uint8_t *target, uint32_t target_size) {
    Bytes *data = &sections[0], *instructions = &sections[1], *addresses = &sections[2];
    uint32_t near[4] = {0}, same[3 * 256] = {0}, next_near = 0, written = 0;
    int code;
    while ((code = next_byte(instructions)) != EOF) {
        for (unsigned half = 0; half < (code < 163 ? 1u : 2u); half++) {
            Instruction instruction = table[code][half];
            uint32_t size = instruction.size;
            if (!size && !varint(instructions, &size)) return false;
            if (!size || size > target_size - written) return false;
            switch (instruction.type) {
            case ADD:
                if (size > data->end - data->next) return false;
                memcpy(target + written, data->next, size);
                data->next += size;
                break;
            case RUN: {
                int byte = next_byte(data);
                if (byte == EOF) return false;
                memset(target + written, byte, size);
                break;
            }
            case COPY: {
                unsigned mode = instruction.mode;
                uint32_t here = source_size + written;
                uint32_t address;
                if (mode >= 6) {
                    int byte = next_byte(addresses);
                    if (byte == EOF) return false;
                    address = same[(mode - 6) * 256 + byte];
                } else {
                    if (!varint(addresses, &address)) return false;
                    if (mode == 1) {
                        if (address > here) return false;
                        address = here - address;
                    } else if (mode >= 2) {
                        if (address > UINT32_MAX - near[mode - 2]) return false;
                        address += near[mode - 2];
                    }
                }
                if (address >= here) return false;
                near[next_near] = address;
                next_near = (next_near + 1) % 4;
                same[address % (sizeof(same) / sizeof(*same))] = address;
                uint32_t copied = 0;
                if (address < source_size) {
                    copied = source_size - address;
                    if (copied > size) copied = size;
                    memcpy(target + written, source + address, copied);
                }
                // COPY may refer to bytes produced by this same instruction.
                for (; copied < size; copied++) target[written + copied] = target[address + copied - source_size];
                break;
            }
            }
            written += size;
        }
    }
    return written == target_size && data->next == data->end && addresses->next == addresses->end;
}


bool newer_decode(const uint8_t *base,const uint8_t *patch,uint8_t *out){
    if(memcmp(patch,"\xd6\xc3\xc4\0",5))return false;
    Bytes input={patch+5,patch+PATCH_SIZE};
    Instruction table[256][2];
    code_table(table);
    uint32_t written=0;
    while(input.next<input.end){
        uint32_t length,offset,delta,size,n[3],check=0;
        if(next_byte(&input)!=5 || !varint(&input,&length) || !varint(&input,&offset) ||
           offset>ROM_SIZE || length>ROM_SIZE-offset || !varint(&input,&delta) ||
           delta>input.end-input.next)return false;
        Bytes window={input.next,input.next+delta}, sections[3];
        input.next+=delta;
        if(!varint(&window,&size)||!size||size>NEWER_SIZE-written||next_byte(&window)!=0)return false;
        for(int i=0;i<3;i++)if(!varint(&window,&n[i]))return false;
        if(window.end-window.next<4)return false;
        for(int i=0;i<4;i++)check=(check<<8)|*window.next++;
        for(int i=0;i<3;i++){
            if(n[i]>window.end-window.next)return false;
            sections[i]=(Bytes){window.next,window.next+n[i]};
            window.next+=n[i];
        }
        if(window.next!=window.end || !decode_instructions(table,sections,base+offset,length,out+written,size)
           || adler32(1,out+written,size)!=check)return false;
        written+=size;
    }
    return written==NEWER_SIZE;
}

// Only called on verified USA and Newer images in adjacent memory.
void newer_mount(uint8_t *base,bool enabled){
    static uint32_t saved[4];
    uint32_t *header=(void*)base;
    if(!enabled){
        memcpy(header+16,saved,sizeof saved);
        return;
    }
    memcpy(saved,header+16,sizeof saved);
    const uint32_t *mod=(const void*)(base+ROM_SIZE);
    // Keep the entire verified patch image immutable. NitroFS offsets are
    // relative to the vanilla mapping, so rebase every start and end.
    uint32_t *fat=(void*)(base+ROM_SIZE+NEWER_SIZE);
    const uint32_t *files=(const void*)(base+ROM_SIZE+mod[18]);
    for(unsigned i=0;i<mod[19]/4;i++)fat[i]=ROM_SIZE+files[i];
    header[16]=ROM_SIZE+mod[16];
    header[17]=mod[17];
    header[18]=ROM_SIZE+NEWER_SIZE;
    header[19]=mod[19];
}
