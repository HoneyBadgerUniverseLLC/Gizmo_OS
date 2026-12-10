#include "coproc.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static cp_worker_t w;
static cp_result_t r;
static void job(unsigned op,const uint8_t *p,unsigned n) {
    cp_job_t j={.id=42,.op=op,.len=n},back;
    if(n) memcpy(j.args,p,n);
    ipc_frame_t f,decoded; uint8_t wire[IPC_MAX_PAYLOAD+5];
    assert(cp_encode(&j,&f)); size_t len=ipc_encode(&f,wire,sizeof wire);
    assert(ipc_decode(wire,len,&decoded)&&cp_decode(&decoded,&back));
    assert(back.id==42 && back.op==op && back.len==n && !memcmp(back.args,j.args,n));
    cp_execute(&w,&back,&r); assert(r.id==42 && r.op==op);
}

/* ---- Life step tests: independent byte-per-cell reference ---- */
#define LIFE_W 64
#define LIFE_H 48
static uint8_t ref_cells[LIFE_W*LIFE_H], ref_next[LIFE_W*LIFE_H];
static unsigned ref_w, ref_h;
static bool ref_wrap, ref_high;

static void ref_clear(unsigned w, unsigned h, bool wrap, bool high) {
    ref_w=w; ref_h=h; ref_wrap=wrap; ref_high=high;
    memset(ref_cells,0,sizeof ref_cells);
    memset(ref_next,0,sizeof ref_next);
}
static int ref_live(unsigned x,unsigned y) {
    if(ref_wrap) { x%=ref_w; y%=ref_h; }
    else if(x>=ref_w||y>=ref_h) return 0;
    return ref_cells[y*ref_w+x];
}
/* Straightforward reference: no bit tricks, no shared code with coproc.c. */
static void ref_step(void) {
    for(unsigned y=0;y<ref_h;y++) for(unsigned x=0;x<ref_w;x++) {
        int n=0;
        for(int dy=-1;dy<=1;dy++) for(int dx=-1;dx<=1;dx++) {
            if(!dx&&!dy) continue;
            int nx=(int)x+dx, ny=(int)y+dy;
            if(nx<0||ny<0||nx>=(int)ref_w||ny>=(int)ref_h) {
                if(!ref_wrap) continue;
                nx=(nx+(int)ref_w)%(int)ref_w;
                ny=(ny+(int)ref_h)%(int)ref_h;
            }
            n+=ref_live((unsigned)nx,(unsigned)ny);
        }
        int live=ref_live(x,y);
        int birth=ref_high?(n==3||n==6):(n==3);
        int survive=(n==2||n==3);
        ref_next[y*ref_w+x]=(uint8_t)(live?survive:birth);
    }
    memcpy(ref_cells,ref_next,sizeof ref_cells);
}
static void ref_put(unsigned x,unsigned y,int v) { ref_cells[y*ref_w+x]=(uint8_t)v; }
static int ref_get(unsigned x,unsigned y) { return ref_cells[y*ref_w+x]; }
static void pack_ref(cp_worker_t *dst,uint32_t off,uint32_t stride) {
    unsigned rows=(ref_h+0u);
    memset(dst->ram+off,0,stride*rows);
    for(unsigned y=0;y<ref_h;y++) for(unsigned x=0;x<ref_w;x++)
        if(ref_get(x,y)) dst->ram[off+y*stride+(x>>3)]|=(uint8_t)(1u<<(x&7));
}
static int compare_ref(const cp_worker_t *w,uint32_t off,uint32_t stride) {
    for(unsigned y=0;y<ref_h;y++) for(unsigned x=0;x<ref_w;x++) {
        unsigned got=(w->ram[off+y*stride+(x>>3)]>>(x&7))&1u;
        if((unsigned)ref_get(x,y)!=got) return 0;
    }
    return 1;
}
static void life_args(uint8_t *a,unsigned w,unsigned h,bool wrap,unsigned rule,
                      uint16_t src,uint16_t dst,uint16_t stride) {
    memset(a,0,CP_LIFE_ARGS);
    a[0]=CP_LIFE_VERSION; a[1]=(uint8_t)w; a[2]=(uint8_t)h;
    a[3]=(uint8_t)(wrap?CP_LIFE_FLAG_WRAP:0); a[4]=(uint8_t)rule;
    a[5]=(uint8_t)src; a[6]=(uint8_t)(src>>8);
    a[7]=(uint8_t)dst; a[8]=(uint8_t)(dst>>8);
    a[9]=(uint8_t)stride; a[10]=(uint8_t)(stride>>8);
}
static uint32_t life_hash(const cp_worker_t *w,uint32_t off,uint32_t stride,unsigned h) {
    uint32_t hash=2166136261u;
    uint32_t row_bytes=stride;
    for(unsigned y=0;y<h;y++) {
        const uint8_t *row=w->ram+off+(size_t)y*stride;
        for(uint32_t i=0;i<row_bytes;i++) { hash^=row[i]; hash*=16777619u; }
    }
    return hash;
}
/* Run one accelerated generation and cross-check it against the reference. */
static void life_case(const char *name,unsigned w_,unsigned h_,bool wrap,unsigned rule,
                      unsigned gens,bool report) {
    const uint16_t src=0x0000, dst=0x0800;
    uint32_t stride=(uint32_t)((w_+7u)/8u);
    memset(w.ram,0,sizeof w.ram);
    pack_ref(&w,src,stride);
    unsigned expect_pop=0, seen_change=0;
    for(unsigned g=0;g<gens;g++) {
        ref_step();
        uint8_t a[CP_LIFE_ARGS];
        life_args(a,w_,h_,wrap,rule,src,dst,(uint16_t)stride);
        job(CP_LIFESTEP,a,CP_LIFE_ARGS);
        assert(r.status==CP_OK && r.len==12);
        expect_pop=0;
        for(unsigned ry=0;ry<h_;ry++) for(unsigned rx=0;rx<w_;rx++)
            expect_pop+=(unsigned)ref_get(rx,ry);
        unsigned got_pop=(unsigned)r.data[0]|((unsigned)r.data[1]<<8);
        assert(got_pop==expect_pop);
        assert(compare_ref(&w,dst,stride));
        uint32_t hash=life_hash(&w,dst,stride,h_);
        assert(((uint32_t)r.data[8]|((uint32_t)r.data[9]<<8)|
                ((uint32_t)r.data[10]<<16)|((uint32_t)r.data[11]<<24))==hash);
        unsigned changed=(unsigned)r.data[4]|((unsigned)r.data[5]<<8);
        seen_change|=changed;
        /* Swap roles: the produced board becomes the next input. */
        memcpy(w.ram+src,w.ram+dst,stride*h_);
    }
    assert(seen_change);
    if(report) printf("PASS life %-22s %2ux%-2u %s %s pop=%u\n",name,w_,h_,
                      wrap?"wrap":"fixed",rule?"high":"conway",expect_pop);
}

