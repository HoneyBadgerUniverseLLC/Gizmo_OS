/* Independent VGA console. RX only until the reverse link is qualified. */
#include "scanout.h"
#include "ipc.h"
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
    ipc_decoder_t decoder;
    ipc_decoder_init(&decoder);
    bool linked=false;
    scanout_init(&text);
    unsigned row=0;
    for (;;) {
        /* Bound UART work per iteration so display updates cannot starve. */
        for(unsigned i=0;i<64 && uart_is_readable(uart1);++i) {
            ipc_frame_t frame;
            if(ipc_decoder_feed(&decoder,(uint8_t)uart_getc(uart1),&frame) &&
               frame.version==IPC_PROTOCOL_VERSION && frame.type==IPC_CONSOLE && frame.len) {
                if(!linked) { vgatext_clear(&text); linked=true; }
                vgatext_write(&text,frame.payload,frame.len);
            }
        }
        scanout_render_row(&text,row);
        if(++row==VGA_HEIGHT) row=0;
    }
}
