#pragma once
#include <stdint.h>
#include <stdbool.h>
enum { ROM_SIZE=33554432, NEWER_SIZE=29644552, PATCH_SIZE=11452880 };
bool newer_decode(const uint8_t *base,const uint8_t *patch,uint8_t *out);
void newer_mount(uint8_t *base,bool enabled);
