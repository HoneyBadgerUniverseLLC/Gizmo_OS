/* Experimental monochrome VGA: synchronized PIO streams with circular DMA.
 * GPIO11 is the alpha hole, not a DAC output. Leave it as an input. */
#include "scanout.h"
#include "scanout.pio.h"
#include <hardware/clocks.h>
#include <hardware/dma.h>
#include <hardware/pio.h>
#include <pico/stdlib.h>
#include <stdalign.h>
#define GREEN_PIN 16u
#define SYNC_PIN 26u
static alignas(4) uint8_t pixels[VGA_PIX_BYTES];
static alignas(4) uint8_t syncs[VGA_SYNC_BYTES];
#ifdef GIZMO_VGA_GFX
#define RED_PIN 21u
#define BLUE_PIN 10u
static alignas(4) uint8_t red_pixels[VGA_PIX_BYTES],blue_pixels[VGA_PIX_BYTES];
static uintptr_t restart_address[4];
#else
static uintptr_t restart_address[2];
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
    dma_channel_configure(reload,&b,&dma_hw->ch[stream].al3_read_addr_trig,&restart_address[index],1,false);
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
    if (y<VGA_HEIGHT) {
        vga_raster_row(text,y,pixels+y*(VGA_HTOTAL/8u));
#ifdef GIZMO_VGA_GFX
        for(unsigned x=0;x<VGA_HTOTAL/8u;x++) {
            red_pixels[y*(VGA_HTOTAL/8u)+x]=0;blue_pixels[y*(VGA_HTOTAL/8u)+x]=0;
        }
#endif
    }
}
#ifdef GIZMO_VGA_GFX
void scanout_render_graphics(const gfx_service_t *g,unsigned y) {
    if(y<VGA_HEIGHT)gfx_raster_rgb(g,y,red_pixels+y*(VGA_HTOTAL/8u),pixels+y*(VGA_HTOTAL/8u),blue_pixels+y*(VGA_HTOTAL/8u));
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
    vga_raster_sync(syncs);
    for (unsigned y=0;y<VGA_HEIGHT;++y) {
#ifdef GIZMO_VGA_GFX
        if(initial&&initial->active)scanout_render_graphics(initial,y);
        else
#endif
        scanout_render_row(text,y);
    }
    unsigned ps=pio_claim_unused_sm(pio0,true), ss=pio_claim_unused_sm(pio0,true);
    unsigned po=pio_add_program(pio0,&gizmo_vga_pixel_program), so=pio_add_program(pio0,&gizmo_vga_sync_program);
    configure_sm(ps,po,gizmo_vga_pixel_program_get_default_config(po),GREEN_PIN,1);
    configure_sm(ss,so,gizmo_vga_sync_program_get_default_config(so),SYNC_PIN,2);
    unsigned pd=configure_dma(ps,0,pixels,sizeof pixels), sd=configure_dma(ss,1,syncs,sizeof syncs);
    uint32_t dma_mask=(1u<<pd)|(1u<<sd),sm_mask=(1u<<ps)|(1u<<ss);
#ifdef GIZMO_VGA_GFX
    unsigned rs=pio_claim_unused_sm(pio0,true),bs=pio_claim_unused_sm(pio0,true);
    configure_sm(rs,po,gizmo_vga_pixel_program_get_default_config(po),RED_PIN,1);
    configure_sm(bs,po,gizmo_vga_pixel_program_get_default_config(po),BLUE_PIN,1);
    unsigned rd=configure_dma(rs,2,red_pixels,sizeof red_pixels),bd=configure_dma(bs,3,blue_pixels,sizeof blue_pixels);
    dma_mask|=(1u<<rd)|(1u<<bd);sm_mask|=(1u<<rs)|(1u<<bs);
#endif
    dma_start_channel_mask(dma_mask);
    for(unsigned sm=0;sm<4;sm++)if(sm_mask&(1u<<sm))
        while(!pio_sm_is_tx_fifo_full(pio0,sm))tight_loop_contents();
    pio_enable_sm_mask_in_sync(pio0,sm_mask);
}