int main(void) {
    job(CP_CAPS,NULL,0); assert(r.status==CP_OK && r.len==6 && r.data[4]==1);
    uint8_t mul[]={0x39,0x30,0,0,0x39,0x30,0,0};
    job(CP_MUL32,mul,8); assert(r.status==CP_OK && r.len==8 && !memcmp(r.data,"\xb1\x6c\x15\x09\0\0\0\0",8));
    uint8_t dot[]={255,255,2,0,3,0,4,0}; job(CP_DOT16,dot,8); assert(r.status==CP_OK && r.data[0]==10);
    uint8_t fp[]={0,0,0xc0,0x3f,0,0,0x80,0x40}; job(CP_FMUL,fp,8); assert(r.status==CP_OK && !memcmp(r.data,"\0\0\xc0\x40",4));
    job(CP_SHA256,(const uint8_t *)"abc",3); assert(r.status==CP_OK && r.len==32 && !memcmp(r.data,"\xba\x78\x16\xbf",4));
    job(CP_CRC32,(const uint8_t *)"123456789",9); assert(r.status==CP_OK && !memcmp(r.data,"\x26\x39\xf4\xcb",4));
    uint8_t wr[]={0xfe,0xff,0x12,0x34}; job(CP_RAM_WRITE,wr,4); assert(r.status==CP_OK);
    uint8_t rd[]={0xfe,0xff,2}; job(CP_RAM_READ,rd,3); assert(r.status==CP_OK && r.len==2 && r.data[0]==0x12 && r.data[1]==0x34);
    wr[0]=0xff; job(CP_RAM_WRITE,wr,4); assert(r.status==CP_BAD_ARGS && w.ram[65535]==0x34);
    rd[2]=3; job(CP_RAM_READ,rd,3); assert(r.status==CP_BAD_ARGS);
    job(CP_MUL32,mul,7); assert(r.status==CP_BAD_ARGS); job(99,NULL,0); assert(r.status==CP_UNKNOWN);
    ipc_frame_t f={.version=1,.type=IPC_COPROC_JOB,.len=65}; cp_job_t j; assert(!cp_decode(&f,&j));
    cp_client_t c={0}; uint8_t response[256];
    cp_job_t req={.id=17,.op=CP_MUL32,.len=8};
    memcpy(req.args,mul,8);
    cp_execute(&w,&req,&r);
    assert(cp_result_encode(&r,&f));
    assert(cp_client_fetch(&c,0,response)==CP_EMPTY && !response[0]);
    assert(cp_client_begin(&c,&req,UINT32_MAX-100));
    assert(!cp_client_begin(&c,&req,0));
    assert(cp_client_fetch(&c,0,response)==CP_WAIT && !response[0]);
    f.payload[0]++;
    assert(!cp_client_receive(&c,&f,0));
    f.payload[0]--;
    f.payload[2]++;
    assert(!cp_client_receive(&c,&f,0));
    f.payload[2]--;
    assert(cp_client_receive(&c,&f,0));
    assert(!cp_client_receive(&c,&f,0));
    assert(cp_client_fetch(&c,0,response)==0 && response[0]==12);
    assert(response[1]==17 && response[2]==0 && response[3]==CP_MUL32 && response[4]==0);
    assert(!memcmp(response+5,r.data,8));
    assert(cp_client_fetch(&c,0,response)==CP_EMPTY);
    assert(cp_client_begin(&c,&req,UINT32_MAX-100));
    assert(!cp_client_receive(&c,&f,900));
    assert(cp_client_fetch(&c,900,response)==CP_TIMEOUT && !response[0]);
    assert(cp_client_fetch(&c,900,response)==CP_EMPTY);
    f.len=37; assert(!cp_result_decode(&f,&r));
    f.len=5; f.payload[3]=CP_BAD_ARGS; assert(!cp_result_decode(&f,&r));
    f.len=4; assert(cp_result_decode(&f,&r) && r.status==CP_BAD_ARGS);

    /* ---- Life acceleration ---- */
    { job(CP_LIFE_CAPS,NULL,0); assert(r.status==CP_OK && r.len==9);
      assert(r.data[0]==CP_LIFE_CAPS_VERSION && r.data[1]==CP_LIFE_MAX_DIM);
      uint32_t arena=(uint32_t)r.data[3]|((uint32_t)r.data[4]<<8)|
                     ((uint32_t)r.data[5]<<16)|((uint32_t)r.data[6]<<24);
      assert(arena==CP_ARENA_SIZE && (r.data[7]&CP_LIFE_CAP_WRAP));
      assert(r.data[8]==3);
      job(CP_CAPS,NULL,0); assert(r.data[1]==CP_LIFE_CAPS || r.data[1]==10); }
    { /* glider */
      ref_clear(12,12,false,false);
      unsigned gx=3,gy=3; int gl[5][2]={{1,0},{2,1},{0,2},{1,2},{2,2}};
      for(int i=0;i<5;i++) ref_put(gx+gl[i][0],gy+gl[i][1],1);
      life_case("glider",12,12,false,CP_LIFE_RULE_CONWAY,4,true); }
    { /* blinker */
      ref_clear(10,10,false,false); ref_put(4,5,1); ref_put(5,5,1); ref_put(6,5,1);
      life_case("blinker",10,10,false,CP_LIFE_RULE_CONWAY,2,true); }
    { /* block still life: must not change at all */
      ref_clear(10,10,false,false); ref_put(4,4,1); ref_put(5,4,1); ref_put(4,5,1); ref_put(5,5,1);
      uint32_t stride=2; memset(w.ram,0,sizeof w.ram); pack_ref(&w,0,stride);
      uint8_t a[CP_LIFE_ARGS]; life_args(a,10,10,false,CP_LIFE_RULE_CONWAY,0,0x800,2);
      job(CP_LIFESTEP,a,CP_LIFE_ARGS);
      assert(r.status==CP_OK && r.data[0]==4 && r.data[4]==0);
      printf("PASS life still block unchanged\n"); }
    { /* lightweight spaceship keeps its nine cells and translates */
      ref_clear(20,20,false,false);
      static const int lwss[9][2]={{1,0},{4,0},{0,1},{0,2},{4,2},
                                   {0,3},{1,3},{2,3},{3,3}};
      for(int i=0;i<9;i++) ref_put(6+lwss[i][0],8+lwss[i][1],1);
      life_case("lwss",20,20,false,CP_LIFE_RULE_CONWAY,4,true);
      for(int i=0;i<9;i++) assert(ref_get(6+lwss[i][0]-2,8+lwss[i][1])==1); }
    { /* corner glider with a toroidal boundary */
      ref_clear(9,9,true,false);
      ref_put(1,0,1); ref_put(2,1,1); ref_put(0,2,1); ref_put(1,2,1); ref_put(2,2,1);
      life_case("corner glider wrap",9,9,true,CP_LIFE_RULE_CONWAY,4,true);
      /* It must still be a glider, not a decaying heap. */
      unsigned live=0;
      for(unsigned y=0;y<9;y++) for(unsigned x=0;x<9;x++) live+=(unsigned)ref_get(x,y);
      assert(live==5); }
    { /* HighLife: a dead cell with exactly six neighbours is born */
      /* Six live neighbours around a dead centre. */
      ref_clear(9,9,false,true);
      ref_put(3,3,1); ref_put(4,3,1); ref_put(5,3,1);
      ref_put(3,4,1); ref_put(5,4,1); ref_put(3,5,1);
      uint32_t stride=2; memset(w.ram,0,sizeof w.ram); pack_ref(&w,0,stride);
      uint8_t a[CP_LIFE_ARGS]; life_args(a,9,9,false,CP_LIFE_RULE_HIGHLIFE,0,0x800,2);
      job(CP_LIFESTEP,a,CP_LIFE_ARGS);
      assert(r.status==CP_OK);
      assert(((w.ram[0x800+4*2]>>4)&1u)==1u); /* centre of the 3x3 box is born */
      /* Conway must leave that same dead centre dead. */
      memset(w.ram+0x800,0,64);
      life_args(a,9,9,false,CP_LIFE_RULE_CONWAY,0,0x800,2);
      job(CP_LIFESTEP,a,CP_LIFE_ARGS);
      assert(r.status==CP_OK && ((w.ram[0x800+4*2]>>4)&1u)==0u);
      printf("PASS life highlife B36/S23 differs from Conway\n"); }
    { /* deterministic dense pseudo-random grids, both boundaries and rules */
      for(unsigned rule=0;rule<2;rule++) for(unsigned wrap=0;wrap<2;wrap++) {
        ref_clear(40,30,wrap!=0,rule!=0);
        uint32_t lcg=0x12345678u;
        for(unsigned y=0;y<30;y++) for(unsigned x=0;x<40;x++) {
            lcg=lcg*1664525u+1013904223u;
            if(lcg>>28>=8) ref_put(x,y,1);
        }
        life_case(rule?"dense highlife":"dense conway",40,30,wrap!=0,rule,3,true); }
    }
    { /* stale margin bits beyond the packed width are cleared */
      /* width 9 uses 2 bytes per row, leaving 7 spare bits */
      memset(w.ram,0,sizeof w.ram); memset(w.ram+0x800,0xff,64);
      w.ram[0x800+1]=0xff; w.ram[0x800+3]=0xff;
      uint8_t a[CP_LIFE_ARGS]; life_args(a,9,9,false,CP_LIFE_RULE_CONWAY,0,0x800,2);
      job(CP_LIFESTEP,a,CP_LIFE_ARGS); assert(r.status==CP_OK);
      for(unsigned y=0;y<9;y++) assert((w.ram[0x800+y*2+1]&0xfe)==0);
      printf("PASS life margin bits cleared\n"); }
    { /* every malformed request is refused without writing the destination */
      uint8_t a[CP_LIFE_ARGS];
      uint8_t before[32]; memset(w.ram+0x800,0x5a,sizeof before);
      memcpy(before,w.ram+0x800,sizeof before);
#define REFUSE(desc) do { job(CP_LIFESTEP,a,CP_LIFE_ARGS); \
        assert(r.status==CP_BAD_ARGS); \
        assert(!memcmp(before,w.ram+0x800,sizeof before)); \
        printf("PASS life refuses %s\n",desc); } while(0)
      life_args(a,8,8,false,0,0,0x800,2); a[0]=2; REFUSE("wrong version");
      life_args(a,1,8,false,0,0,0x800,2); REFUSE("width below two");
      life_args(a,8,1,false,0,0,0x800,2); REFUSE("height below two");
      life_args(a,CP_LIFE_MAX_DIM+1,8,false,0,0,0x800,20); REFUSE("width above maximum");
      life_args(a,8,8,false,0,0,0x800,2); a[3]=0x80; REFUSE("unknown flag bit");
      life_args(a,8,8,false,7,0,0x800,2); REFUSE("unknown rule");
      life_args(a,8,8,false,0,0,0x800,0); REFUSE("zero stride");
      life_args(a,9,8,false,0,0,0x800,1); REFUSE("stride below row width");
      life_args(a,8,8,false,0,0xFFF8,0x800,2); REFUSE("source past arena");
      life_args(a,8,8,false,0,0,0xFFF8,2); REFUSE("destination past arena");
      life_args(a,8,8,false,0,0x400,0x400,2); REFUSE("source equals destination");
      life_args(a,8,8,false,0,0x400,0x404,2); REFUSE("overlapping ranges");
      job(CP_LIFESTEP,a,CP_LIFE_ARGS-1); assert(r.status==CP_BAD_ARGS);
      job(CP_LIFE_CAPS,a,3); assert(r.status==CP_BAD_ARGS);
      /* Overlap that only touches the destination tail still fails. */
      life_args(a,8,8,false,0,0x7fc,0x800,2); REFUSE("partially overlapping");
#undef REFUSE
      printf("PASS life malformed input leaves the arena untouched\n"); }

    puts("PASS result framing, one outstanding job, matching, duplicate, timeout and timer wrap");
    puts("PASS ten coprocessor services, framing, invalid requests and arena bounds");
}
