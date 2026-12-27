#pragma once
#include <cstdint>
// Render::init allocates the logical canvas. The host supplies the PSP back buffer.
bool psp_present(std::uint32_t *vram);
// Ownership passes to the renderer only on success.
enum PspAlpha { PSP_MIXED, PSP_OPAQUE, PSP_BINARY, PSP_EMPTY };
unsigned psp_take_pixels(void *rgba,int width,int height,PspAlpha alpha=PSP_MIXED);
bool psp_blit_region(unsigned texture,int x,int y,int sx,int sy,int width,int height);
