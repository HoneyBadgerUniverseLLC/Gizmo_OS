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
    puts("PASS result framing, one outstanding job, matching, duplicate, timeout and timer wrap");
    puts("PASS eight coprocessor services, framing, invalid requests and arena bounds");
}
