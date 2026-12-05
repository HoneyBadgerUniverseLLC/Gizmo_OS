#include "gfx_canvas.h"
#include "audio_synth.h"
#include <assert.h>
#include <stdio.h>
#include <limits.h>
static struct {uint32_t a;gfx_canvas_t c;uint32_t b;} guarded;
int main(void){
    guarded.a=0x12345678;guarded.b=0x87654321;gfx_canvas_t *c=&guarded.c;
    gfx_init(c);assert(sizeof c->pixels==38400);assert(gfx_get(c,0,0)==0);
    assert(gfx_palette(c,2,0x7fff));assert(!gfx_palette(c,16,0));assert(!gfx_palette(c,0,0x8000));
    gfx_clear(c,1);assert(gfx_pixel(c,0,0,3)&&gfx_pixel(c,1,0,8));assert(gfx_get(c,0,0)==3&&gfx_get(c,1,0)==8);
    assert(!gfx_pixel(c,-1,0,2)&&!gfx_pixel(c,320,0,3)&&!gfx_pixel(c,0,240,4));
    gfx_rect(c,-4,-4,6,6,9);assert(gfx_get(c,0,0)==9&&gfx_get(c,1,1)==9&&gfx_get(c,2,1)==1);
    gfx_rect(c,INT_MAX,INT_MAX,INT_MAX,INT_MAX,4);gfx_rect(c,319,239,INT_MAX,INT_MAX,7);assert(gfx_get(c,319,239)==7);
    assert(gfx_line(c,-10,-10,10,10,5));for(int i=0;i<=10;i++)assert(gfx_get(c,i,i)==5);
    assert(!gfx_line(c,INT_MIN,0,0,0,5));
    const uint8_t sprite[]={0xa0,0x40};assert(gfx_sprite(c,20,20,3,2,sprite,2,12));
    assert(gfx_get(c,20,20)==12&&gfx_get(c,21,20)==1&&gfx_get(c,22,20)==12&&gfx_get(c,21,21)==12);
    assert(!gfx_sprite(c,20,20,3,2,sprite,1,12));assert(gfx_sprite(c,-1,-1,3,2,sprite,2,10));
    assert(guarded.a==0x12345678&&guarded.b==0x87654321);
    puts("PASS 320x240 packed raster, palette, clipping, transparent sprites, guard bounds");
    audio_synth_t s;int16_t l,r;audio_init(&s);audio_sample(&s,&l,&r);assert(!l&&!r);
    assert(!audio_note(&s,8,AUDIO_SQUARE,440000,255,0,100,0,0));
    assert(!audio_note(&s,0,AUDIO_SQUARE,9000000,255,0,100,0,0));
    assert(!audio_note(&s,0,AUDIO_SQUARE,440000,255,0,100,70,70));
    s.master=255;assert(audio_note(&s,0,AUDIO_SQUARE,440000,255,0,1000,0,0));
    int crossings=0,prev=0;for(unsigned i=0;i<AUDIO_RATE;i++){audio_sample(&s,&l,&r);assert(!r&&l);if(prev<0&&l>0)crossings++;prev=l;}
    assert(crossings>=438&&crossings<=440);audio_sample(&s,&l,&r);assert(!l&&!r);
    assert(audio_note(&s,1,AUDIO_TRIANGLE,220000,255,255,100,10,10));audio_sample(&s,&l,&r);assert(!l&&!r);
    int seen=0;for(unsigned i=1;i<3200;i++){audio_sample(&s,&l,&r);assert(!l);if(r)seen++;}assert(seen>2000&&!r);
    for(unsigned i=0;i<AUDIO_VOICES;i++)assert(audio_note(&s,i,(audio_wave_t)(i%4),440000+i*1000,255,128,100,1,1));
    for(unsigned i=0;i<2000;i++){audio_sample(&s,&l,&r);assert(l>=-32768&&l<=32767&&r>=-32768&&r<=32767);}
    audio_mute(&s);audio_sample(&s,&l,&r);assert(!l&&!r);
    puts("PASS 8-voice 32kHz stereo synthesis, frequency, envelopes, pan, duration, mute");
}
