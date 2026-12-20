/* SPDX-License-Identifier: GPL-3.0-only
 * Original HB_BADGE instruction-level W65C02S core.
 * Instruction timing, not pin-level bus timing. No host-side application or serial shortcuts.
 */
#include <stdint.h>
#include <string.h>

typedef uint8_t (*read_fn)(uint16_t);
typedef void (*write_fn)(uint16_t, uint8_t);
typedef struct {
    uint64_t cycles;
    uint16_t pc;
    uint8_t a, x, y, sp, p, waiting, stopped;
} hb_cpu;
enum { C=1, Z=2, I=4, D=8, B=16, U=32, V=64, N=128 };

static uint8_t fetch(hb_cpu *s, read_fn r) { uint8_t v=r(s->pc); s->pc++; return v; }
static uint16_t word(hb_cpu *s, read_fn r) {
    uint16_t lo=fetch(s,r); return lo | ((uint16_t)fetch(s,r)<<8);
}
static uint16_t zp_word(read_fn r, uint8_t addr) {
    uint16_t lo=r(addr); return lo | ((uint16_t)r((uint8_t)(addr+1))<<8);
}
static uint16_t vector(read_fn r, uint16_t addr) {
    uint16_t lo=r(addr); return lo | ((uint16_t)r(addr+1)<<8);
}
static void nz(hb_cpu *s,uint8_t v) {
    s->p=(s->p & ~(N|Z)) | (v & N) | (v==0 ? Z:0);
}
static void compare(hb_cpu *s,uint8_t reg,uint8_t value) {
    s->p=(s->p & ~C) | (reg>=value?C:0); nz(s,(uint8_t)(reg-value));
}
static void carry(hb_cpu *s,uint8_t v) { s->p=(s->p & ~C) | (v?C:0); }
/* Decimal helpers support valid packed BCD. Invalid digits fault
 * rather than report unverified silicon-specific behavior. */
