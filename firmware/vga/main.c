/* Independent VGA console. RX only until the reverse link is qualified. */
#include "scanout.h"
#include "ipc.h"
#ifdef GIZMO_COPROC
#include "coproc_worker.h"
#endif
#include <hardware/uart.h>
#include <pico/stdlib.h>
static vgatext_t text;
#ifdef GIZMO_VGA_GFX
static gfx_service_t graphics;
static bool graphics_job(const ipc_frame_t *f){
    cp_job_t j;cp_result_t r;
    if(!cp_decode(f,&j)||!gfx_service_job(&graphics,&j,&r))return false;
    ipc_frame_t reply;uint8_t wire[IPC_MAX_PAYLOAD+5];
    if(cp_result_encode(&r,&reply)){
        size_t n=ipc_encode(&reply,wire,sizeof wire);
        if(n)uart_write_blocking(uart1,wire,n);
    }
    return true;
}
#endif
int main(void) {
    vgatext_init(&text);
#ifdef GIZMO_VGA_GFX
    gfx_service_init(&graphics);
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
    unsigned row=0;
    for (;;) {
        /* Bound UART work per iteration so display updates cannot starve. */
        for(unsigned i=0;i<64 && uart_is_readable(uart1);++i) {
            ipc_frame_t frame;
            if(ipc_decoder_feed(&decoder,(uint8_t)uart_getc(uart1),&frame) &&
               frame.version==IPC_PROTOCOL_VERSION) {
                if(frame.type==IPC_CONSOLE && frame.len) {
                    if(!linked) { vgatext_clear(&text); linked=true; }
#ifdef GIZMO_VGA_GFX
                    gfx_service_text(&graphics); /* shell output restores text */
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
        /* Static boot artwork is already rendered; do not rewrite its
         * DMA buffers until actual console traffic or a graphics mode. */
        if(graphics.splash)continue;
        if(graphics.active)scanout_render_graphics(&graphics,row);
        else
#endif
        scanout_render_row(&text,row);
        if(++row==VGA_HEIGHT) row=0;
    }
}
