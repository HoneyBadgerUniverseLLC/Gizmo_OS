#include "gfx_service.h"
#include "vga_raster.h"
#include "fonts/font8x8_basic.h"
#include "boot_art.h"
#include <string.h>
static unsigned u16(const uint8_t *p){return p[0]|((unsigned)p[1]<<8);}
static void put32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));}
static int s16(const uint8_t *p){unsigned n=u16(p);return n<32768?(int)n:(int)n-65536;}
void gfx_service_init(gfx_service_t *g){gfx_init(&g->draw);gfx_init(&g->shown);g->active=false;g->splash=false;g->stats=NULL;}
void gfx_service_text(gfx_service_t *g){g->active=false;g->splash=false;}
static void label(gfx_canvas_t *c,int x,int y,const uint8_t *str,unsigned n,unsigned scale,uint8_t color){
    for(unsigned k=0;k<n;k++){
        unsigned ch=str[k];if(ch<32||ch>126)ch='?';
        for(unsigned r=0;r<8;r++)for(unsigned b=0;b<8;b++)
            if(font8x8_basic[ch][r]&(1u<<b))
                gfx_rect(c,x+(int)((k*8+b)*scale),y+(int)(r*scale),scale,scale,color);
    }
}
#define LABEL(c,x,y,s,scale,color) label(c,x,y,(const uint8_t *)(s),sizeof(s)-1,scale,color)
void gfx_service_boot_stage(gfx_service_t *g,ipc_boot_stage_t stage){
    static const char *const stages[]={
        "Waiting for RIA","Initializing hardware","Loading native kernel",
        "Verifying kernel RAM","Starting GizmoOS","Boot failed"
    };
    if((unsigned)stage>IPC_BOOT_FAILED)return;
    gfx_canvas_t *c=&g->draw;
    /* Applications may have replaced the palette. Restore our own. */
    gfx_init(c);
    gfx_rect(c,0,180,320,60,1);
    LABEL(c,104,183,"GizmoOS",2,14);
    LABEL(c,60,201,"Honey Badger Universe LLC",1,15);
    const char *msg=stages[stage];unsigned n=(unsigned)strlen(msg);
    label(c,(int)(320-n*8)/2,214,(const uint8_t *)msg,n,1,
          stage==IPC_BOOT_FAILED?12:11);
    /* Real completed phase indicators, not a guessed percentage. */
    for(unsigned i=0;i<4;i++)
        gfx_rect(c,16+(int)i*73,229,69,5,
                 stage==IPC_BOOT_FAILED?12:(i<(unsigned)stage?11:8));
    memcpy(&g->shown,c,sizeof *c);g->active=true;g->splash=true;
}
void gfx_service_splash(gfx_service_t *g){gfx_service_boot_stage(g,0);}
/* Deterministic reference image for hardware bring-up: eight vertical bars in
 * the low palette indices, then four solid quadrants in the high ones. Any
 * tearing, plane skew or colour-channel fault shows up as a broken edge in a
 * pattern whose correct appearance is known without a camera reference. */
