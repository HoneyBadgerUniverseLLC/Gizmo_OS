/* Independent VGA console. RX only until the reverse link is qualified. */
#include "scanout.h"
#include "ipc.h"
#ifdef GIZMO_COPROC
#include "coproc_worker.h"
#endif
#include <hardware/uart.h>
#include <pico/stdlib.h>
static vgatext_t text;
int main(void) {
    vgatext_init(&text);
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
    scanout_init(&text);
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
                    vgatext_write(&text,frame.payload,frame.len);
                }
#ifdef GIZMO_COPROC
                else if(frame.type==IPC_COPROC_JOB) vga_cp_submit(&frame);
#endif
            }
        }
#ifdef GIZMO_COPROC
        vga_cp_poll(&text);
#endif
        scanout_render_row(&text,row);
        if(++row==VGA_HEIGHT) row=0;
    }
}
