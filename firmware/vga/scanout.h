#ifndef GIZMO_SCANOUT_H
#define GIZMO_SCANOUT_H
#include "vga_raster.h"
void scanout_init(const vgatext_t *text);
void scanout_render_row(const vgatext_t *text, unsigned y);
#endif
