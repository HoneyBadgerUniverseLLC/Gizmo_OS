/* Experimental monochrome VGA: synchronized PIO streams with circular DMA.
 * GPIO11 is the alpha hole, not a DAC output. Leave it as an input. */
#include "scanout.h"
#include "scanout.pio.h"
#include <hardware/clocks.h>
#include <hardware/dma.h>
#include <hardware/pio.h>
#include <hardware/sync.h>
#include <pico/stdlib.h>
#include <stdalign.h>
#define GREEN_PIN 16u
#define SYNC_PIN 26u
#ifdef GIZMO_VGA_GFX
#define RED_PIN 21u
#define BLUE_PIN 10u
/* Complete physical frames, never draw into the DMA-owned buffer. */
static alignas(4) uint8_t frames[2][3][VGA_PIX_BYTES];
static alignas(4) uint32_t sync_runs[VGA_SYNC_RUNS];
static unsigned front=0,back=0,rgb_dma[3];
static bool pending;
/* A stream may only be re-pointed while its reader is this far from the
 * buffer boundary. Each word is eight pixels (4.3 us at 25.175 MHz), and
 * the PIO FIFO plus DMA can hold several words, so a 32-byte window could
 * let a reload fire before all three restart words were written, briefly
 * mixing two frames (a torn frame, not a lost sync). 128 bytes gives about
 * 17 us of slack for the three stores below. */
#define SCANOUT_SWAP_MARGIN 128u
static uint32_t frames_presented,swap_deferred;
static volatile uintptr_t restart_address[4];
static uint8_t *plane(unsigned color){return frames[back][color];}
#else
static alignas(4) uint8_t pixels[VGA_PIX_BYTES];
static alignas(4) uint8_t syncs[VGA_SYNC_BYTES];
static volatile uintptr_t restart_address[2];
#endif
static unsigned configure_dma(unsigned sm, unsigned index, uint8_t *data, unsigned size) {
    unsigned stream=dma_claim_unused_channel(true), reload=dma_claim_unused_channel(true);
    restart_address[index]=(uintptr_t)data;
    dma_channel_config a=dma_channel_get_default_config(stream);
    channel_config_set_transfer_data_size(&a,DMA_SIZE_32);
    channel_config_set_read_increment(&a,true);
    channel_config_set_write_increment(&a,false);
    channel_config_set_dreq(&a,pio_get_dreq(pio0,sm,true));
    channel_config_set_chain_to(&a,reload);
    channel_config_set_high_priority(&a,true);
    dma_channel_configure(stream,&a,&pio0->txf[sm],data,size/4u,false);
    dma_channel_config b=dma_channel_get_default_config(reload);
    channel_config_set_transfer_data_size(&b,DMA_SIZE_32);
    channel_config_set_read_increment(&b,false);
    channel_config_set_write_increment(&b,false);
    channel_config_set_high_priority(&b,true);
    dma_channel_configure(reload,&b,&dma_hw->ch[stream].al3_read_addr_trig,(const void *)&restart_address[index],1,false);
    return stream;
}
static void configure_sm(unsigned sm, unsigned offset, pio_sm_config config, unsigned pin, unsigned count) {
    sm_config_set_out_pins(&config,pin,count);
    sm_config_set_out_shift(&config,true,true,32);
    sm_config_set_fifo_join(&config,PIO_FIFO_JOIN_TX);
    sm_config_set_clkdiv(&config,(float)clock_get_hz(clk_sys)/(float)VGA_PIXEL_HZ);
    pio_sm_init(pio0,sm,offset,&config);
    for (unsigned i=0;i<count;++i) pio_gpio_init(pio0,pin+i);
    pio_sm_set_consecutive_pindirs(pio0,sm,pin,count,true);
}
void scanout_render_row(const vgatext_t *text,unsigned y) {
    if(y>=VGA_HEIGHT)return;
#ifdef GIZMO_VGA_GFX
    vga_raster_row(text,y,plane(0)+y*(VGA_HTOTAL/8u));
    for(unsigned x=0;x<VGA_HTOTAL/8u;x++){
        plane(1)[y*(VGA_HTOTAL/8u)+x]=0;
        plane(2)[y*(VGA_HTOTAL/8u)+x]=0;
    }
#else
    vga_raster_row(text,y,pixels+y*(VGA_HTOTAL/8u));
#endif
}
#ifdef GIZMO_VGA_GFX
/* Frame-boundary telemetry for the hardware tests: presented swaps and how
 * often a swap had to wait for a safe window. */
void scanout_stats(uint32_t *presented,uint32_t *deferred) {
    *presented=frames_presented;*deferred=swap_deferred;
}
/* Display health counters exposed through the graphics service.
 *   presented/deferred  swap counts
 *   PIO stalls          fdebug TXSTALL bits, one per state machine, latched
 *                       by the PIO when a stream runs dry. A rising count
 *                       means the pixel stream starved, which shows as a
 *                       horizontal displacement or a dropped line.
 *   plane skew          spread of the three planes' current read offsets. A
 *                       value that stays near zero means red, green and blue
 *                       are scanning the same words; growth means the planes
 *                       are drifting apart, which shows as colour fringing. */
