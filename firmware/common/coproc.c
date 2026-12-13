#include "coproc.h"
#include "sha256.h"
#include <string.h>
#include <float.h>
_Static_assert(sizeof(float)==4 && FLT_RADIX==2 && FLT_MANT_DIG==24,"binary32 required");
static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0]|((uint16_t)p[1]<<8)); }
static uint32_t get32(const uint8_t *p) { return (uint32_t)get16(p)|((uint32_t)get16(p+2)<<16); }
static void put32(uint8_t *p,uint32_t v) { for(unsigned i=0;i<4;i++) p[i]=(uint8_t)(v>>(8*i)); }
static void put64(uint8_t *p,uint64_t v) { put32(p,(uint32_t)v); put32(p+4,(uint32_t)(v>>32)); }
static int32_t s16(uint16_t v) { return v<32768u?(int32_t)v:(int32_t)v-65536; }
bool cp_decode(const ipc_frame_t *f,cp_job_t *j) {
    if(f->version!=IPC_PROTOCOL_VERSION || f->type!=IPC_COPROC_JOB || f->len<3 || f->len>IPC_MAX_PAYLOAD) return false;
    memset(j,0,sizeof *j); j->id=get16(f->payload); j->op=f->payload[2]; j->len=f->len-3;
    memcpy(j->args,f->payload+3,j->len); return true;
}
bool cp_encode(const cp_job_t *j,ipc_frame_t *f) {
    if(j->len>CP_ARGS_MAX) return false;
    memset(f,0,sizeof *f); f->version=IPC_PROTOCOL_VERSION; f->type=IPC_COPROC_JOB; f->len=j->len+3;
    f->payload[0]=(uint8_t)j->id; f->payload[1]=(uint8_t)(j->id>>8); f->payload[2]=j->op;
    memcpy(f->payload+3,j->args,j->len); return true;
}

/* Life rule tables: birth and survival neighbour counts per rule ID. */
static uint32_t life_birth_mask(unsigned rule) {
    return rule==CP_LIFE_RULE_HIGHLIFE ? (1u<<3)|(1u<<6) : (1u<<3);
}
static uint32_t life_survive_mask(unsigned rule) {
    (void)rule; /* Conway and HighLife share B3/S23 survival counts. */
    return (1u<<2)|(1u<<3);
}
static unsigned life_cell(const uint8_t *plane,uint32_t stride,unsigned x,unsigned y) {
    return (plane[(size_t)y*stride+(x>>3)]>>(x&7))&1u;
}
static void life_set(uint8_t *plane,uint32_t stride,unsigned x,unsigned y,unsigned live) {
    uint8_t *p=&plane[(size_t)y*stride+(x>>3)];
    uint8_t bit=(uint8_t)(1u<<(x&7));
    *p=(uint8_t)(live?(*p|bit):(*p&(uint8_t)~bit));
}
/* Count the eight neighbours of (x,y); a fixed boundary contributes none. */
static unsigned life_neighbours(const uint8_t *plane,uint32_t stride,
                               unsigned w,unsigned h,unsigned x,unsigned y,bool wrap) {
    unsigned total=0;
    for(int dy=-1;dy<=1;dy++) for(int dx=-1;dx<=1;dx++) {
        if(!dx&&!dy) continue;
        int nx=(int)x+dx, ny=(int)y+dy;
        if(wrap) {
            nx=(nx+(int)w)%(int)w; ny=(ny+(int)h)%(int)h;
        } else if(nx<0||ny<0||nx>=(int)w||ny>=(int)h) continue;
        total+=life_cell(plane,stride,(unsigned)nx,(unsigned)ny);
    }
    return total;
}
/* Validate a Life step job completely before touching any arena byte. */
static bool life_validate(const uint8_t *a,unsigned n,uint32_t *stride,
                         unsigned *w,unsigned *h,bool *wrap,unsigned *rule,
                         uint32_t *src,uint32_t *dst) {
    if(n!=CP_LIFE_ARGS || a[0]!=CP_LIFE_VERSION) return false;
    unsigned width=a[1], height=a[2];
    if(width<2||width>CP_LIFE_MAX_DIM||height<2||height>CP_LIFE_MAX_DIM) return false;
    if(a[3]&(uint8_t)~CP_LIFE_FLAG_WRAP) return false;
    if(a[4]!=CP_LIFE_RULE_CONWAY&&a[4]!=CP_LIFE_RULE_HIGHLIFE) return false;
    uint32_t s=get16(a+5), d=get16(a+7), st=get16(a+9);
    uint32_t row_bytes=(width+7u)/8u;
    if(st<row_bytes) return false;
    uint32_t span=st*(height-1u)+row_bytes;
    if(s+d==0) return false;
    if(s+span>CP_ARENA_SIZE||d+span>CP_ARENA_SIZE) return false;
    /* Disjoint ranges: a streaming read must not observe its own writes. */
    if(s<d+span&&d<s+span) return false;
    *stride=st; *w=width; *h=height; *wrap=(a[3]&CP_LIFE_FLAG_WRAP)!=0;
    *rule=a[4]; *src=s; *dst=d;
    return true;
}
/* Apply one generation. Output bytes are cleared first so stale margin bits
 * in the destination range cannot survive outside the packed width. */
