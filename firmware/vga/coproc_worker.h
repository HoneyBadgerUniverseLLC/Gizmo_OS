#ifndef VGA_COPROC_WORKER_H
#define VGA_COPROC_WORKER_H
#include "coproc.h"
#include "vgatext.h"
void vga_cp_init(void);
bool vga_cp_submit(const ipc_frame_t *f);
void vga_cp_poll(vgatext_t *t);
#endif
