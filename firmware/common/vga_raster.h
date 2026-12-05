#ifndef GIZMO_VGA_RASTER_H
#define GIZMO_VGA_RASTER_H
#include "vgatext.h"
#define VGA_WIDTH 640u
#define VGA_HEIGHT 480u
#define VGA_HTOTAL 800u
#define VGA_VTOTAL 525u
#define VGA_PIXEL_HZ 25175000u
#define VGA_PIX_BYTES (VGA_HTOTAL * VGA_VTOTAL / 8u)
#define VGA_SYNC_RUNS (VGA_VTOTAL * 3u)
#define VGA_SYNC_BYTES (VGA_HTOTAL * VGA_VTOTAL / 4u)
/* Packed LSB-first pixels, one bit of green, and two bits of active-low sync. */
void vga_raster_sync(uint8_t sync[VGA_SYNC_BYTES]);
void vga_raster_sync_runs(uint32_t runs[VGA_SYNC_RUNS]);
bool vga_swap_window(const unsigned offsets[3]);
void vga_raster_row(const vgatext_t *text, unsigned y, uint8_t pixels[VGA_HTOTAL / 8u]);
#endif
