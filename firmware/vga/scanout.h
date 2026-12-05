#ifndef GIZMO_SCANOUT_H
#define GIZMO_SCANOUT_H
#include "vga_raster.h"
void scanout_render_row(const vgatext_t *text, unsigned y);
#ifdef GIZMO_VGA_GFX
#include "gfx_service.h"
void scanout_render_graphics(const gfx_service_t *g,unsigned y);
void scanout_init(const vgatext_t *text,const gfx_service_t *initial);
#else
void scanout_init(const vgatext_t *text);
#endif
#endif
