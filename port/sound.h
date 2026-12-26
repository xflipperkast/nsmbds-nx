#pragma once
#include <stdint.h>
void sound_mix(int16_t *out, int frames, int rate);
void sound_commands(uint32_t address);
void sound_reset(void);
void sound_volume(int master,int music,int effects);
