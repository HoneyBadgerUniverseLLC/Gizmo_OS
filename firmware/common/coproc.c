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
void cp_execute(cp_worker_t *w,const cp_job_t *j,cp_result_t *r) {
    memset(r,0,sizeof *r); r->id=j->id; r->op=j->op; r->status=CP_BAD_ARGS;
    if(j->len>CP_ARGS_MAX) return;
    const uint8_t *a=j->args;
    switch(j->op) {
    case CP_CAPS:
        if(j->len) return;
        r->data[0]=1; r->data[1]=8; put32(r->data+2,CP_ARENA_SIZE); r->len=6; break;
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
