/* Core 0 owns renderer and UART; core 1 owns compute jobs and arena.
 * Optional conventional reverse UART trial; default remains forward only. */
#include "coproc_worker.h"
#include <pico/multicore.h>
#include <pico/util/queue.h>
#include <stdio.h>
#ifdef GIZMO_COPROC_RETURN
#include <hardware/uart.h>
#endif
static queue_t jobs,results;
static cp_worker_t worker;
static bool dropped;
static void worker_loop(void) {
    for(;;) { cp_job_t j; cp_result_t r; queue_remove_blocking(&jobs,&j); cp_execute(&worker,&j,&r); queue_add_blocking(&results,&r); }
}
void vga_cp_init(void) {
    queue_init(&jobs,sizeof(cp_job_t),4); queue_init(&results,sizeof(cp_result_t),4);
    multicore_launch_core1(worker_loop);
}
void vga_cp_reset(void) {
    /* Core 1 is a consumer of jobs and producer of results; core 0 removing
     * from the result queue is the same direction as vga_cp_poll. A job that
     * is still executing finishes and is discarded here. */
    cp_result_t r;
    while (queue_try_remove(&results, &r)) { }
    dropped = false;
}

bool vga_cp_submit(const ipc_frame_t *f) {
    cp_job_t j; if(!cp_decode(f,&j)) return false;
    if(!queue_try_add(&jobs,&j)) { dropped=true; return false; } return true;
}
void vga_cp_poll(vgatext_t *t) {
    if(dropped) { static const uint8_t msg[]="\r\n[VGA coproc queue full]\r\n"; vgatext_write(t,msg,sizeof msg-1); dropped=false; }
    cp_result_t r; if(!queue_try_remove(&results,&r)) return;
#ifdef GIZMO_COPROC_RETURN
    ipc_frame_t frame; uint8_t wire[IPC_MAX_PAYLOAD+5];
    if(cp_result_encode(&r,&frame)) {
        size_t n=ipc_encode(&frame,wire,sizeof wire);
        if(n) uart_write_blocking(uart1,wire,n);
    }
#else
    char buf[104];
    int n=snprintf(buf,sizeof buf,"\r\n[CP %u op%u s%u] ",(unsigned)r.id,(unsigned)r.op,(unsigned)r.status);
    if(n<0 || n>(int)sizeof buf-3) return;
    static const char hex[]="0123456789ABCDEF";
    for(unsigned i=0;i<r.len && n+2<(int)sizeof buf-2;i++) { buf[n++]=hex[r.data[i]>>4]; buf[n++]=hex[r.data[i]&15]; }
    buf[n++]='\r'; buf[n++]='\n'; vgatext_write(t,(const uint8_t *)buf,(size_t)n);
#endif
}