static int valid_bcd(uint8_t v) { return (v&15)<10 && (v>>4)<10; }
static int arithmetic(hb_cpu *s,uint8_t v,int subtract) {
    unsigned carry_in=(s->p&C)!=0;
    uint8_t a=s->a;
    int cost=0;
    unsigned sum=a+(subtract?(uint8_t)~v:v)+carry_in;
    unsigned overflow= (~(a^(subtract?(uint8_t)~v:v))&(a^sum)&0x80)!=0;
    unsigned carry_out=sum>255;
    uint8_t result=(uint8_t)sum;
    if(s->p&D) {
        if(!valid_bcd(a)||!valid_bcd(v)) return -1;
        cost=1;
        int left=10*(a>>4)+(a&15), right=10*(v>>4)+(v&15);
        int decimal=subtract?left-right-(1-(int)carry_in):left+right+(int)carry_in;
        carry_out=subtract?decimal>=0:decimal>=100;
        if(!subtract) {
            unsigned low=(a&15)+(v&15)+carry_in;
            if(low>9) low+=6;
            unsigned intermediate=(a&0xf0)+(v&0xf0)+low;
            overflow=(~(a^v)&(a^intermediate)&0x80)!=0;
        }
        if(decimal<0) decimal+=100;
        if(decimal>=100) decimal-=100;
        result=(uint8_t)(((decimal/10)<<4)|(decimal%10));
    }
    s->p=(s->p & ~(C|V)) | (carry_out?C:0) | (overflow?V:0);
    s->a=result; nz(s,result); return cost;
}
static void push(hb_cpu *s,write_fn w,uint8_t v) { w(0x100|s->sp,v); s->sp--; }
static uint8_t pull(hb_cpu *s,read_fn r) { s->sp++; return r(0x100|s->sp); }
static int branch(hb_cpu *s,read_fn r,int taken) {
    int8_t displ=(int8_t)fetch(s,r);
    if(!taken) return 2;
    uint16_t prev=s->pc;
    s->pc=(uint16_t)(prev+displ);
    return 3+((prev^s->pc)&0xff00?1:0);
}
void hb_reset(hb_cpu *s, read_fn r) {
    memset(s,0,sizeof *s); s->p=I|U; s->sp=0xff; s->pc=vector(r,0xfffc);
}
int hb_step(hb_cpu *s,read_fn r,write_fn w,int irq) {
    int n=0; uint8_t v; uint16_t addr,ret;
    /* irq bit 0 is the level-sensitive IRQ; bit 1 is an NMI edge.
     * WAI wakes even with I set; STP only exits through reset. Idle ticks
     * advance emulator time without claiming that hardware executes an opcode. */
    if(s->stopped || (s->waiting && !(irq&3))) {
        s->cycles++; return 1;
    }
    if(s->waiting) s->waiting=0;
    if((irq&2) || ((irq&1) && !(s->p&I))) {
        push(s,w,s->pc>>8); push(s,w,s->pc);
        push(s,w,(s->p|U)&~B);
        s->p=(s->p|I|U)&~D;
        s->pc=vector(r,(irq&2)?0xfffa:0xfffe); s->cycles+=7; return 7;
    }
    uint16_t oldpc=s->pc;
    uint8_t opcode=fetch(s,r);
    switch(opcode) {
    case 0x78: s->p|=I; n=2; break;
    case 0x58: s->p&=~I; n=2; break;
    case 0xd8: s->p&=~D; n=2; break;
    case 0xa9: s->a=fetch(s,r); nz(s,s->a); n=2; break;
    case 0xa2: s->x=fetch(s,r); nz(s,s->x); n=2; break;
    case 0xa0: s->y=fetch(s,r); nz(s,s->y); n=2; break;
    case 0x9a: s->sp=s->x; n=2; break;
    case 0xa5: addr=fetch(s,r); s->a=r(addr); nz(s,s->a); n=3; break;
    case 0xad: addr=word(s,r); s->a=r(addr); nz(s,s->a); n=4; break;
    case 0xa6: addr=fetch(s,r); s->x=r(addr); nz(s,s->x); n=3; break;
    case 0xa4: addr=fetch(s,r); s->y=r(addr); nz(s,s->y); n=3; break;
    case 0x86: addr=fetch(s,r); w(addr,s->x); n=3; break;
    case 0x84: addr=fetch(s,r); w(addr,s->y); n=3; break;
    case 0x64: addr=fetch(s,r); w(addr,0); n=3; break;
    case 0x4c: addr=word(s,r); s->pc=addr; n=3; break;
    case 0x48: push(s,w,s->a); n=3; break;
    case 0x68: s->a=pull(s,r); nz(s,s->a); n=4; break;
    case 0x8d: addr=word(s,r); w(addr,s->a); n=4; break;
    case 0x85: addr=fetch(s,r); w(addr,s->a); n=3; break;
    case 0xbd: addr=word(s,r); ret=(uint16_t)(addr+s->x); s->a=r(ret); nz(s,s->a); n=4+(((addr^ret)&0xff00)!=0); break;
    case 0x20: addr=word(s,r); ret=s->pc-1;
        push(s,w,ret>>8); push(s,w,ret); s->pc=addr; n=6; break;
    case 0x60: ret=pull(s,r); ret|=(uint16_t)pull(s,r)<<8; s->pc=ret+1; n=6; break;
    case 0x40: s->p=(pull(s,r)|U)&~B; ret=pull(s,r); ret|=(uint16_t)pull(s,r)<<8; s->pc=ret; n=6; break;
    case 0xf0: n=branch(s,r,(s->p&Z)!=0); break;
    case 0xd0: n=branch(s,r,(s->p&Z)==0); break;
    case 0x80: n=branch(s,r,1); break;
    case 0xda: push(s,w,s->x); n=3; break;
    case 0xfa: s->x=pull(s,r); nz(s,s->x); n=4; break;
    case 0xe8: s->x++; nz(s,s->x); n=2; break;
    case 0xca: s->x--; nz(s,s->x); n=2; break;
    case 0x88: s->y--; nz(s,s->y); n=2; break;
    case 0x46: addr=fetch(s,r); v=r(addr); carry(s,v&1); v>>=1; w(addr,v); nz(s,v); n=5; break;
    case 0x6a: v=s->a; s->a=(v>>1)|((s->p&C)?0x80:0); carry(s,v&1); nz(s,s->a); n=2; break;
    case 0xe6: addr=fetch(s,r); v=r(addr)+1; w(addr,v); nz(s,v); n=5; break;
    case 0x18: s->p&=~C; n=2; break;
    case 0x38: s->p|=C; n=2; break;
    case 0xb8: s->p&=~V; n=2; break;
    case 0x29: s->a &= fetch(s,r); nz(s,s->a); n=2; break;
    case 0x09: s->a |= fetch(s,r); nz(s,s->a); n=2; break;
    case 0x49: s->a ^= fetch(s,r); nz(s,s->a); n=2; break;
    case 0xc9: compare(s,s->a,fetch(s,r)); n=2; break;
    case 0xe0: compare(s,s->x,fetch(s,r)); n=2; break;
    case 0xc0: compare(s,s->y,fetch(s,r)); n=2; break;
    case 0xaa: s->x=s->a; nz(s,s->x); n=2; break;
    case 0xa8: s->y=s->a; nz(s,s->y); n=2; break;
    case 0x8a: s->a=s->x; nz(s,s->a); n=2; break;
    case 0x98: s->a=s->y; nz(s,s->a); n=2; break;
    case 0xc8: s->y++; nz(s,s->y); n=2; break;
    case 0x5a: push(s,w,s->y); n=3; break;
    case 0x7a: s->y=pull(s,r); nz(s,s->y); n=4; break;
    case 0x90: n=branch(s,r,(s->p&C)==0); break;
    case 0xb0: n=branch(s,r,(s->p&C)!=0); break;
    case 0x30: n=branch(s,r,(s->p&N)!=0); break;
    case 0x10: n=branch(s,r,(s->p&N)==0); break;
    case 0x50: n=branch(s,r,(s->p&V)==0); break;
    case 0x70: n=branch(s,r,(s->p&V)!=0); break;
    case 0xba: s->x=s->sp; nz(s,s->x); n=2; break;
    case 0x24: addr=fetch(s,r); v=r(addr);
        s->p=(s->p & ~(N|V|Z)) | (v&(N|V)) | ((s->a&v)==0?Z:0); n=3; break;
    case 0x4a: carry(s,s->a&1); s->a>>=1; nz(s,s->a); n=2; break;
    case 0x66: addr=fetch(s,r); v=r(addr); ret=(v>>1)|((s->p&C)?0x80:0);
        carry(s,v&1); w(addr,(uint8_t)ret); nz(s,(uint8_t)ret); n=5; break;
    case 0x0a: carry(s,s->a&0x80); s->a<<=1; nz(s,s->a); n=2; break;
    case 0x05: s->a|=r(fetch(s,r)); nz(s,s->a); n=3; break;
    case 0x69: v=fetch(s,r); n=2+arithmetic(s,v,0); goto check_arithmetic;
    case 0x65: v=r(fetch(s,r)); n=3+arithmetic(s,v,0); goto check_arithmetic_zp;
    case 0xe9: v=fetch(s,r); n=2+arithmetic(s,v,1); goto check_arithmetic;
    case 0xe5: v=r(fetch(s,r)); n=3+arithmetic(s,v,1); goto check_arithmetic_zp;
    case 0xf5: v=r((uint8_t)(fetch(s,r)+s->x)); n=4+arithmetic(s,v,1);
        if(n<4) {s->pc=oldpc; return -1;} break;
    check_arithmetic:
        if(n<2) {s->pc=oldpc; return -1;} break;
    check_arithmetic_zp:
        if(n<3) {s->pc=oldpc; return -1;} break;
    case 0xf8: s->p|=D; n=2; break;
    case 0x08: push(s,w,s->p|U|B); n=3; break;
    case 0x28: s->p=(pull(s,r)|U)&~B; n=4; break;
    case 0xc5: compare(s,s->a,r(fetch(s,r))); n=3; break;
    case 0xdd: addr=word(s,r); ret=(uint16_t)(addr+s->x);
        compare(s,s->a,r(ret)); n=4+(((addr^ret)&0xff00)!=0); break;
    case 0xc6: addr=fetch(s,r); v=r(addr)-1; w(addr,v); nz(s,v); n=5; break;
    case 0xea: n=2; break;
    /* Indexed/indirect load/store operations. Zero-page pointers wrap. */
    case 0xb5: addr=(uint8_t)(fetch(s,r)+s->x); s->a=r(addr); nz(s,s->a); n=4; break;
    case 0xb9: addr=word(s,r); ret=(uint16_t)(addr+s->y); s->a=r(ret);
        nz(s,s->a); n=4+(((addr^ret)&0xff00)!=0); break;
    case 0xa1: addr=zp_word(r,(uint8_t)(fetch(s,r)+s->x)); s->a=r(addr); nz(s,s->a); n=6; break;
    case 0xb1: addr=zp_word(r,fetch(s,r)); ret=(uint16_t)(addr+s->y);
        s->a=r(ret); nz(s,s->a); n=5+(((addr^ret)&0xff00)!=0); break;
    case 0xb2: addr=zp_word(r,fetch(s,r)); s->a=r(addr); nz(s,s->a); n=5; break;
    case 0x95: addr=(uint8_t)(fetch(s,r)+s->x); w(addr,s->a); n=4; break;
    case 0x9d: addr=word(s,r); w((uint16_t)(addr+s->x),s->a); n=5; break;
    case 0x99: addr=word(s,r); w((uint16_t)(addr+s->y),s->a); n=5; break;
    case 0x81: addr=zp_word(r,(uint8_t)(fetch(s,r)+s->x)); w(addr,s->a); n=6; break;
    case 0x91: addr=zp_word(r,fetch(s,r)); w((uint16_t)(addr+s->y),s->a); n=6; break;
    case 0x92: addr=zp_word(r,fetch(s,r)); w(addr,s->a); n=5; break;
    case 0x74: addr=(uint8_t)(fetch(s,r)+s->x); w(addr,0); n=4; break;
    case 0x9c: addr=word(s,r); w(addr,0); n=4; break;
    case 0x9e: addr=word(s,r); w((uint16_t)(addr+s->x),0); n=5; break;
    /* Additional documented 6502 addressing modes used by HB BASIC. */
    case 0x01: addr=zp_word(r,(uint8_t)(fetch(s,r)+s->x)); s->a|=r(addr); nz(s,s->a); n=6; break;
    case 0x0d: addr=word(s,r); s->a|=r(addr); nz(s,s->a); n=4; break;
    case 0x11: ret=zp_word(r,fetch(s,r)); addr=(uint16_t)(ret+s->y); s->a|=r(addr); nz(s,s->a); n=5+(((ret^addr)&0xff00)!=0); break;
    case 0x12: addr=zp_word(r,fetch(s,r)); s->a|=r(addr); nz(s,s->a); n=5; break;
    case 0x15: addr=(uint8_t)(fetch(s,r)+s->x); s->a|=r(addr); nz(s,s->a); n=4; break;
    case 0x19: ret=word(s,r); addr=(uint16_t)(ret+s->y); s->a|=r(addr); nz(s,s->a); n=4+(((ret^addr)&0xff00)!=0); break;
    case 0x1d: ret=word(s,r); addr=(uint16_t)(ret+s->x); s->a|=r(addr); nz(s,s->a); n=4+(((ret^addr)&0xff00)!=0); break;
    case 0x21: addr=zp_word(r,(uint8_t)(fetch(s,r)+s->x)); s->a&=r(addr); nz(s,s->a); n=6; break;
    case 0x25: addr=fetch(s,r); s->a&=r(addr); nz(s,s->a); n=3; break;
    case 0x2d: addr=word(s,r); s->a&=r(addr); nz(s,s->a); n=4; break;
    case 0x31: ret=zp_word(r,fetch(s,r)); addr=(uint16_t)(ret+s->y); s->a&=r(addr); nz(s,s->a); n=5+(((ret^addr)&0xff00)!=0); break;
    case 0x32: addr=zp_word(r,fetch(s,r)); s->a&=r(addr); nz(s,s->a); n=5; break;
    case 0x35: addr=(uint8_t)(fetch(s,r)+s->x); s->a&=r(addr); nz(s,s->a); n=4; break;
    case 0x39: ret=word(s,r); addr=(uint16_t)(ret+s->y); s->a&=r(addr); nz(s,s->a); n=4+(((ret^addr)&0xff00)!=0); break;
    case 0x3d: ret=word(s,r); addr=(uint16_t)(ret+s->x); s->a&=r(addr); nz(s,s->a); n=4+(((ret^addr)&0xff00)!=0); break;
    case 0x41: addr=zp_word(r,(uint8_t)(fetch(s,r)+s->x)); s->a^=r(addr); nz(s,s->a); n=6; break;
    case 0x45: addr=fetch(s,r); s->a^=r(addr); nz(s,s->a); n=3; break;
    case 0x4d: addr=word(s,r); s->a^=r(addr); nz(s,s->a); n=4; break;
    case 0x51: ret=zp_word(r,fetch(s,r)); addr=(uint16_t)(ret+s->y); s->a^=r(addr); nz(s,s->a); n=5+(((ret^addr)&0xff00)!=0); break;
    case 0x52: addr=zp_word(r,fetch(s,r)); s->a^=r(addr); nz(s,s->a); n=5; break;
    case 0x55: addr=(uint8_t)(fetch(s,r)+s->x); s->a^=r(addr); nz(s,s->a); n=4; break;
    case 0x59: ret=word(s,r); addr=(uint16_t)(ret+s->y); s->a^=r(addr); nz(s,s->a); n=4+(((ret^addr)&0xff00)!=0); break;
    case 0x5d: ret=word(s,r); addr=(uint16_t)(ret+s->x); s->a^=r(addr); nz(s,s->a); n=4+(((ret^addr)&0xff00)!=0); break;
    case 0xc1: addr=zp_word(r,(uint8_t)(fetch(s,r)+s->x)); compare(s,s->a,r(addr)); n=6; break;
    case 0xcd: addr=word(s,r); compare(s,s->a,r(addr)); n=4; break;
    case 0xd1: ret=zp_word(r,fetch(s,r)); addr=(uint16_t)(ret+s->y); compare(s,s->a,r(addr)); n=5+(((ret^addr)&0xff00)!=0); break;
    case 0xd2: addr=zp_word(r,fetch(s,r)); compare(s,s->a,r(addr)); n=5; break;
    case 0xd5: addr=(uint8_t)(fetch(s,r)+s->x); compare(s,s->a,r(addr)); n=4; break;
    case 0xd9: ret=word(s,r); addr=(uint16_t)(ret+s->y); compare(s,s->a,r(addr)); n=4+(((ret^addr)&0xff00)!=0); break;
    case 0x61: addr=zp_word(r,(uint8_t)(fetch(s,r)+s->x)); n=6;
        { int cost=arithmetic(s,r(addr),0); if(cost<0) {s->pc=oldpc; return -1;} n+=cost; } break;
    case 0x6d: addr=word(s,r); n=4;
        { int cost=arithmetic(s,r(addr),0); if(cost<0) {s->pc=oldpc; return -1;} n+=cost; } break;
    case 0x71: ret=zp_word(r,fetch(s,r)); addr=(uint16_t)(ret+s->y); n=5+(((ret^addr)&0xff00)!=0);
        { int cost=arithmetic(s,r(addr),0); if(cost<0) {s->pc=oldpc; return -1;} n+=cost; } break;
    case 0x72: addr=zp_word(r,fetch(s,r)); n=5;
        { int cost=arithmetic(s,r(addr),0); if(cost<0) {s->pc=oldpc; return -1;} n+=cost; } break;
    case 0x75: addr=(uint8_t)(fetch(s,r)+s->x); n=4;
        { int cost=arithmetic(s,r(addr),0); if(cost<0) {s->pc=oldpc; return -1;} n+=cost; } break;
    case 0x79: ret=word(s,r); addr=(uint16_t)(ret+s->y); n=4+(((ret^addr)&0xff00)!=0);
        { int cost=arithmetic(s,r(addr),0); if(cost<0) {s->pc=oldpc; return -1;} n+=cost; } break;
    case 0x7d: ret=word(s,r); addr=(uint16_t)(ret+s->x); n=4+(((ret^addr)&0xff00)!=0);
        { int cost=arithmetic(s,r(addr),0); if(cost<0) {s->pc=oldpc; return -1;} n+=cost; } break;
    case 0xe1: addr=zp_word(r,(uint8_t)(fetch(s,r)+s->x)); n=6;
        { int cost=arithmetic(s,r(addr),1); if(cost<0) {s->pc=oldpc; return -1;} n+=cost; } break;
    case 0xed: addr=word(s,r); n=4;
        { int cost=arithmetic(s,r(addr),1); if(cost<0) {s->pc=oldpc; return -1;} n+=cost; } break;
    case 0xf1: ret=zp_word(r,fetch(s,r)); addr=(uint16_t)(ret+s->y); n=5+(((ret^addr)&0xff00)!=0);
        { int cost=arithmetic(s,r(addr),1); if(cost<0) {s->pc=oldpc; return -1;} n+=cost; } break;
    case 0xf2: addr=zp_word(r,fetch(s,r)); n=5;
        { int cost=arithmetic(s,r(addr),1); if(cost<0) {s->pc=oldpc; return -1;} n+=cost; } break;
    case 0xf9: ret=word(s,r); addr=(uint16_t)(ret+s->y); n=4+(((ret^addr)&0xff00)!=0);
        { int cost=arithmetic(s,r(addr),1); if(cost<0) {s->pc=oldpc; return -1;} n+=cost; } break;
    case 0xfd: ret=word(s,r); addr=(uint16_t)(ret+s->x); n=4+(((ret^addr)&0xff00)!=0);
        { int cost=arithmetic(s,r(addr),1); if(cost<0) {s->pc=oldpc; return -1;} n+=cost; } break;
    case 0xae: addr=word(s,r); s->x=r(addr); nz(s,s->x); n=4; break;
    case 0xb6: addr=(uint8_t)(fetch(s,r)+s->y); s->x=r(addr); nz(s,s->x); n=4; break;
    case 0xbe: ret=word(s,r); addr=(uint16_t)(ret+s->y); s->x=r(addr); nz(s,s->x); n=4+(((ret^addr)&0xff00)!=0); break;
    case 0xac: addr=word(s,r); s->y=r(addr); nz(s,s->y); n=4; break;
    case 0xb4: addr=(uint8_t)(fetch(s,r)+s->x); s->y=r(addr); nz(s,s->y); n=4; break;
    case 0xbc: ret=word(s,r); addr=(uint16_t)(ret+s->x); s->y=r(addr); nz(s,s->y); n=4+(((ret^addr)&0xff00)!=0); break;
    case 0x8e: addr=word(s,r); w(addr,s->x); n=4; break;
    case 0x96: addr=(uint8_t)(fetch(s,r)+s->y); w(addr,s->x); n=4; break;
    case 0x8c: addr=word(s,r); w(addr,s->y); n=4; break;
    case 0x94: addr=(uint8_t)(fetch(s,r)+s->x); w(addr,s->y); n=4; break;
    case 0xe4: addr=fetch(s,r); compare(s,s->x,r(addr)); n=3; break;
    case 0xec: addr=word(s,r); compare(s,s->x,r(addr)); n=4; break;
    case 0xc4: addr=fetch(s,r); compare(s,s->y,r(addr)); n=3; break;
    case 0xcc: addr=word(s,r); compare(s,s->y,r(addr)); n=4; break;
    case 0x2c: addr=word(s,r); v=r(addr); s->p=(s->p & ~(N|V|Z)) | (v&(N|V)) | ((s->a&v)==0?Z:0); n=4; break;
    case 0x06: addr=fetch(s,r); v=r(addr); carry(s,v&0x80); v<<=1; w(addr,v); nz(s,v); n=5; break;
    case 0x0e: addr=word(s,r); v=r(addr); carry(s,v&0x80); v<<=1; w(addr,v); nz(s,v); n=6; break;
    case 0x16: addr=(uint8_t)(fetch(s,r)+s->x); v=r(addr); carry(s,v&0x80); v<<=1; w(addr,v); nz(s,v); n=6; break;
    case 0x1e: ret=word(s,r); addr=(uint16_t)(ret+s->x); v=r(addr); carry(s,v&0x80); v<<=1; w(addr,v); nz(s,v); n=7; break;
    case 0x26: addr=fetch(s,r); v=r(addr); ret=(v<<1)|((s->p&C)?1:0); carry(s,v&0x80); v=(uint8_t)ret; w(addr,v); nz(s,v); n=5; break;
    case 0x2e: addr=word(s,r); v=r(addr); ret=(v<<1)|((s->p&C)?1:0); carry(s,v&0x80); v=(uint8_t)ret; w(addr,v); nz(s,v); n=6; break;
    case 0x36: addr=(uint8_t)(fetch(s,r)+s->x); v=r(addr); ret=(v<<1)|((s->p&C)?1:0); carry(s,v&0x80); v=(uint8_t)ret; w(addr,v); nz(s,v); n=6; break;
    case 0x3e: ret=word(s,r); addr=(uint16_t)(ret+s->x); v=r(addr); ret=(v<<1)|((s->p&C)?1:0); carry(s,v&0x80); v=(uint8_t)ret; w(addr,v); nz(s,v); n=7; break;
    case 0x4e: addr=word(s,r); v=r(addr); carry(s,v&1); v>>=1; w(addr,v); nz(s,v); n=6; break;
    case 0x56: addr=(uint8_t)(fetch(s,r)+s->x); v=r(addr); carry(s,v&1); v>>=1; w(addr,v); nz(s,v); n=6; break;
    case 0x5e: ret=word(s,r); addr=(uint16_t)(ret+s->x); v=r(addr); carry(s,v&1); v>>=1; w(addr,v); nz(s,v); n=7; break;
    case 0x6e: addr=word(s,r); v=r(addr); ret=(v>>1)|((s->p&C)?0x80:0); carry(s,v&1); v=(uint8_t)ret; w(addr,v); nz(s,v); n=6; break;
    case 0x76: addr=(uint8_t)(fetch(s,r)+s->x); v=r(addr); ret=(v>>1)|((s->p&C)?0x80:0); carry(s,v&1); v=(uint8_t)ret; w(addr,v); nz(s,v); n=6; break;
    case 0x7e: ret=word(s,r); addr=(uint16_t)(ret+s->x); v=r(addr); ret=(v>>1)|((s->p&C)?0x80:0); carry(s,v&1); v=(uint8_t)ret; w(addr,v); nz(s,v); n=7; break;
    case 0xce: addr=word(s,r); v=r(addr); v--; w(addr,v); nz(s,v); n=6; break;
    case 0xd6: addr=(uint8_t)(fetch(s,r)+s->x); v=r(addr); v--; w(addr,v); nz(s,v); n=6; break;
    case 0xde: ret=word(s,r); addr=(uint16_t)(ret+s->x); v=r(addr); v--; w(addr,v); nz(s,v); n=7; break;
    case 0xee: addr=word(s,r); v=r(addr); v++; w(addr,v); nz(s,v); n=6; break;
    case 0xf6: addr=(uint8_t)(fetch(s,r)+s->x); v=r(addr); v++; w(addr,v); nz(s,v); n=6; break;
    case 0xfe: ret=word(s,r); addr=(uint16_t)(ret+s->x); v=r(addr); v++; w(addr,v); nz(s,v); n=7; break;
    case 0x2a: v=s->a; s->a=(v<<1)|((s->p&C)?1:0); carry(s,v&0x80); nz(s,s->a); n=2; break;
    case 0x6c: addr=word(s,r); s->pc=vector(r,addr); n=6; break;
    /* Remaining documented W65C02S instructions. */
    case 0x00: /* BRK consumes the signature byte; B is set on the stack only. */
        (void)fetch(s,r); push(s,w,s->pc>>8); push(s,w,s->pc);
        push(s,w,s->p|B|U); s->p=(s->p|I|U)&~(B|D);
        s->pc=vector(r,0xfffe); n=7; break;
    case 0x04: case 0x14: addr=fetch(s,r); n=5; goto test_modify;
    case 0x0c: case 0x1c: addr=word(s,r); n=6;
    test_modify:
        v=r(addr); s->p=(s->p&~Z)|((s->a&v)?0:Z);
        w(addr,(opcode&0x10)?(uint8_t)(v&~s->a):(uint8_t)(v|s->a)); break;
    case 0x34: addr=(uint8_t)(fetch(s,r)+s->x); n=4; goto bit_memory;
    case 0x3c: ret=word(s,r); addr=(uint16_t)(ret+s->x);
        n=4+(((ret^addr)&0xff00)!=0);
    bit_memory:
        v=r(addr); s->p=(s->p&~(N|V|Z))|(v&(N|V))|((s->a&v)?0:Z); break;
    case 0x89: v=fetch(s,r); s->p=(s->p&~Z)|((s->a&v)?0:Z); n=2; break;
    case 0x1a: s->a++; nz(s,s->a); n=2; break;
    case 0x3a: s->a--; nz(s,s->a); n=2; break;
    case 0x7c: addr=word(s,r); s->pc=vector(r,(uint16_t)(addr+s->x)); n=6; break;
    case 0xcb: s->waiting=1; n=3; break;
    case 0xdb: s->stopped=1; n=3; break;
    default:
        if((opcode&0x0f)==7) { /* RMB/SMB: all eight bit positions. */
            addr=fetch(s,r); v=r(addr); uint8_t mask=(uint8_t)(1u<<((opcode>>4)&7));
            w(addr,(opcode&0x80)?(uint8_t)(v|mask):(uint8_t)(v&~mask)); n=5;
        } else if((opcode&0x0f)==15) { /* BBR/BBS: zero-page operand, then relative. */
            addr=fetch(s,r); v=r(addr);
            int taken=((v>>( (opcode>>4)&7))&1)==((opcode>>7)&1);
            n=branch(s,r,taken)+3;
        } else {
            /* WDC reserved NOPs: documented byte lengths and instruction cycles,
             * not externally visible dummy-read sequences. */
            switch(opcode) {
            case 0x02: case 0x22: case 0x42: case 0x62: case 0x82: case 0xc2: case 0xe2:
                (void)fetch(s,r); n=2; break;
            case 0x44: (void)fetch(s,r); n=3; break;
            case 0x54: case 0xd4: case 0xf4: (void)fetch(s,r); n=4; break;
            case 0x5c: (void)word(s,r); n=8; break;
            case 0xdc: case 0xfc: (void)word(s,r); n=4; break;
            default:
                if((opcode&15)==3 || (opcode&15)==11) n=1;
                else { s->pc=oldpc; return -1; } /* defensive: all 256 defined above */
            }
        }
        break;
    }
    s->cycles+=(unsigned)n; return n;
}
