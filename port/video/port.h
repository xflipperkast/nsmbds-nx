#pragma once
#include <stdint.h>
#include <stdbool.h>
#define PORT_DS_ADDR(addr) (0x80000000u+(addr))
#define IO8(off) (*(volatile uint8_t*)(uintptr_t)PORT_DS_ADDR(0x04000000+(off)))
#define IO16(off) (*(volatile uint16_t*)(uintptr_t)PORT_DS_ADDR(0x04000000+(off)))
#define IO32(off) (*(volatile uint32_t*)(uintptr_t)PORT_DS_ADDR(0x04000000+(off)))
enum { VRAM_A, VRAM_B, VRAM_C, VRAM_D, VRAM_E, VRAM_F, VRAM_G, VRAM_H, VRAM_I, VRAM_BANK_COUNT };
extern const uint32_t g_vram_bank_offset[9], g_vram_bank_size[9];
extern uint8_t *g_vram_banks;
void gx3d_init(void);
void gx3d_vblank(void);
void gx3d_port_write(uint32_t addr, uint32_t value);
void gx3d_fifo_write(uint32_t value);
int video_open(void);
void video_close(void);
