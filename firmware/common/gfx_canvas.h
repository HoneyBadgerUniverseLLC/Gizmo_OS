/* Independent palette-indexed drawing engine. No GPIO or DMA side effects. */
#ifndef GIZMO_GFX_CANVAS_H
#define GIZMO_GFX_CANVAS_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define GFX_W 320
#define GFX_H 240
#define GFX_BYTES (GFX_W*GFX_H/2)
typedef struct { uint8_t pixels[GFX_BYTES]; uint16_t palette[16]; } gfx_canvas_t;
void gfx_init(gfx_canvas_t *c);
bool gfx_palette(gfx_canvas_t *c,unsigned i,uint16_t rgb555);
void gfx_clear(gfx_canvas_t *c,uint8_t color);
bool gfx_pixel(gfx_canvas_t *c,int x,int y,uint8_t color);
uint8_t gfx_get(const gfx_canvas_t *c,int x,int y);
void gfx_rect(gfx_canvas_t *c,int x,int y,int w,int h,uint8_t color);
bool gfx_line(gfx_canvas_t *c,int x0,int y0,int x1,int y1,uint8_t color);
bool gfx_sprite(gfx_canvas_t *c,int x,int y,unsigned w,unsigned h,const uint8_t *bits,size_t bytes,uint8_t color);
#endif