static void life_step(cp_worker_t *w,const uint8_t *a,cp_result_t *r) {
    uint32_t stride,src,dst; unsigned width,height,rule; bool wrap;
    if(!life_validate(a,CP_LIFE_ARGS,&stride,&width,&height,&wrap,&rule,&src,&dst))
        return; /* r->status stays CP_BAD_ARGS and no arena byte changed */
    const uint8_t *from=w->ram+src;
    uint8_t *to=w->ram+dst;
    uint32_t row_bytes=(width+7u)/8u;
    uint32_t span=stride*(height-1u)+row_bytes;
    memset(to,0,span);
    uint32_t birth=life_birth_mask(rule), survive=life_survive_mask(rule);
    uint32_t pop=0, changed=0;
    for(unsigned y=0;y<height;y++) for(unsigned x=0;x<width;x++) {
        unsigned n=life_neighbours(from,stride,width,height,x,y,wrap);
        unsigned live=life_cell(from,stride,x,y);
        unsigned next=live?((survive>>n)&1u):((birth>>n)&1u);
        if(next) { life_set(to,stride,x,y,1); pop++; }
        if(next!=live) changed++;
    }
    /* FNV-1a over the produced rows lets the caller verify the board it
     * downloads is byte-identical to the one the worker computed. */
    uint32_t hash=2166136261u;
    for(unsigned y=0;y<height;y++) {
        const uint8_t *row=to+(size_t)y*stride;
        for(uint32_t i=0;i<row_bytes;i++) { hash^=row[i]; hash*=16777619u; }
    }
    put32(r->data,pop);
    put32(r->data+4,changed);
    put32(r->data+8,hash);
    r->len=12;
    r->status=CP_OK;
}
void cp_execute(cp_worker_t *w,const cp_job_t *j,cp_result_t *r) {
    memset(r,0,sizeof *r); r->id=j->id; r->op=j->op; r->status=CP_BAD_ARGS;
    if(j->len>CP_ARGS_MAX) return;
    const uint8_t *a=j->args;
    switch(j->op) {
    case CP_CAPS:
        if(j->len) return;
        /* Op count covers the contiguous 1..CP_LIFE_CAPS range. Older
         * clients that read only data[0..1] keep working unchanged. */
        r->data[0]=1; r->data[1]=CP_LIFE_CAPS; put32(r->data+2,CP_ARENA_SIZE); r->len=6; break;
    case CP_LIFE_CAPS:
        if(j->len) return;
        r->data[0]=CP_LIFE_CAPS_VERSION;
        r->data[1]=(uint8_t)CP_LIFE_MAX_DIM;
        r->data[2]=(uint8_t)CP_LIFE_MAX_DIM;
        put32(r->data+3,CP_ARENA_SIZE);
        r->data[7]=(uint8_t)(CP_LIFE_CAP_WRAP|CP_LIFE_CAP_HIGHLIFE|CP_LIFE_CAP_STRIDE);
        r->data[8]=(uint8_t)((1u<<CP_LIFE_RULE_CONWAY)|(1u<<CP_LIFE_RULE_HIGHLIFE));
        r->len=9; break;
    case CP_LIFESTEP:
        life_step(w,a,r); return;
    case CP_MUL32:
        if(j->len!=8) return;
        put64(r->data,(uint64_t)get32(a)*get32(a+4)); r->len=8; break;
    case CP_DOT16: {
        if(!j->len || j->len%4) return;
        int64_t sum=0; for(unsigned i=0;i<j->len;i+=4) sum+=(int64_t)s16(get16(a+i))*s16(get16(a+i+2));
        put64(r->data,(uint64_t)sum); r->len=8; break;
    }
    case CP_FMUL: {
        if(j->len!=8) return;
        uint32_t bits=get32(a), other=get32(a+4); float x,y,z;
        memcpy(&x,&bits,4); memcpy(&y,&other,4); z=x*y;
        memcpy(&bits,&z,4); put32(r->data,bits); r->len=4; break;
    }
    case CP_SHA256: sha256(a,j->len,r->data); r->len=32; break;
    case CP_CRC32: {
        uint32_t c=~0u; for(unsigned k=0;k<j->len;k++) { c^=a[k]; for(unsigned i=0;i<8;i++) c=(c>>1)^(0xedb88320u&(0u-(c&1u))); }
        put32(r->data,~c); r->len=4; break;
    }
    case CP_RAM_WRITE: {
        if(j->len<3) return;
        uint32_t off=get16(a),n=j->len-2;
        if(n>CP_ARENA_SIZE-off) return;
        memcpy(w->ram+off,a+2,n); r->data[0]=(uint8_t)n; r->len=1; break;
    }
    case CP_RAM_READ: {
        if(j->len!=3) return;
        uint32_t off=get16(a),n=a[2];
        if(!n || n>sizeof r->data || n>CP_ARENA_SIZE-off) return;
        memcpy(r->data,w->ram+off,n); r->len=(uint8_t)n; break;
    }
    default: r->status=CP_UNKNOWN; return;
    }
    r->status=CP_OK;
}

