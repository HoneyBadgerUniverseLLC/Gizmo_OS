#include "gfx_canvas.h"
#include <string.h>
#include <stdlib.h>
static bool inside(int x,int y){return x>=0&&x<GFX_W&&y>=0&&y<GFX_H;}
void gfx_init(gfx_canvas_t *c){
    static const uint16_t colors[16]={0,0x0010,0x0200,0x0210,0x4000,0x4010,0x4200,0x6318,0x4210,0x001f,0x03e0,0x03ff,0x7c00,0x7c1f,0x7fe0,0x7fff};
    memset(c->pixels,0,sizeof c->pixels); memcpy(c->palette,colors,sizeof colors);
}
bool gfx_palette(gfx_canvas_t *c,unsigned i,uint16_t rgb555){
    if(i>=16||rgb555>0x7fff)return false;
    c->palette[i]=rgb555; return true;
}
void gfx_clear(gfx_canvas_t *c,uint8_t color){color&=15;memset(c->pixels,color|(color<<4),sizeof c->pixels);}
bool gfx_pixel(gfx_canvas_t *c,int x,int y,uint8_t color){
    if(!inside(x,y)||color>15)return false;
    uint8_t *p=&c->pixels[(unsigned)y*(GFX_W/2)+(unsigned)x/2];
    if(x&1)*p=(*p&15)|(color<<4);else *p=(*p&240)|color;
    return true;
}
uint8_t gfx_get(const gfx_canvas_t *c,int x,int y){
    if(!inside(x,y))return 0;
    uint8_t p=c->pixels[(unsigned)y*(GFX_W/2)+(unsigned)x/2];
    return (x&1)?p>>4:p&15;
}
void gfx_rect(gfx_canvas_t *c,int x,int y,int w,int h,uint8_t color){
    if(w<=0||h<=0||color>15)return;
    int64_t right=(int64_t)x+w,bottom=(int64_t)y+h;
    if(right<=0||bottom<=0||x>=GFX_W||y>=GFX_H)return;
    int l=x<0?0:x,t=y<0?0:y,r=right>GFX_W?GFX_W:(int)right,b=bottom>GFX_H?GFX_H:(int)bottom;
    for(int yy=t;yy<b;yy++)for(int xx=l;xx<r;xx++)gfx_pixel(c,xx,yy,color);
}
bool gfx_line(gfx_canvas_t *c,int x0,int y0,int x1,int y1,uint8_t color){
    /* Bound work even for offscreen commands, and prevent signed overflow. */
    if(color>15||x0<-2048||x0>2047||x1<-2048||x1>2047||y0<-2048||y0>2047||y1<-2048||y1>2047)return false;
    int dx=abs(x1-x0),dy=-abs(y1-y0),sx=x0<x1?1:-1,sy=y0<y1?1:-1,err=dx+dy;
    for(;;){gfx_pixel(c,x0,y0,color);if(x0==x1&&y0==y1)break;
        int e=err*2;if(e>=dy){err+=dy;x0+=sx;}if(e<=dx){err+=dx;y0+=sy;}}
    return true;
}
bool gfx_sprite(gfx_canvas_t *c,int x,int y,unsigned w,unsigned h,const uint8_t *bits,size_t bytes,uint8_t color){
    if(!bits||!w||!h||w>64||h>64||color>15||x<-64||y<-64||x>=GFX_W||y>=GFX_H)return false;
    unsigned stride=(w+7)/8;if(bytes!=(size_t)stride*h)return false;
    for(unsigned yy=0;yy<h;yy++)for(unsigned xx=0;xx<w;xx++)
        if(bits[yy*stride+xx/8]&(0x80u>>(xx%8)))gfx_pixel(c,x+(int)xx,y+(int)yy,color);
    return true;
}
