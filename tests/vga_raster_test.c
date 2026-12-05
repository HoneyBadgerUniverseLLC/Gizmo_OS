#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/common/vga_raster.h"
#include "../firmware/common/ipc.h"
static uint8_t syncs[VGA_SYNC_BYTES];
static uint8_t row[VGA_HTOTAL/8];
static void send(vgatext_t *t,ipc_decoder_t *d,const uint8_t *data,size_t n) {
    assert(n<=IPC_MAX_PAYLOAD);
    ipc_frame_t f={.version=IPC_PROTOCOL_VERSION,.type=IPC_CONSOLE,.len=(uint8_t)n};
    memcpy(f.payload,data,n);
    uint8_t wire[IPC_MAX_PAYLOAD+5];
    size_t count=ipc_encode(&f,wire,sizeof wire);assert(count==n+5);
    ipc_frame_t decoded;
    for(size_t i=0;i<count;++i) {
        bool ready=ipc_decoder_feed(d,wire[i],&decoded);
        assert(ready==(i+1==count));
        if(ready) { assert(decoded.version==IPC_PROTOCOL_VERSION && decoded.type==IPC_CONSOLE);vgatext_write(t,decoded.payload,decoded.len); }
    }
}
int main(void) {
    vga_raster_sync(syncs);
    uint32_t runs[VGA_SYNC_RUNS];vga_raster_sync_runs(runs);
    unsigned pixel=0;
    for(unsigned i=0;i<VGA_SYNC_RUNS;i++){
        uint32_t run=runs[i];unsigned count=(run>>2)+3;
        for(unsigned j=0;j<count;j++,pixel++){
            assert(pixel<VGA_HTOTAL*VGA_VTOTAL);
            assert((run&3)==((syncs[pixel/4]>>(2*(pixel%4)))&3));
        }
    }
    assert(pixel==VGA_HTOTAL*VGA_VTOTAL);
    unsigned safe[3]={VGA_PIX_BYTES/2,VGA_PIX_BYTES/2+32,VGA_PIX_BYTES/2-32};
    assert(vga_swap_window(safe));safe[0]=0;assert(!vga_swap_window(safe));
    safe[0]=VGA_PIX_BYTES;assert(!vga_swap_window(safe));
    puts("PASS compressed sync timing and guarded frame swap window");
    unsigned hlow=0,vlow=0;
    for(unsigned y=0;y<VGA_VTOTAL;++y) for(unsigned x=0;x<VGA_HTOTAL;++x) {
        unsigned i=y*VGA_HTOTAL+x;
        unsigned s=(syncs[i/4]>>(2*(i%4)))&3;
        assert((s&1)==(unsigned)(x<656||x>=752));
        assert(((s>>1)&1)==(unsigned)(y<490||y>=492));
        hlow+=!(s&1);vlow+=!(s&2);
    }
    assert(hlow==96*525 && vlow==2*800);
    vgatext_t t;vgatext_init(&t);ipc_decoder_t d;ipc_decoder_init(&d);
    static const uint8_t banner[]="GizmoOS native kernel\r\ngizmo> ";
    send(&t,&d,banner,sizeof banner-1);
    assert(t.cursor_row==1 && t.cursor_col==7);
    assert(t.cells[0][0].ch=='G' && t.cells[1][0].ch=='g');
    uint8_t a[100];vga_raster_row(&t,0,a);vga_raster_row(&t,1,row);
    assert(!memcmp(a,row,sizeof a));
    unsigned ink=0;
    for(unsigned y=0;y<16;++y) {vga_raster_row(&t,y,row);ink+=row[0]!=0;for(unsigned x=80;x<100;++x)assert(row[x]==0);}
    assert(ink>0);
    vga_raster_row(&t,30,row);assert(row[7]==0xff);
    vga_raster_row(&t,480,row);for(unsigned x=0;x<100;++x)assert(row[x]==0);
    static const uint8_t clear[]={27,'[','2','J',27,'[','H'};
    for(unsigned i=0;i<sizeof clear;++i)send(&t,&d,&clear[i],1);
    assert(t.cursor_col==0&&t.cursor_row==0&&t.cells[0][0].ch==' '&&t.cells[1][0].ch==' ');
    vgatext_putchar(&t,7);assert(t.cursor_col==0);
    puts("PASS: 420000 sync pixel positions, blanking, glyph doubling, cursor, framed console and split clear sequence");
    return 0;
}
