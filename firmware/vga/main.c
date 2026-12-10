/* Independent VGA console. RX only until the reverse link is qualified. */
#include "scanout.h"
#include "ipc.h"
#ifdef GIZMO_COPROC
#include "coproc_worker.h"
#endif
#include <hardware/uart.h>
#include <pico/stdlib.h>
#ifdef GIZMO_VGA_USB_UPDATE
#include <pico/stdio_usb.h>
#endif
static vgatext_t text;
#ifdef GIZMO_VGA_GFX
static gfx_service_t graphics;
static bool display_dirty,rendering,render_gfx,reply_pending;
static unsigned render_row;
static vgatext_t snapshot;
static ipc_frame_t present_reply;
static void send_reply(const ipc_frame_t *reply){
    uint8_t wire[IPC_MAX_PAYLOAD+5];size_t n=ipc_encode(reply,wire,sizeof wire);
    if(n)uart_write_blocking(uart1,wire,n);
}
static bool graphics_job(const ipc_frame_t *f){
    cp_job_t j;cp_result_t r;
    if(!cp_decode(f,&j)||!gfx_service_job(&graphics,&j,&r))return false;
    ipc_frame_t reply;
    if(cp_result_encode(&r,&reply)){
        if(j.op==GFX_PRESENT&&r.status==CP_OK&&!reply_pending){
            present_reply=reply;reply_pending=true;display_dirty=true;
            rendering=false; /* shown canvas is a new complete logical frame */
        } else {
            if(j.op==GFX_MODE&&r.status==CP_OK){display_dirty=true;rendering=false;}
            send_reply(&reply);
        }
    }
    return true;
}
#endif
int main(void) {
#ifdef GIZMO_VGA_USB_UPDATE
    /* USB device only; never claim the display or IPC UART pins. */
    stdio_usb_init();
#endif
    vgatext_init(&text);
#ifdef GIZMO_VGA_GFX
    gfx_service_init(&graphics);
    graphics.stats=scanout_stat;
    gfx_service_splash(&graphics);
#endif
    static const uint8_t intro[]="GizmoOS VGA\r\nWaiting for native RIA console...\r\n";
    vgatext_write(&text,intro,sizeof intro-1);
    uart_init(uart1,115200);
    gpio_set_function(5,GPIO_FUNC_UART);
    gpio_pull_up(5);
#ifdef GIZMO_COPROC_RETURN
    /* Conventional UART TX4 -> RIA RX5; do not reverse console RX5. */
    gpio_set_function(4,GPIO_FUNC_UART);
#endif
    ipc_decoder_t decoder;
    ipc_decoder_init(&decoder);
    bool linked=false;
    ipc_boot_stage_t last_boot_stage=0;
#ifdef GIZMO_VGA_GFX
    /* Finish initial artwork before DMA starts, avoiding the green
     * console flash while the splash is being constructed. */
    scanout_init(&text,&graphics);
#else
    scanout_init(&text);
#endif
#ifdef GIZMO_COPROC
    vga_cp_init();
#endif
#ifndef GIZMO_VGA_GFX
    unsigned row=0;
#endif
    for (;;) {
        /* Bound UART work per iteration so display updates cannot starve. */
        for(unsigned i=0;i<64 && uart_is_readable(uart1);++i) {
            ipc_frame_t frame;
            if(ipc_decoder_feed(&decoder,(uint8_t)uart_getc(uart1),&frame) &&
               frame.version==IPC_PROTOCOL_VERSION) {
                ipc_boot_stage_t stage=ipc_boot_stage(&frame);
                if(stage){
                    if(stage==last_boot_stage)continue;
                    last_boot_stage=stage;
                    if(stage==IPC_BOOT_START){
                        vgatext_clear(&text);linked=false;
#ifdef GIZMO_COPROC
                        vga_cp_reset(); /* the old 65C02 session is gone */
#endif
#ifdef GIZMO_VGA_GFX
                        reply_pending=false; /* old RIA no longer exists */
#endif
                    }
#ifdef GIZMO_VGA_GFX
                    gfx_service_boot_stage(&graphics,stage);
                    rendering=false;display_dirty=true;
#endif
                }
                else if(frame.type==IPC_CONSOLE && frame.len) {
                    last_boot_stage=0;
                    if(!linked) { vgatext_clear(&text); linked=true; }
#ifdef GIZMO_VGA_GFX
                    if(graphics.active){gfx_service_text(&graphics);rendering=false;}
                    display_dirty=true;
#endif
                    vgatext_write(&text,frame.payload,frame.len);
                }
#ifdef GIZMO_COPROC
                else if(frame.type==IPC_COPROC_JOB) {
#ifdef GIZMO_VGA_GFX
                    if(!graphics_job(&frame))
#endif
                    vga_cp_submit(&frame);
                }
#endif
            }
        }
#ifdef GIZMO_COPROC
        vga_cp_poll(&text);
#endif
#ifdef GIZMO_VGA_GFX
        if(!scanout_buffer_ready())continue;
        if(!rendering&&display_dirty){
            render_gfx=graphics.active;
            if(!render_gfx)snapshot=text;
            render_row=0;rendering=true;display_dirty=false;
        }
        if(rendering){
            if(render_row<VGA_HEIGHT){
                if(render_gfx)scanout_render_graphics(&graphics,render_row);
                else scanout_render_row(&snapshot,render_row);
                ++render_row;
            } else if(scanout_try_present()){
                rendering=false;
                if(reply_pending){send_reply(&present_reply);reply_pending=false;}
            }
        }
#else
        scanout_render_row(&text,row);
        if(++row==VGA_HEIGHT)row=0;
#endif
    }
}
