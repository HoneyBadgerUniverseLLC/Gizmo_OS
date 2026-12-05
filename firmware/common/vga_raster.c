#include "vga_raster.h"
#include "fonts/font8x8_basic.h"
#include <string.h>
void vga_raster_sync(uint8_t sync[VGA_SYNC_BYTES]) {
    for (unsigned y=0; y<VGA_VTOTAL; ++y) {
        unsigned vs = (y < 490 || y >= 492) ? 2u : 0u;
        for (unsigned x=0; x<VGA_HTOTAL; x+=4) {
            unsigned hs = (x < 656 || x >= 752) ? 1u : 0u;
            sync[(y*VGA_HTOTAL+x)/4] = (uint8_t)((vs|hs)*0x55u);
        }
    }
}
void vga_raster_sync_runs(uint32_t runs[VGA_SYNC_RUNS]) {
    for(unsigned y=0;y<VGA_VTOTAL;y++) {
        unsigned vs=(y<490||y>=492)?2u:0u;
        runs[y*3]=(656u-3u)*4u+(vs|1u);
        runs[y*3+1]=(96u-3u)*4u+vs;
        runs[y*3+2]=(48u-3u)*4u+(vs|1u);
    }
}
bool vga_swap_window(const unsigned offsets[3]) {
    for(unsigned i=0;i<3;i++)
        if(offsets[i]<VGA_PIX_BYTES/4u||offsets[i]>=VGA_PIX_BYTES*3u/4u)return false;
    return true;
}
void vga_raster_row(const vgatext_t *text, unsigned y, uint8_t pixels[VGA_HTOTAL / 8u]) {
    memset(pixels,0,VGA_HTOTAL/8u);
    if (y>=VGA_HEIGHT) return;
    unsigned row=y/16u, glyph_row=(y%16u)/2u;
    for (unsigned x=0; x<VGATEXT_COLS; ++x) {
        unsigned ch=text->cells[row][x].ch;
        if (ch>=128) ch='?';
        pixels[x]=font8x8_basic[ch][glyph_row];
        if (text->cursor_visible && row==text->cursor_row && x==text->cursor_col && y%16u>=14u)
            pixels[x]=0xff;
    }
}
