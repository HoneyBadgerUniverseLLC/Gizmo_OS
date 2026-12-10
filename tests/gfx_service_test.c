#include "gfx_service.h"
#include "vga_raster.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static gfx_service_t g;
static cp_result_t run(unsigned op,const uint8_t *a,unsigned n){
    cp_job_t j={.id=42,.op=op,.len=n};cp_result_t r;
    if(n<=CP_ARGS_MAX&&n)memcpy(j.args,a,n);
    assert(gfx_service_job(&g,&j,&r));assert(r.id==42&&r.op==op);return r;
}
static bool stat_provider(uint8_t which,uint32_t *value){
    if(which==GFX_STAT_PRESENTED){*value=0x11223344u;return true;}
    if(which==GFX_STAT_DEFERRED){*value=7;return true;}
    return false;
}
int main(void){
    uint8_t r[100],b[100],v[100];
    gfx_service_init(&g);assert(!g.active);
    assert(run(GFX_CAPS,0,0).data[0]==1);
    assert(run(GFX_CLEAR,(uint8_t[]){1},1).status==CP_BAD_ARGS);
    gfx_service_splash(&g);assert(g.active&&g.splash);
    unsigned visible=0;for(unsigned y=0;y<480;y++){gfx_raster_rgb(&g,y,r,v,b);for(unsigned x=0;x<80;x++)visible+=(r[x]|v[x]|b[x])!=0;}assert(visible>100);
    for(unsigned y=0;y<360;y++){
        gfx_raster_rgb(&g,y,r,v,b);
        for(unsigned x=80;x<100;x++)assert(!(r[x]|v[x]|b[x]));
    }
    assert(run(GFX_CLEAR,(uint8_t[]){1},1).status==CP_BAD_ARGS);
    gfx_service_text(&g);assert(!g.active&&!g.splash);
    gfx_palette(&g.draw,11,0);
    gfx_service_boot_stage(&g,IPC_BOOT_VERIFY);
    assert(g.active&&g.splash&&g.shown.palette[11]==0x03ff);
    assert(gfx_get(&g.shown,16,229)==11&&gfx_get(&g.shown,235,229)==8);
    gfx_service_text(&g);assert(!g.active&&!g.splash);
    assert(run(GFX_MODE,(uint8_t[]){1},1).status==CP_OK);
    assert(run(GFX_CLEAR,(uint8_t[]){12},1).status==CP_OK);
    assert(gfx_get(&g.shown,0,0)==0);
    assert(run(GFX_PRESENT,0,0).status==CP_OK);
    gfx_raster_rgb(&g,0,r,v,b);
    for(unsigned x=0;x<80;x++){assert(r[x]==255&&v[x]==0&&b[x]==0);}for(unsigned x=80;x<100;x++)assert(!r[x]&&!v[x]&&!b[x]);
    assert(run(GFX_CLEAR,(uint8_t[]){10},1).status==CP_OK);assert(run(GFX_PRESENT,0,0).status==CP_OK);gfx_raster_rgb(&g,1,r,v,b);
    assert(!r[0]&&v[0]==255&&!b[0]);
    assert(run(GFX_CLEAR,(uint8_t[]){9},1).status==CP_OK);assert(run(GFX_PRESENT,0,0).status==CP_OK);gfx_raster_rgb(&g,1,r,v,b);assert(!r[0]&&!v[0]&&b[0]==255);
    assert(run(GFX_RECT,(uint8_t[]){0,0,0,0,10,0,10,0,15},9).status==CP_OK);
    assert(run(GFX_TEXT,(uint8_t[]){20,0,20,0,1,15,'G','O'},8).status==CP_OK);
    assert(run(GFX_TEXT,(uint8_t[]){20,0,20,0,0,15,'X'},7).status==CP_BAD_ARGS);
    assert(run(GFX_RECT,0,0).status==CP_BAD_ARGS);
    /* Graphics mode again for the selftest and telemetry checks. */
    assert(run(GFX_MODE,(uint8_t[]){1},1).status==CP_OK);
    /* Telemetry is unavailable unless the platform supplies it. */
    assert(run(GFX_STATS,(uint8_t[]){GFX_STAT_PRESENTED},1).status==CP_BAD_ARGS);
    assert(run(GFX_STATS,(uint8_t[]){GFX_STAT_COUNT},1).status==CP_BAD_ARGS);
    assert(run(GFX_STATS,(uint8_t[]){0,0},2).status==CP_BAD_ARGS);
    assert(run(GFX_SELFTEST,(uint8_t[]){1},1).status==CP_BAD_ARGS);
    assert(run(GFX_SELFTEST,0,0).status==CP_OK);
    /* The reference image is deterministic and independent of prior state. */
    assert(gfx_get(&g.draw,0,0)==1 && gfx_get(&g.draw,39,0)==1);
    assert(gfx_get(&g.draw,40,0)==2 && gfx_get(&g.draw,279,0)==7);
    assert(gfx_get(&g.draw,280,0)==8 && gfx_get(&g.draw,319,0)==8);
    assert(gfx_get(&g.draw,0,120)==8 && gfx_get(&g.draw,319,120)==10);
    assert(gfx_get(&g.draw,0,179)==8 && gfx_get(&g.draw,0,180)==12);
    assert(gfx_get(&g.draw,319,239)==15 && gfx_get(&g.draw,159,239)==12);
    assert(run(GFX_PRESENT,0,0).status==CP_OK);
    assert(gfx_get(&g.shown,319,239)==15);
    puts("PASS selftest reference image");

    /* A supplied provider is used verbatim and its refusals propagate. */
    g.stats=stat_provider;
    cp_result_t m=run(GFX_STATS,(uint8_t[]){GFX_STAT_PRESENTED},1);
    assert(m.status==CP_OK&&m.len==4&&!memcmp(m.data,"\x44\x33\x22\x11",4));
    assert(run(GFX_STATS,(uint8_t[]){GFX_STAT_DEFERRED},1).data[0]==7);
    assert(run(GFX_STATS,(uint8_t[]){GFX_STAT_PIO_STALL},1).status==CP_BAD_ARGS);
    g.stats=0;
    puts("PASS display telemetry passthrough");

    assert(run(GFX_MODE,(uint8_t[]){0},1).status==CP_OK);assert(!g.active);
    puts("PASS splash, graphics capability, validated drawing, RGB channel raster, blanking, present and text fallback");
}