static void selftest_pattern(gfx_canvas_t *c){
    gfx_init(c);
    for(unsigned i=0;i<8;i++)gfx_rect(c,(int)i*40,0,40,120,(uint8_t)(i+1));
    gfx_rect(c,0,120,160,120,8);
    gfx_rect(c,160,120,160,120,10);
    gfx_rect(c,0,180,160,60,12);
    gfx_rect(c,160,180,160,60,15);
}
bool gfx_service_job(gfx_service_t *g,const cp_job_t *j,cp_result_t *r){
    if(j->op<GFX_CAPS||j->op>GFX_STATS)return false;
    memset(r,0,sizeof *r);r->id=j->id;r->op=j->op;r->status=CP_BAD_ARGS;
    if(j->len>CP_ARGS_MAX)return true;
    const uint8_t *a=j->args;unsigned n=j->len;
    if(j->op==GFX_CAPS){
        if(n)return true;
        /* version, width LE, height LE, palette entries, flags (RGB dither) */
        const uint8_t caps[]={1,64,1,240,0,16,1};
        memcpy(r->data,caps,sizeof caps);r->len=sizeof caps;r->status=CP_OK;return true;
    }
    if(j->op==GFX_MODE){
        if(n!=1||a[0]>1)return true;
        if(a[0]){gfx_clear(&g->draw,0);gfx_clear(&g->shown,0);}
        g->active=a[0]!=0;g->splash=false;r->status=CP_OK;return true;
    }
    if(!g->active||g->splash)return true;
    switch(j->op){
    case GFX_CLEAR:if(n!=1||a[0]>15)return true;gfx_clear(&g->draw,a[0]);break;
    case GFX_PIXEL:if(n!=5||!gfx_pixel(&g->draw,s16(a),s16(a+2),a[4]))return true;break;
    case GFX_RECT:if(n!=9||a[8]>15)return true;gfx_rect(&g->draw,s16(a),s16(a+2),u16(a+4),u16(a+6),a[8]);break;
    case GFX_LINE:if(n!=9||!gfx_line(&g->draw,s16(a),s16(a+2),s16(a+4),s16(a+6),a[8]))return true;break;
    case GFX_PALETTE:if(n!=3||!gfx_palette(&g->draw,a[0],u16(a+1)))return true;break;
    case GFX_SPRITE:if(n<8||!gfx_sprite(&g->draw,s16(a),s16(a+2),a[4],a[5],a+7,n-7,a[6]))return true;break;
    case GFX_PRESENT:if(n)return true;memcpy(&g->shown,&g->draw,sizeof g->shown);break;
    case GFX_TEXT:
        /* x,y,scale,color, ASCII bytes. Limit work and coordinates. */
        if(n<7||a[4]<1||a[4]>3||a[5]>15)return true;
        label(&g->draw,s16(a),s16(a+2),a+6,n-6,a[4],a[5]);break;
    case GFX_SELFTEST:
        /* Draws into the back buffer only; the caller presents it, so the
         * screen changes on one acknowledged boundary, never mid-scan. */
        if(n)return true;
        selftest_pattern(&g->draw);break;
    case GFX_STATS: {
        if(n!=1||!g->stats)return true;
        if(a[0]>=GFX_STAT_COUNT)return true;
        uint32_t value=0;
        if(!g->stats(a[0],&value))return true;
        put32(r->data,value);r->len=4;break;
    }
    default:return true;
    }
    r->status=CP_OK;return true;
}
/* Three independent 1-bit planes at the existing 640x480 timing.
 * Ordered dither uses the 2x2 physical pixels of each logical pixel.
 * Blanking stays black, bit order matches the existing PIO pixel stream. */
void gfx_raster_rgb(const gfx_service_t *g,unsigned y,uint8_t *red,uint8_t *green,uint8_t *blue){
    memset(red,0,VGA_HTOTAL/8);memset(green,0,VGA_HTOTAL/8);memset(blue,0,VGA_HTOTAL/8);
    if(y>=VGA_HEIGHT||!g->active)return;
    static const unsigned threshold[2][2]={{4,20},{28,12}};
    unsigned t0=threshold[y&1][0],t1=threshold[y&1][1];
    if(g->splash&&y<360u) {
        /* Source is 160x90, displayed at 4x physical scale. Use all 48
         * source colors rather than reducing the mascot to 16 indices.
         * 2x2 spatial dither; no temporal flicker or palette cycling. */
        uint8_t lut48[3][48];
        for(unsigned i=0;i<48;i++)for(unsigned ch=0;ch<3;ch++){
            unsigned v=_boot_palette[i*3+ch]>>3;
            lut48[ch][i]=(uint8_t)((v>t0?5:0)|(v>t1?10:0));
        }
        const uint8_t *src=_boot_indices+(y/4u)*160u;
        uint8_t *planes[]={red,green,blue};
        for(unsigned i=0;i<VGA_WIDTH/8;i++){
            unsigned a=src[2*i],b=src[2*i+1];
            for(unsigned ch=0;ch<3;ch++)planes[ch][i]=(uint8_t)(lut48[ch][a]|lut48[ch][b]<<4);
        }
        return;
    }
    uint8_t lut[3][16];
    for(unsigned i=0;i<16;i++){
        unsigned c=g->shown.palette[i];
        for(unsigned ch=0;ch<3;ch++){
            unsigned level=(c>>(10-5*ch))&31u;
            lut[ch][i]=(uint8_t)((level>t0?1:0)|(level>t1?2:0));
        }
    }
    const uint8_t *src=g->shown.pixels+(y/2)*(GFX_W/2);
    for(unsigned i=0;i<VGA_WIDTH/8;i++){
        unsigned a=src[2*i],b=src[2*i+1];
        unsigned c0=a&15,c1=a>>4,c2=b&15,c3=b>>4;
        uint8_t *planes[]={red,green,blue};
        for(unsigned ch=0;ch<3;ch++)planes[ch][i]=(uint8_t)(lut[ch][c0]|lut[ch][c1]<<2|lut[ch][c2]<<4|lut[ch][c3]<<6);
    }
}
