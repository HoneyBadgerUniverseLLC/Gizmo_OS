#ifndef GIZMO_SCANOUT_H
#define GIZMO_SCANOUT_H
#include "vga_raster.h"
void scanout_render_row(const vgatext_t *text, unsigned y);
#ifdef GIZMO_VGA_GFX
#include "gfx_service.h"
void scanout_render_graphics(const gfx_service_t *g,unsigned y);
void scanout_init(const vgatext_t *text,const gfx_service_t *initial);
bool scanout_buffer_ready(void);
bool scanout_try_present(void);
void scanout_stats(uint32_t *presented,uint32_t *deferred);
/* Display health counter for GFX_STATS; see scanout.c for semantics. */
bool scanout_stat(uint8_t which,uint32_t *value);
#else
void scanout_init(const vgatext_t *text);
#endif
#endif