bool scanout_stat(uint8_t which,uint32_t *value) {
    switch(which) {
    case GFX_STAT_PRESENTED:*value=frames_presented;return true;
    case GFX_STAT_DEFERRED:*value=swap_deferred;return true;
    case GFX_STAT_PIO_STALL:*value=(pio0->fdebug>>24)&0xfu;return true;
    case GFX_STAT_PLANE_SKEW:{
        uint32_t lo=0xffffffffu,hi=0;
        for(unsigned i=0;i<3;i++){
            uintptr_t base=(uintptr_t)frames[front][i];
            uintptr_t addr=dma_hw->ch[rgb_dma[i]].read_addr;
            uint32_t off=(uint32_t)(addr>=base&&addr<base+VGA_PIX_BYTES
                                    ? addr-base : VGA_PIX_BYTES);
            if(off<lo)lo=off;
            if(off>hi)hi=off;
        }
        *value=hi-lo;return true;
    }
    default:return false;
    }
}
void scanout_render_graphics(const gfx_service_t *g,unsigned y) {
    if(y<VGA_HEIGHT)gfx_raster_rgb(g,y,plane(1)+y*(VGA_HTOTAL/8u),
                                    plane(0)+y*(VGA_HTOTAL/8u),
                                    plane(2)+y*(VGA_HTOTAL/8u));
}
bool scanout_buffer_ready(void) {
    if(!pending)return true;
    /* DMA may still hold old-frame pixels in its FIFO; they are copies.
     * Reclaim memory only after every stream has entered the new frame. */
    for(unsigned i=0;i<3;i++){
        uintptr_t addr=dma_hw->ch[rgb_dma[i]].read_addr;
        uintptr_t base=(uintptr_t)frames[back][i];
        if(addr<base+SCANOUT_SWAP_MARGIN||addr>=base+VGA_PIX_BYTES-SCANOUT_SWAP_MARGIN){
            swap_deferred++;
            return false;
        }
    }
    unsigned old=front;front=back;back=old;pending=false;
    return true;
}
bool scanout_try_present(void) {
    if(pending)return false;
    unsigned offsets[3];
    for(unsigned i=0;i<3;i++)
        offsets[i]=(unsigned)((uintptr_t)dma_hw->ch[rgb_dma[i]].read_addr-(uintptr_t)frames[front][i]);
    if(!vga_swap_window(offsets))return false;
    /* All three readers are far from the frame boundary. Aligned word
     * writes are complete well before any reload can consume them. */
    __dmb();
    restart_address[0]=(uintptr_t)frames[back][0];
    restart_address[2]=(uintptr_t)frames[back][1];
    restart_address[3]=(uintptr_t)frames[back][2];
    __dmb();
    pending=true;frames_presented++;return true;
}
#endif
#ifdef GIZMO_VGA_GFX
void scanout_init(const vgatext_t *text,const gfx_service_t *initial) {
#else
void scanout_init(const vgatext_t *text) {
#endif
    for (unsigned pin=6;pin<=21;++pin) {
        if(pin==11 || pin==GREEN_PIN) continue;
        gpio_init(pin); gpio_put(pin,false); gpio_set_dir(pin,GPIO_OUT);
    }
    gpio_init(11); gpio_set_dir(11,GPIO_IN);
#ifdef GIZMO_VGA_GFX
    vga_raster_sync_runs(sync_runs);
#else
    vga_raster_sync(syncs);
#endif
    for (unsigned y=0;y<VGA_HEIGHT;++y) {
#ifdef GIZMO_VGA_GFX
        if(initial&&initial->active)scanout_render_graphics(initial,y);
        else
#endif
        scanout_render_row(text,y);
    }
    unsigned ps=pio_claim_unused_sm(pio0,true), ss=pio_claim_unused_sm(pio0,true);
    unsigned po=pio_add_program(pio0,&gizmo_vga_pixel_program);
#ifdef GIZMO_VGA_GFX
    unsigned so=pio_add_program(pio0,&gizmo_vga_sync_runs_program);
#else
    unsigned so=pio_add_program(pio0,&gizmo_vga_sync_program);
#endif
    configure_sm(ps,po,gizmo_vga_pixel_program_get_default_config(po),GREEN_PIN,1);
#ifdef GIZMO_VGA_GFX
    configure_sm(ss,so,gizmo_vga_sync_runs_program_get_default_config(so),SYNC_PIN,2);
    unsigned pd=configure_dma(ps,0,plane(0),VGA_PIX_BYTES);
    unsigned sd=configure_dma(ss,1,(uint8_t *)sync_runs,sizeof sync_runs);
#else
    configure_sm(ss,so,gizmo_vga_sync_program_get_default_config(so),SYNC_PIN,2);
    unsigned pd=configure_dma(ps,0,pixels,sizeof pixels), sd=configure_dma(ss,1,syncs,sizeof syncs);
#endif
    uint32_t dma_mask=(1u<<pd)|(1u<<sd),sm_mask=(1u<<ps)|(1u<<ss);
#ifdef GIZMO_VGA_GFX
    unsigned rs=pio_claim_unused_sm(pio0,true),bs=pio_claim_unused_sm(pio0,true);
    configure_sm(rs,po,gizmo_vga_pixel_program_get_default_config(po),RED_PIN,1);
    configure_sm(bs,po,gizmo_vga_pixel_program_get_default_config(po),BLUE_PIN,1);
    unsigned rd=configure_dma(rs,2,plane(1),VGA_PIX_BYTES),bd=configure_dma(bs,3,plane(2),VGA_PIX_BYTES);
    rgb_dma[0]=pd;rgb_dma[1]=rd;rgb_dma[2]=bd;
    front=0;back=1;
    dma_mask|=(1u<<rd)|(1u<<bd);sm_mask|=(1u<<rs)|(1u<<bs);
#endif
    dma_start_channel_mask(dma_mask);
    for(unsigned sm=0;sm<4;sm++)if(sm_mask&(1u<<sm))
        while(!pio_sm_is_tx_fifo_full(pio0,sm))tight_loop_contents();
    pio_enable_sm_mask_in_sync(pio0,sm_mask);
}
