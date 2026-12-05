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
    assert(run(GFX_MODE,(uint8_t[]){0},1).status==CP_OK);assert(!g.active);
    puts("PASS splash, graphics capability, validated drawing, RGB channel raster, blanking, present and text fallback");
}
