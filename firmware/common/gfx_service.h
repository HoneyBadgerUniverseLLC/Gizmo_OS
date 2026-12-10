#ifndef GIZMO_GFX_SERVICE_H
#define GIZMO_GFX_SERVICE_H
#include "gfx_canvas.h"
#include "coproc.h"
#include "vgatext.h"
enum { GFX_CAPS=0x40,GFX_MODE,GFX_CLEAR,GFX_PIXEL,GFX_RECT,GFX_LINE,GFX_PALETTE,GFX_SPRITE,GFX_PRESENT,GFX_TEXT,
       GFX_SELFTEST,GFX_STATS };

/* GFX_STATS asks the platform for display counters. The VGA firmware supplies
 * them (frame swaps, deferred swaps, PIO stalls); a build without a provider
 * answers CP_BAD_ARGS, which callers must treat as "no telemetry". */
#define GFX_STAT_PRESENTED 0u
#define GFX_STAT_DEFERRED  1u
#define GFX_STAT_PIO_STALL 2u   /* any PIO TX stall since boot, bit per SM */
#define GFX_STAT_PLANE_SKEW 3u  /* largest plane word offset difference */
#define GFX_STAT_COUNT     4u

typedef struct {
    gfx_canvas_t draw,shown;
    bool active,splash;
    /* Returns the requested counter, or false when unavailable. */
    bool (*stats)(uint8_t which, uint32_t *value);
} gfx_service_t;
void gfx_service_init(gfx_service_t *g);
bool gfx_service_job(gfx_service_t *g,const cp_job_t *j,cp_result_t *r);
void gfx_service_text(gfx_service_t *g);
void gfx_service_splash(gfx_service_t *g);
void gfx_service_boot_stage(gfx_service_t *g,ipc_boot_stage_t stage);
void gfx_raster_rgb(const gfx_service_t *g,unsigned y,uint8_t *red,uint8_t *green,uint8_t *blue);
#endif
