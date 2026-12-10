#include "mgmt_stage.h"
#include "storage_service.h"
#include "sha256.h"
#include <stdio.h>
#include <string.h>
static const char hex[]="0123456789abcdef";
static const char launch[]="runram\r";
static int nibble(char c) {
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    return -1;
}
static bool number(const char *s, unsigned *v) {
    if(strlen(s)<4)return false;
    *v=0;
    for(unsigned i=0;i<4;i++){int n=nibble(s[i]);if(n<0)return false;*v=(*v<<4)|(unsigned)n;}
    return true;
}
static bool reply(char *out,size_t cap,size_t *n,const char *s) {
    size_t len=strlen(s);if(len>=cap)return false;memcpy(out,s,len);*n=len;return true;
}
static void start(mgmt_stage_t *m,const uint8_t *input,uint8_t len,bool ram) {
    m->running=true;m->ready=false;m->done=false;m->interrupted=false;
    m->truncated=false;m->output_len=0;m->input_pos=0;m->input_len=len;
    m->ram_launch=ram;memcpy(m->input,input,len);
}
bool mgmt_stage_command(mgmt_stage_t *m,const char *cmd,char *out,size_t cap,size_t *n) {
    unsigned v; char text[96]; size_t len=strlen(cmd);
    if(!strcmp(cmd,"stage")) {
        snprintf(text,sizeof text,"%u/%u %s",m->used,m->expected,m->sealed?"sealed":"open");
        return reply(out,cap,n,text);
    }
    if(!strcmp(cmd,"result")) {
        snprintf(text,sizeof text,"%s %u %s",m->running?"running":m->done?"done":m->interrupted?"interrupted":"idle",
                 m->output_len,m->truncated?"truncated":"complete");
        return reply(out,cap,n,text);
    }
    if(!strncmp(cmd,"out:",4)&&len==8&&number(cmd+4,&v)&&v<=m->output_len) {
        unsigned take=m->output_len-v;if(take>44)take=44;
        for(unsigned i=0;i<take;i++){uint8_t b=m->output[v+i];text[2*i]=hex[b>>4];text[2*i+1]=hex[b&15];}
        text[2*take]=0;return reply(out,cap,n,text);
    }
    if(!strncmp(cmd,"begin:",6)&&len==10&&number(cmd+6,&v)&&v&&v<=MGMT_STAGE_CAP&&!m->running) {
        m->expected=(uint16_t)v;m->used=0;m->sealed=false;m->done=false;m->interrupted=false;m->output_len=0;m->truncated=false;
        return reply(out,cap,n,"ok");
    }
    if(!strncmp(cmd,"put:",4)&&len>=11&&number(cmd+4,&v)&&cmd[8]==':'&&!( (len-9)&1u)
       &&!m->running&&!m->sealed&&v==m->used&&m->expected) {
        unsigned bytes=(unsigned)(len-9)/2;
        if(bytes>40||bytes>(unsigned)m->expected-m->used)return false;
        uint8_t tmp[40];
        for(unsigned i=0;i<bytes;i++){int a=nibble(cmd[9+2*i]),b=nibble(cmd[10+2*i]);if(a<0||b<0)return false;tmp[i]=(uint8_t)(a*16+b);}
        memcpy(m->image+m->used,tmp,bytes);m->used+=(uint16_t)bytes;
        return reply(out,cap,n,"ok");
    }
    if(!strcmp(cmd,"seal")&&!m->running&&m->expected&&m->used==m->expected) {
        uint8_t hash[32];sha256(m->image,m->used,hash);
        for(unsigned i=0;i<32;i++){text[i*2]=hex[hash[i]>>4];text[i*2+1]=hex[hash[i]&15];}
        text[64]=0;m->sealed=true;return reply(out,cap,n,text);
    }
    if(!strcmp(cmd,"launch")&&m->sealed&&m->ready&&!m->running) {
        start(m,(const uint8_t *)launch,sizeof launch-1,true);
        return reply(out,cap,n,"queued");
    }
    /* The authenticated operator can send one printable shell line, but
       not embedded line endings or control bytes. A single CR is added. */
    if(!strncmp(cmd,"shell:",6)&&len>=8&&len<=86&&!(len&1u)&&m->ready&&!m->running) {
        uint8_t tmp[41]; unsigned bytes=(unsigned)(len-6)/2;
        for(unsigned i=0;i<bytes;i++){
            int a=nibble(cmd[6+2*i]),b=nibble(cmd[7+2*i]);
            if(a<0||b<0)return false;
            unsigned v=(unsigned)(a*16+b);if(v<32||v>126)return false;tmp[i]=(uint8_t)v;
        }
        tmp[bytes]=13;start(m,tmp,(uint8_t)(bytes+1),false);
        return reply(out,cap,n,"queued");
    }
    /* One key per request, not an unbounded terminal buffer. The caller
       must wait for the application's prompt before sending input. */
    if(!strncmp(cmd,"key:",4)&&len==6&&m->running&&!m->prompt_pending&&m->input_pos==m->input_len) {
        int a=nibble(cmd[4]),b=nibble(cmd[5]);if(a<0||b<0)return false;
        unsigned v=(unsigned)(a*16+b);
        if(v!=3&&v!=8&&v!=9&&v!=10&&v!=13&&v!=27&&v!=127&&(v<32||v>126))return false;
        m->input[0]=(uint8_t)v;m->input_len=1;m->input_pos=0;
        return reply(out,cap,n,"queued");
    }
    return false;
}
uint8_t mgmt_stage_service(mgmt_stage_t *m,uint8_t *ram,uint8_t op) {
    uint8_t *r=ram+STORAGE_RESP_ADDR; r[0]=0;
    if(op==MGMT_READY) {
        m->prompt_pending=true;return STORAGE_OK;
    }
    if(op!=MGMT_READ||!m->running||!m->sealed||!m->ram_launch)return STORAGE_UNSUPPORTED;
    const uint8_t *q=ram+STORAGE_REQ_ADDR+13;
    uint32_t off=(uint32_t)q[0]|(uint32_t)q[1]<<8|(uint32_t)q[2]<<16|(uint32_t)q[3]<<24;
    if(off>=m->used)return STORAGE_END;
    unsigned count=m->used-off;if(count>253)count=253;
    r[0]=(uint8_t)(count+2);r[1]=(uint8_t)count;r[2]=0;memcpy(r+3,m->image+off,count);
    return STORAGE_OK;
}
bool mgmt_stage_input(mgmt_stage_t *m,uint8_t *b) {
    if(!m->running||m->prompt_pending||m->input_pos>=m->input_len)return false;
    *b=m->input[m->input_pos++];return true;
}
void mgmt_stage_local_input(mgmt_stage_t *m) {
    m->ready=false;m->prompt_pending=false;
    if(m->running){m->running=false;m->interrupted=true;m->output_len=0;}
    m->input_len=m->input_pos=0;m->ram_launch=false;
}
void mgmt_stage_output(mgmt_stage_t *m,uint8_t b) {
    if(!m->running)return;
    if(m->output_len==sizeof m->output){m->truncated=true;return;}
    m->output[m->output_len++]=b;
}

void mgmt_stage_finish_prompt(mgmt_stage_t *m) {
    if(!m->prompt_pending)return;
    m->prompt_pending=false;
    if(m->running){m->running=false;m->done=true;}
    m->input_len=m->input_pos=0;m->ram_launch=false;
    m->ready=true;
}