bool cp_result_encode(const cp_result_t *r,ipc_frame_t *f) {
    if(r->len>sizeof r->data || r->status>CP_UNKNOWN || (r->status && r->len)) return false;
    memset(f,0,sizeof *f); f->version=IPC_PROTOCOL_VERSION; f->type=IPC_COPROC_RESULT; f->len=r->len+4;
    f->payload[0]=(uint8_t)r->id; f->payload[1]=(uint8_t)(r->id>>8);
    f->payload[2]=r->op; f->payload[3]=r->status;
    memcpy(f->payload+4,r->data,r->len); return true;
}
bool cp_result_decode(const ipc_frame_t *f,cp_result_t *r) {
    if(f->version!=IPC_PROTOCOL_VERSION || f->type!=IPC_COPROC_RESULT || f->len<4 ||
       f->len>4+sizeof r->data || f->payload[3]>CP_UNKNOWN || (f->payload[3] && f->len!=4)) return false;
    memset(r,0,sizeof *r); r->id=get16(f->payload); r->op=f->payload[2];
    r->status=f->payload[3]; r->len=f->len-4;
    memcpy(r->data,f->payload+4,r->len); return true;
}
bool cp_client_begin(cp_client_t *c,const cp_job_t *j,uint32_t now) {
    if(c->state!=CP_IDLE || j->len>CP_ARGS_MAX) return false;
    c->state=CP_INFLIGHT; c->id=j->id; c->op=j->op; c->started=now; return true;
}
void cp_client_expire(cp_client_t *c,uint32_t now) {
    if(c->state==CP_INFLIGHT && (uint32_t)(now-c->started)>=CP_TIMEOUT_MS) c->state=CP_EXPIRED;
}
bool cp_client_receive(cp_client_t *c,const ipc_frame_t *f,uint32_t now) {
    cp_client_expire(c,now);
    cp_result_t r;
    if(c->state!=CP_INFLIGHT || !cp_result_decode(f,&r) || r.id!=c->id || r.op!=c->op) return false;
    c->result=r; c->state=CP_COMPLETE; return true;
}
uint8_t cp_client_fetch(cp_client_t *c,uint32_t now,uint8_t response[256]) {
    cp_client_expire(c,now); response[0]=0;
    if(c->state==CP_IDLE) return CP_EMPTY;
    if(c->state==CP_INFLIGHT) return CP_WAIT;
    if(c->state==CP_EXPIRED) { c->state=CP_IDLE; return CP_TIMEOUT; }
    const cp_result_t *r=&c->result;
    response[0]=r->len+4; response[1]=(uint8_t)r->id; response[2]=(uint8_t)(r->id>>8);
    response[3]=r->op; response[4]=r->status;
    memcpy(response+5,r->data,r->len); c->state=CP_IDLE; return 0;
}
