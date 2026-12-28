// SPDX-License-Identifier: GPL-2.0-or-later
// u'nSP ISA 2.0 interpreter. Instruction semantics follow MAME's unsp core
// (Segher Boessenkool, Ryan Holtz, David Haywood; GPL-2.0+), restructured for speed on ARM11.
#include "gpl.h"
#include <string.h>
#define C M.cpu
#define R M.cpu.r
enum { FN=0x200, FZ=0x100, FS=0x80, FC=0x40 };
#define LIKELY(x) __builtin_expect(!!(x),1)
#define UNLIKELY(x) __builtin_expect(!!(x),0)

static inline u32 getr(unsigned i){
    if (LIKELY(i<6 || i>7)) return R[i];
    return i==7 ? (C.pc&0xffff) : (R[6]|(C.pc>>16));
}
static inline void setr(unsigned i,u32 v){
    v&=0xffff;
    if (LIKELY(i<6 || i>7)) R[i]=v;
    else if (i==7) C.pc=(C.pc&0x3f0000)|v;
    else { R[6]=v&0xffc0; C.pc=(C.pc&0xffff)|((v&0x3f)<<16); }
}
static inline u16 fetch(void){ u16 v=bus_read(C.pc); C.pc=(C.pc+1)&0x3fffff; return v; }
static inline u32 dsaddr(u32 v){ return ((R[6]&0xfc00)<<6)|v; }
static inline void push(u32 v,unsigned i){ u32 a=getr(i); bus_write(a,v); setr(i,a-1); }
static inline u16 pop(unsigned i){ u32 a=(getr(i)+1)&0xffff; setr(i,a); return bus_read(a); }
static inline void nz(u32 v){ u32 f=R[6]&~(FN|FZ); if(v&0x8000)f|=FN; if(!(v&0xffff))f|=FZ; R[6]=f; }
static inline void nzsc(u32 v,u32 a,u32 b){
    u32 f=R[6]&~(FN|FZ|FS|FC);
    if (((v>>16)^((a^b)>>15))&1) f|=FS;
    if (v&0x8000) f|=FN;
    if (!(v&0xffff)) f|=FZ;
    if (v&0x10000) f|=FC;
    R[6]=f;
}
static void bad(const char *w,u16 op){ gpl_log("CPU: %s op %04x at %06x",w,op,C.pc); }

// returns true when *res must be written back
static inline bool alu(unsigned op,u32 a,u32 b,u32 addr,bool fl,u32 *res){
    u32 v;
    switch(op){
    case 0: v=a+b; if(fl)nzsc(v,a,b); break;
    case 1: v=a+b+((R[6]>>6)&1); if(fl)nzsc(v,a,b); break;
    case 2: b=~b&0xffff; v=a+b+1; if(fl)nzsc(v,a,b); break;
    case 3: b=~b&0xffff; v=a+b+((R[6]>>6)&1); if(fl)nzsc(v,a,b); break;
    case 4: b=~b&0xffff; v=a+b+1; if(fl)nzsc(v,a,b); return false;
    case 6: v=-b; if(fl)nz(v); break;
    case 8: v=a^b; if(fl)nz(v); break;
    case 9: v=b; if(fl)nz(v); break;
    case 10: v=a|b; if(fl)nz(v); break;
    case 11: v=a&b; if(fl)nz(v); break;
    case 12: v=a&b; if(fl)nz(v); return false;
    case 13: bus_write(addr,a); return false;
    default: bad("illegal alu",op); return false;
    }
    *res=v; return true;
}
static u32 indirect(unsigned rb,unsigned form,bool ds){
    u32 v=getr(rb),a;
    if(form==3){ v=(v+1)&0xffff; setr(rb,v); if(ds&&!v)R[6]=(R[6]+0x400)&0xffff; }
    a=ds?dsaddr(v):v;
    if(form==1){ setr(rb,v-1); if(ds&&!v)R[6]=(R[6]-0x400)&0xffff; }
    else if(form==2){ v=(v+1)&0xffff; setr(rb,v); if(ds&&!v)R[6]=(R[6]+0x400)&0xffff; }
    return a;
}
static void set_fr(u32 fr){
    C.aq=(fr>>14)&1;
    u32 b=(fr>>13)&1;
    if(b!=C.bnk) for(int i=0;i<4;i++){ u32 t=R[1+i]; R[1+i]=C.bank2[i]; C.bank2[i]=t; }
    C.bnk=b; C.fra=(fr>>12)&1; C.fir_move=(fr>>11)&1; C.sb=(fr>>7)&15;
    C.fiq_en=(fr>>6)&1; C.irq_en=(fr>>5)&1; C.ine=(fr>>4)&1; C.pri=fr&15;
}
static u32 get_fr(void){ return C.aq<<14|C.bnk<<13|C.fra<<12|C.fir_move<<11|C.sb<<7|C.fiq_en<<6|C.irq_en<<5|C.ine<<4|C.pri; }
static inline void bitop_mem(u32 a,unsigned op,unsigned n){
    u16 v=bus_read(a); R[6]=(R[6]&~FZ)|((v>>n&1)?0:FZ);
    if(op==1)bus_write(a,v|1<<n); else if(op==2)bus_write(a,v&~(1<<n)); else if(op==3)bus_write(a,v^1<<n);
}
static inline void bitop_reg(unsigned rd,unsigned op,unsigned n){
    u32 v=getr(rd); R[6]=(R[6]&~FZ)|((v>>n&1)?0:FZ);
    if(op==1)setr(rd,v|1<<n); else if(op==2)setr(rd,v&~(1<<n)); else if(op==3)setr(rd,v^1<<n);
}
static void setmr(u32 v){ R[3]=v&0xffff; R[4]=v>>16; }
static void call(u32 t){ push(C.pc&0xffff,0); push(R[6]|C.pc>>16,0); C.pc=t&0x3fffff; }
static void muls(unsigned rd,unsigned rs,unsigned n,bool rs_only_signed,bool uu){
    u32 a=getr(rd),b=getr(rs); s64 acc=0; u16 vals[16];
    for(unsigned i=0;i<n;i++){
        u16 x=bus_read((a+i)&0xffff),y=bus_read((b+i)&0xffff); vals[i]=x;
        acc+= uu ? (s64)((u32)x*y) : rs_only_signed ? (s64)x*(s16)y : (s64)(s16)x*(s16)y;
    }
    if(C.fra) acc<<=1;
    if(C.fir_move) for(unsigned i=n-1;i>0;i--) bus_write((a+i)&0xffff,vals[i-1]);
    setr(rd,a+n); setr(rs,b+n); C.sb=(acc>>32)&15; setmr((u32)acc);
}
static void ext(void){
    u16 x=fetch(); unsigned f=x>>12,k=x>>4&31; u32 res;
    C.icount-=2;
    if(k==0||k==16){ unsigned ra=(x>>9&7)|(x>>5&8),rb=x&15; u32 a=getr(ra);
        if(alu(f,a,getr(rb),a,ra!=7,&res))setr(ra,res); }
    else if(k==2){ unsigned n=f&7,rb=x&15,rx=x>>9&7; if(!n)n=8; C.icount-=2*n;
        if(x&0x8000) while(n--){ push(R[8+rx],rb); rx=(rx-1)&7; }
        else while(n--){ rx=(rx+1)&7; R[8+rx]=pop(rb); } }
    else if(k==4||k==20){ u16 im=fetch(); unsigned ra=(x>>9&7)|(x>>5&8);
        if(alu(f,getr(x&15),im,0,ra!=7,&res))setr(ra,res); }
    else if(k==6||k==22){ u16 a=fetch(); unsigned ra=(x>>9&7)|(x>>5&8);
        if(alu(f,getr(x&15),f==13?0:bus_read(a),a,ra!=7,&res))setr(ra,res); }
    else if(k==7||k==23){ u16 a=fetch(); unsigned ra=(x>>9&7)|(x>>5&8);
        if(alu(f,getr(ra),getr(x&15),a,true,&res))bus_write(a,res); }
    else if(k>=8&&k<=11){ unsigned rx=(x>>9&7)+8; u32 a0=R[rx]; u32 a=indirect((x&7)+8,x>>3&3,x>>5&1);
        if(alu(f,a0,f==13?0:bus_read(a),a,true,&res))R[rx]=res&0xffff; }
    else if(k>=0x1c){ unsigned rx=(x>>9&7)+8; u32 a=x&63; if(alu(f,R[rx],f==13?0:bus_read(a),a,true,&res))R[rx]=res&0xffff; }
    else if(k>=0x18){ unsigned rx=(x>>9&7)+8; if(alu(f,R[rx],x&63,0,true,&res))R[rx]=res&0xffff; }
    else if(k>=0x0c&&k<=0x0f){ unsigned rx=(x>>9&7)+8; u32 a=(R[5]+(x&63))&0xffff;
        if(alu(f,R[rx],f==13?0:bus_read(a),a,true,&res))R[rx]=res&0xffff; }
    else bad("ext",x);
}
static void divq(void){
    if(C.divq_bit==UINT32_MAX){ C.divq_bit=15; C.divq_dividend=R[4]<<16|R[3]; C.divq_divisor=R[2]; C.divq_a=0; }
    C.aq=C.divq_a>>31;
    u32 in=C.divq_dividend>>15&1;
    if(C.aq) C.divq_a+=C.divq_a+in+C.divq_divisor; else C.divq_a+=C.divq_a+in-C.divq_divisor;
    C.divq_dividend=(C.divq_dividend<<1)+1; C.divq_dividend^=C.divq_a>>31;
    R[3]=C.divq_dividend&0xffff; C.divq_bit--;
}
// Idle fast-forward -------------------------------------------------------
// The firmware spends >90% of its time in two wait loops. Between scheduler events nothing they
// poll can change, so whole iterations are consumed at once. Loop B also advances the game's
// xorshift128 generator each pass; that is replayed natively so the random sequence is unchanged.
#define IDLE_A 0x38b05   // while([1456]==[1457]) ;    wait for the vblank interrupt
#define IDLE_B 0x3c9bb   // main loop wait for the 32 Hz timebase flag [78b1].15
bool g_idle_skip=true; static bool idle_ok; static u32 idle_pc; static s32 idle_ic,idle_d;
static void decode_init(void);
void cpu_reset_idle(void){ decode_init();
    static const u16 a[]={0xfe00,0x990c,0x1456,0x96e4,0xfe00,0x990c,0x1457},b[]={0xfe00,0x990c,0x1180,0x96f4,0x98e4,0x0644},c[]={0xda88,0x2043,0x0b08,0x0001,0xfe00,0x990c,0x130e};
    idle_ok=true; idle_pc=0;
    for(int i=0;i<7;i++)idle_ok&=bus_read(IDLE_A+i)==a[i];
    for(int i=0;i<6;i++)idle_ok&=bus_read(IDLE_B+i)==b[i];
    for(int i=0;i<7;i++)idle_ok&=bus_read(0x3870c+i)==c[i];
    if(!idle_ok)gpl_log("idle loops not recognised: running without fast-forward");
}
#define IDLE_C 0x3b026   // power-on: wait for an interrupt to count [1308] down
#define IDLE_E 0x3c9f2   // screen change: wait for the fade to finish
#define IDLE_D 0x3bafd   // power-on: poll the power button until it has been held long enough
static int poll_tries; static struct { u16 ram[GPL_RAM_WORDS]; __typeof__(M.cpu) cpu; } snap;
void cpu_slice_start(void){ idle_pc=0; poll_tries=0; }
// Same idea for polling loops with calls inside: skip only when a whole pass left memory and registers unchanged.
static void idle_poll(void){
    if(!idle_ok||!g_idle_skip||poll_tries>4)return;
    s32 ic=C.icount; bool same=idle_pc==C.pc; s32 d=idle_ic-ic; C.icount=0;
    if(same&&d>0&&!memcmp(&snap.cpu,&C,sizeof C)&&!memcmp(snap.ram,M.ram,sizeof M.ram)){ if(ic>d)ic-=(ic-1)/d*d; poll_tries=99; }
    else { memcpy(&snap.cpu,&C,sizeof C); memcpy(snap.ram,M.ram,sizeof M.ram); poll_tries++; }
    idle_pc=C.pc; idle_ic=C.icount=ic;
}
static void idle(void){
    if(!idle_ok||!g_idle_skip)return;
    s32 d=idle_ic-C.icount; bool same=idle_pc==C.pc&&d>0,again=same&&d==idle_d; // need two equal passes: a pass may do one-off work
    idle_d=same?d:0; idle_pc=C.pc; idle_ic=C.icount;
    if(!again||C.icount<=d)return;
    if(C.pc==IDLE_A){ if(M.ram[0x1456]==M.ram[0x1457]){ C.icount-=(C.icount-1)/d*d; idle_ic=C.icount; } return; }
    if(M.io[0x8b1]&0x8000)return;
    u32 p=(M.ram[0x1180]|(u32)M.ram[0x1181]<<16)+4; if(!(bus_read(p&0x3fffff)&0x8000))return;
    s32 n=(C.icount-1)/d; u16 *q=&M.ram[0x130e];
    u32 x=q[0]|(u32)q[1]<<16,y=q[2]|(u32)q[3]<<16,z=q[4]|(u32)q[5]<<16,w=q[6]|(u32)q[7]<<16;
    for(s32 i=n;i>0;i--){ u32 t=x^x<<11; x=y; y=z; z=w; w=w^w>>19^t^t>>8; }
    q[0]=x;q[1]=x>>16;q[2]=y;q[3]=y>>16;q[4]=z;q[5]=z>>16;q[6]=w;q[7]=w>>16;
    C.icount-=n*d; idle_ic=C.icount;
}
static void grp_f(u16 op){
    unsigned oa=op>>9&7,ob=op&7;
    switch(op>>6&7){
    case 0:
        if((op&0xffc0)==0xfe00){ R[6]=(R[6]&0x3ff)|(op&63)<<10; C.icount-=2; return; }
        switch(op&0x1f8){
        case 0x20: setr(ob,R[6]>>10&63); C.icount-=2; return;
        case 0x28: { u32 v=getr(ob); R[6]=(R[6]&0x3ff)|(v&63)<<10; C.icount-=2; return; }
        case 0x30: setr(ob,get_fr()); C.icount-=2; return;
        case 0x38: set_fr(getr(ob)); C.icount-=2; return;
        case 0x08: C.icount-=12; setmr((u32)((s32)getr(oa)*(s32)(s16)getr(ob))); return;
        } break;
    case 1:
        if((op&0xf3c0)==0xf040){ u32 t=(op&63)<<16|fetch(); C.icount-=9; call(t); return; }
        if((op&0xf3c0)==0xf240){ u32 a=fetch(); C.icount-=7; if(op&0x400)a=dsaddr(a); bitop_mem(a,op>>4&3,op&15); return; }
        break;
    case 2: if((op&0xffc0)==0xfe80){ u32 t=(op&63)<<16|fetch(); C.pc=t; C.icount-=5; if(UNLIKELY(t==IDLE_D))idle_poll(); return; }
        C.icount-=60; muls(oa,ob,(op>>3&7)?(op>>3&7):16,true,false); return;
    case 3: if((op&0xffc0)==0xfec0){ C.pc=(R[4]&63)<<16|R[3]; C.icount-=5; return; }
        C.icount-=60; muls(oa,ob,(op>>3&7)+8,true,false); return;
    case 4: if((op&0x1f8)==0x108){ C.icount-=12; setmr((u32)((s32)(s16)getr(oa)*(s32)(s16)getr(ob))); return; } break;
    case 5:
        C.icount-=3;
        if(!(op&0x20)) switch(op&15){
            case 0: C.irq_en=C.fiq_en=0; return;
            case 1: C.irq_en=1; C.fiq_en=0; return;
            case 2: C.irq_en=0; C.fiq_en=1; return;
            case 3: C.irq_en=C.fiq_en=1; return;
            case 4: C.fir_move=1; return;
            case 5: C.fir_move=0; return;
            case 6: C.fra=0; return;
            case 7: C.fra=1; return;
            case 8: C.irq_en=0; return;
            case 9: C.irq_en=1; return;
            case 10: set_fr(get_fr()&~0x2000); return;
            case 11: set_fr(get_fr()|0x2000); return;
            case 12: C.fiq_en=0; return;
            case 13: C.ine=0; return;
            case 14: C.fiq_en=1; return;
            case 15: C.ine=1; return;
        } else switch(op&7){
            case 1: call((R[4]&63)<<16|R[3]); C.icount-=6; return;
            case 3: divq(); return;
            case 4: { u32 v=R[4]; if(v&0x8000)v=~v&0xffff; R[2]=(v?__builtin_clz(v)-16:16)-1; return; }
            case 5: return;
        } break;
    case 6: if(LIKELY(op==0xff80)){ ext(); return; }
        C.icount-=60; muls(oa,ob,(op>>3&7)?(op>>3&7):16,false,false); return;
    case 7: C.icount-=60; muls(oa,ob,(op>>3&7)+8,false,false); return;
    }
    bad("fxxx",op);
}
static void grp_e(u16 op){
    unsigned rd=op>>9&7,rs=op&7,b=op>>4&3;
    C.icount-=4;
    if((op&0x1c8)==0x000){ bitop_reg(rd,b,getr(rs)&15); return; }
    if((op&0x1c0)==0x040){ bitop_reg(rd,b,op&15); return; }
    if((op&0x1c0)==0x180){ bitop_mem(getr(rd),b,op&15); return; }
    if((op&0x1c0)==0x1c0){ bitop_mem(dsaddr(getr(rd)),b,op&15); return; }
    if((op&0x1c8)==0x100){ bitop_mem(getr(rd),b,getr(rs)&15); return; }
    if((op&0x1c8)==0x140){ bitop_mem(dsaddr(getr(rd)),b,getr(rs)&15); return; }
    if((op&0x1f8)==0x008){ C.icount-=8; setmr(getr(rd)*getr(rs)); return; }
    if((op&0x180)==0x080){ C.icount-=60; unsigned n=op>>3&15; muls(rd,rs,n?n:16,false,true); return; }
    if((op&0x188)==0x108){
        u32 v=getr(rd),s=getr(rs)&31;
        switch(op>>4&7){
        case 0: setr(rd,(u32)((s32)(s16)v>>s)); return;
        case 1: { u32 t=(u32)((s32)(v<<16)>>s); R[3]|=t&0xffff; R[4]=t>>16; return; }
        case 2: setr(rd,s>15?0:v<<s); return;
        case 3: { u32 t=v<<s; R[3]=t&0xffff; R[4]|=t>>16; return; }
        case 4: setr(rd,v>>s); return;
        case 5: { u32 t=(v<<16)>>s; R[3]|=t&0xffff; R[4]=t>>16; return; }
        case 6: s&=15; setr(rd,v<<s|v>>(16-s)); return;
        case 7: s&=15; setr(rd,v>>s|v<<(16-s)); return;
        }
    }
    bad("exxx",op);
}
static inline bool cond(unsigned c){
    u32 f=R[6];
    switch(c){
    case 0: return !(f&FC); case 1: return f&FC; case 2: return !(f&FS); case 3: return f&FS;
    case 4: return !(f&FZ); case 5: return f&FZ; case 6: return !(f&FN); case 7: return f&FN;
    case 8: return (f&(FZ|FC))!=FC; case 9: return (f&(FZ|FC))==FC;
    case 10: return f&(FZ|FS); case 11: return !(f&(FZ|FS));
    case 12: return !(f&FN)==!(f&FS); case 13: return !(f&FN)!=!(f&FS);
    default: return true;
    }
}
static void step(void){
    u16 op=fetch();
    unsigned o0=op>>12,oa=op>>9&7,o1=op>>6&7,on=op>>3&7,ob=op&7;
    if(o0==15){ grp_f(op); return; }
    if(oa==7&&o1<2){
        if(cond(o0)){ C.icount-=4; if(o1){ C.pc=(C.pc-(op&63))&0x3fffff; if(UNLIKELY(C.pc==IDLE_A||C.pc==IDLE_B))idle(); else if(UNLIKELY(C.pc==IDLE_C||C.pc==IDLE_E))idle_poll(); } else C.pc=(C.pc+(op&63))&0x3fffff; } else C.icount-=2;
        return;
    }
    if(o0==14){ grp_e(op); return; }
    if(o1==2){
        if(o0==13){ unsigned r=oa,n=on; C.icount-=4+2*n; while(n--)push(getr(r--),ob); return; }
        if(op==0x9a98){
            C.icount-=8;
            if(C.ine) set_fr(pop(0));
            u32 sr=pop(0),pc=pop(0); setr(6,sr); C.pc=(C.pc&0x3f0000)|pc;
            if(C.in_fiq)C.in_fiq=0; else C.in_irq=0;
            return;
        }
        if(o0==9){ unsigned r=oa,n=on; C.icount-=4+2*n; while(n--)setr(++r,pop(ob)); return; }
        bad("op1=2",op); return;
    }
    u32 a=getr(oa),b=0,addr=0,res;
    switch(o1){
    case 0: C.icount-=6; addr=(R[5]+(op&63))&0xffff; if(o0!=13)b=bus_read(addr); break;
    case 1: C.icount-=2; b=op&63; break;
    case 3: C.icount-=6; addr=indirect(ob,on&3,on>>2); if(o0!=13)b=bus_read(addr); break;
    case 4:
        switch(on){
        case 0: C.icount-=3; b=getr(ob); break;
        case 1: C.icount-=4; a=getr(ob); b=fetch(); break;
        case 2: C.icount-=7; a=getr(ob); addr=fetch(); if(o0!=13)b=bus_read(addr); break;
        case 3: { C.icount-=7; b=a; a=getr(ob); addr=fetch();
                  if(o0==13){ bus_write(addr,b); return; }
                  if(alu(o0,a,b,addr,oa!=7,&res))bus_write(addr,res); return; }
        default: { C.icount-=3; u32 s=getr(ob)<<4|C.sb; if(s&0x80000)s|=0xf00000; s>>=on-3; C.sb=s&15; b=s>>4&0xffff; }
        } break;
    case 5: C.icount-=3;
        if(on&4){ u32 s=(getr(ob)<<4|C.sb)>>(on-3); C.sb=s&15; b=s>>4&0xffff; }
        else { u32 s=(C.sb<<16|getr(ob))<<(on+1); C.sb=s>>16&15; b=s&0xffff; } break;
    case 6: { C.icount-=3; u32 s=(C.sb<<16|getr(ob))<<4|C.sb;
        if(on&4){ s>>=on-3; C.sb=s&15; } else { s<<=on+1; C.sb=s>>20&15; } b=s>>4&0xffff; break; }
    case 7: C.icount-=5; addr=op&63; if(o0!=13)b=bus_read(addr); break;
    }
    if(oa==7)C.icount-=2;
    if(alu(o0,a,b,addr,oa!=7,&res))setr(oa,res);
}
static void interrupts(void){
    if(C.lines&1){
        if(C.fiq_en&&!C.in_fiq){ C.in_fiq=1; push(C.pc&0xffff,0); push(R[6]|C.pc>>16,0); C.pc=bus_read(0xfff6); R[6]=0; }
        return;
    }
    int n=__builtin_ctz(C.lines>>1);
    if((!C.ine&&C.in_irq)||C.pri<=(u32)n||!C.irq_en)return;
    idle_pc=0; C.in_irq=1; push(C.pc&0xffff,0); push(R[6]|C.pc>>16,0);
    if(C.ine){ push(get_fr(),0); C.pri=n; }
    C.pc=bus_read(0xfff8+n); R[6]=0;
}
#ifdef PROFILE
u32 g_prof[0x40000]; u64 g_ops;
#endif
static void run_reference(void){
    while(C.icount>0){
#ifdef PROFILE
        g_ops++; if(C.pc<0x40000u)g_prof[C.pc]++;
#endif
        step();
        if(UNLIKELY(C.lines)) interrupts();
        if(UNLIKELY(C.halted)) return;
    }
}
// Fast loop. Handles the common instruction forms on r0-r5 with the program counter, cycle count and flags
// in locals; anything else is synchronised back to the machine state and given to step(), which remains the
// reference. The two must stay bit-identical: tools/test.sh compares them (host option -slowcpu).
bool g_slow_cpu;
#define FLAGS() ((nf&0x8000?FN:0)|(zf&0xffff?0:FZ)|(cv>>16&1?FC:0)|(((cv>>16)^(xs>>15))&1?FS:0))
#define OUT() (r[6]=(r[6]&~0x3c0u)|FLAGS(),C.pc=pc,C.icount=ic)
#define IN() (pc=C.pc,ic=C.icount,nf=r[6]&FN?0x8000:0,zf=r[6]&FZ?0:1,cv=r[6]&FC?0x10000:0,xs=!(r[6]&FS)!=!(r[6]&FC)?0x8000:0)
#define RD(d,ad) do{ u32 q_=(ad); if(LIKELY(q_<GPL_RAM_WORDS))d=ram[q_]; else if(LIKELY(q_>=GPL_ROM_BASE))d=rom_word(q_-GPL_ROM_BASE); \
    else { OUT(); d=bus_read(q_); ic=C.icount; slow=true; } }while(0)
#define WR(ad,v) do{ u32 q_=(ad); if(LIKELY(q_<GPL_RAM_WORDS))ram[q_]=(v); else if(q_<GPL_ROM_BASE){ OUT(); bus_write(q_,(v)); ic=C.icount; slow=true; } }while(0)
#define DS(v) ((r[6]&0xfc00)<<6|(v))
// One-step decode of the most frequent forms, indexed by the opcode without its low three bits.
enum { K_OTHER,K_JNE_F,K_JNE_B,K_JE_F,K_JE_B,K_JMP_F,K_JMP_B,K_DS,K_LD_BP,K_LD_I6,K_LD_R,K_LD_I16,K_LD_M,K_LD_D,K_LD_D_INC,K_LD_I,K_ST_BP,K_ST_D,K_ST_D_INC,K_ST_I,K_ST_I_INC,K_ST_M,
    K_ADD_I6,K_ADD_R,K_ADD_I16,K_ADC_I6,K_CMP_I6,K_CMP_R,K_CMP_I16,K_AND_I16,K_SHR };
static u8 kind[8192];
static void decode_init(void){
    if(kind[0x9000>>3])return;
    for(unsigned i=0;i<8192;i++){ unsigned op=i<<3,o0=op>>12,oa=op>>9&7,o1=op>>6&7,on=op>>3&7; u8 k=K_OTHER;
        if(oa==7&&o1<2){ if(o0==4)k=K_JNE_F+o1; else if(o0==5)k=K_JE_F+o1; else if(o0==14)k=K_JMP_F+o1; }
        else if((op&0xffc0)==0xfe00)k=K_DS;
        else if(oa<6)switch(o0<<8|o1<<4|(o1==0||o1==1?0:on)){
            case 0x900:k=K_LD_BP;break; case 0x910:k=K_LD_I6;break; case 0x940:k=K_LD_R;break; case 0x941:k=K_LD_I16;break; case 0x942:k=K_LD_M;break;
            case 0x934:k=K_LD_D;break; case 0x936:k=K_LD_D_INC;break; case 0x930:k=K_LD_I;break;
            case 0xd00:k=K_ST_BP;break; case 0xd34:k=K_ST_D;break; case 0xd36:k=K_ST_D_INC;break; case 0xd30:k=K_ST_I;break; case 0xd32:k=K_ST_I_INC;break; case 0xd43:k=K_ST_M;break;
            case 0x010:k=K_ADD_I6;break; case 0x040:k=K_ADD_R;break; case 0x041:k=K_ADD_I16;break; case 0x110:k=K_ADC_I6;break;
            case 0x410:k=K_CMP_I6;break; case 0x440:k=K_CMP_R;break; case 0x441:k=K_CMP_I16;break; case 0xb41:k=K_AND_I16;break;
            case 0x944:case 0x945:case 0x946:case 0x947:k=K_SHR;break; }
        kind[i]=k; }
}
#define LOGIC(x) (nf=zf=(x))
#define ARITH(A,B,CI) do{ u32 a_=(A),b_=(B); v=a_+b_+(CI); nf=zf=cv=v; xs=a_^b_; }while(0)
#define OA (op>>9&7)
#define OB (op&7)
#define NEXT { if(UNLIKELY(slow))goto check; continue; }
void cpu_run(void){
    if(UNLIKELY(g_slow_cpu)){ run_reference(); return; }
    u32 *const r=C.r; u16 *const ram=M.ram; const u16 *const code=g_rom-GPL_ROM_BASE;
    u32 pc,nf,zf,cv,xs; s32 ic;
    if(C.lines&&C.icount>0){ step(); if(C.lines)interrupts(); if(C.halted)return; } // take a pending interrupt first
    IN();
    if(UNLIKELY(pc<GPL_ROM_BASE)){ run_reference(); return; }
    while(ic>0){
        bool slow=false; u32 op=code[pc]; u32 a,b,addr,v;
#ifdef PROFILE
        g_ops++; if(pc<0x40000u)g_prof[pc]++;
#endif
        switch(kind[op>>3]){
        case K_JNE_F: pc++; if(zf&0xffff){ pc+=op&63; ic-=4; } else ic-=2; continue;
        case K_JE_F:  pc++; if(!(zf&0xffff)){ pc+=op&63; ic-=4; } else ic-=2; continue;
        case K_JMP_F: pc+=1+(op&63); ic-=4; continue;
        case K_JNE_B: pc++; if(!(zf&0xffff)){ ic-=2; continue; } goto back;
        case K_JE_B:  pc++; if(zf&0xffff){ ic-=2; continue; } goto back;
        case K_JMP_B: pc++;
        back: ic-=4; pc-=op&63;
            if(UNLIKELY(pc==IDLE_A||pc==IDLE_B)){ OUT(); idle(); ic=C.icount; }
            else if(UNLIKELY(pc==IDLE_C||pc==IDLE_E)){ OUT(); idle_poll(); ic=C.icount; }
            continue;
        case K_DS: r[6]=(r[6]&0x3ff)|(op&63)<<10; ic-=2; pc++; continue;
        case K_LD_BP: pc++; ic-=6; RD(b,(r[5]+(op&63))&0xffff); LOGIC(b); r[OA]=b; NEXT
        case K_LD_I6: pc++; ic-=2; b=op&63; LOGIC(b); r[OA]=b; continue;
        case K_LD_I16: ic-=4; b=code[pc+1]; pc+=2; LOGIC(b); r[OA]=b; continue;
        case K_LD_M: ic-=7; addr=code[pc+1]; pc+=2; RD(b,addr); LOGIC(b); r[OA]=b; NEXT
        case K_ST_BP: pc++; ic-=6; WR((r[5]+(op&63))&0xffff,r[OA]); NEXT
        case K_ST_M: ic-=7; addr=code[pc+1]; pc+=2; WR(addr,r[OA]); NEXT
        case K_ADD_I6: pc++; ic-=2; ARITH(r[OA],op&63,0); r[OA]=v&0xffff; continue;
        case K_ADC_I6: pc++; ic-=2; ARITH(r[OA],op&63,cv>>16&1); r[OA]=v&0xffff; continue;
        case K_CMP_I6: pc++; ic-=2; ARITH(r[OA],~op&63|0xffc0,1); continue;
        #define NEED_OB if(UNLIKELY(OB>=6))break;
        case K_LD_R: NEED_OB pc++; ic-=3; b=r[OB]; LOGIC(b); r[OA]=b; continue;
        case K_LD_D: NEED_OB pc++; ic-=6; addr=DS(r[OB]); RD(b,addr); LOGIC(b); r[OA]=b; NEXT
        case K_LD_I: NEED_OB pc++; ic-=6; RD(b,r[OB]); LOGIC(b); r[OA]=b; NEXT
        case K_ST_D: NEED_OB pc++; ic-=6; addr=DS(r[OB]); WR(addr,r[OA]); NEXT
        case K_ST_I: NEED_OB pc++; ic-=6; WR(r[OB],r[OA]); NEXT
        case K_ADD_R: NEED_OB pc++; ic-=3; ARITH(r[OA],r[OB],0); r[OA]=v&0xffff; continue;
        case K_ADD_I16: NEED_OB ic-=4; b=code[pc+1]; pc+=2; ARITH(r[OB],b,0); r[OA]=v&0xffff; continue;
        case K_CMP_R: NEED_OB pc++; ic-=3; ARITH(r[OA],r[OB]^0xffff,1); continue;
        case K_CMP_I16: NEED_OB ic-=4; b=code[pc+1]; pc+=2; ARITH(r[OB],b^0xffff,1); continue;
        case K_AND_I16: NEED_OB ic-=4; b=code[pc+1]&r[OB]; pc+=2; LOGIC(b); r[OA]=b; continue;
        // post-increment: the register is stepped before the access but after the old value was read
        case K_LD_D_INC: NEED_OB { pc++; ic-=6; u32 w=r[OB]; addr=DS(w); w=(w+1)&0xffff; r[OB]=w; if(UNLIKELY(!w))r[6]=(r[6]+0x400)&0xffff; RD(b,addr); LOGIC(b); r[OA]=b; NEXT }
        case K_ST_D_INC: NEED_OB { pc++; ic-=6; a=r[OA]; u32 w=r[OB]; addr=DS(w); w=(w+1)&0xffff; r[OB]=w; if(UNLIKELY(!w))r[6]=(r[6]+0x400)&0xffff; WR(addr,a); NEXT }
        case K_ST_I_INC: NEED_OB { pc++; ic-=6; a=r[OA]; u32 w=r[OB]; r[OB]=(w+1)&0xffff; WR(w,a); NEXT }
        case K_SHR: NEED_OB { pc++; ic-=3; u32 q=r[OB]<<4|C.sb; if(q&0x80000)q|=0xf00000; q>>=(op>>3&7)-3; C.sb=q&15; b=q>>4&0xffff; LOGIC(b); r[OA]=b; continue; }
        default: break;
        }
        unsigned o0=op>>12,oa=op>>9&7,o1=op>>6&7,on=op>>3&7,ob=op&7;
        if(oa==7){
            if(o1<2&&o0<15){
                bool t; switch(o0){
                case 0: t=!(cv>>16&1); break; case 1: t=cv>>16&1; break;
                case 2: t=!(((cv>>16)^(xs>>15))&1); break; case 3: t=((cv>>16)^(xs>>15))&1; break;
                case 4: t=zf&0xffff; break; case 5: t=!(zf&0xffff); break;
                case 6: t=!(nf&0x8000); break; case 7: t=nf&0x8000; break;
                case 8: t=!(zf&0xffff)||!(cv>>16&1); break; case 9: t=(zf&0xffff)&&(cv>>16&1); break;
                case 10: t=!(zf&0xffff)||(((cv>>16)^(xs>>15))&1); break; case 11: t=(zf&0xffff)&&!(((cv>>16)^(xs>>15))&1); break;
                case 12: t=!((nf>>15^cv>>16^xs>>15)&1); break; case 13: t=(nf>>15^cv>>16^xs>>15)&1; break;
                default: t=true; }
                pc++;
                if(!t){ ic-=2; continue; }
                ic-=4;
                if(!o1){ pc+=op&63; continue; }
                pc-=op&63;
                if(UNLIKELY(pc==IDLE_A||pc==IDLE_B)){ OUT(); idle(); ic=C.icount; }
                else if(UNLIKELY(pc==IDLE_C||pc==IDLE_E)){ OUT(); idle_poll(); ic=C.icount; }
                continue;
            }
            if((op&0xffc0)==0xfe00){ r[6]=(r[6]&0x3ff)|(op&63)<<10; ic-=2; pc++; continue; }
            if((op&0xffc0)==0xfe80){ pc=(op&63)<<16|code[pc+1]; ic-=5; if(UNLIKELY(pc==IDLE_D)){ OUT(); idle_poll(); ic=C.icount; } if(UNLIKELY(pc<GPL_ROM_BASE)){ OUT(); run_reference(); return; } continue; }
            goto fallback;
        }
        if(o0>=14){
            if((op&0xf3c0)==0xf040){ // call
                u32 t=(op&63)<<16|code[pc+1]; if(UNLIKELY(t<GPL_ROM_BASE||r[0]>=GPL_RAM_WORDS||!r[0]))goto fallback;
                pc+=2; ic-=9; u32 sp=r[0]; ram[sp]=pc; ram[sp-1]=(r[6]&~0x3c0u)|FLAGS()|pc>>16; r[0]=(sp-2)&0xffff; pc=t; continue; }
            if((op&0xfff8)==0xf028&&ob<6){ r[6]=(r[6]&0x3ff)|(r[ob]&63)<<10; ic-=2; pc++; continue; }
            if((op&0xf1e7)==0xf163){ divq(); ic-=3; pc++; continue; }
            goto fallback;
        }
        if(o1==2){
            if(ob||r[0]>=GPL_RAM_WORDS-8||r[0]<8)goto fallback;
            if(o0==13&&oa<6&&on<=oa){ u32 sp=r[0]; unsigned q=oa; ic-=4+2*on; pc++; for(unsigned n=on;n--;)ram[sp--]=r[q--]; r[0]=sp; continue; }
            if(o0==9&&op!=0x9a98){
                if(oa+on<6){ u32 sp=r[0]; unsigned q=oa; ic-=4+2*on; pc++; for(unsigned n=on;n--;)r[++q]=ram[++sp]; r[0]=sp; continue; }
                if(op==0x9898){ // pop bp, return
                    u32 sp=r[0],sr=ram[sp+2],lo=ram[sp+3],t=(sr&63)<<16|lo; if(UNLIKELY(t<GPL_ROM_BASE))goto fallback;
                    ic-=10; r[5]=ram[sp+1]; r[0]=sp+3; r[6]=sr&0xffc0; C.pc=t; C.icount=ic; IN(); continue; }
                if(op==0x9a90){ u32 sp=r[0],sr=ram[sp+1],lo=ram[sp+2],t=(sr&63)<<16|lo; if(UNLIKELY(t<GPL_ROM_BASE))goto fallback;
                    ic-=8; r[0]=sp+2; r[6]=sr&0xffc0; C.pc=t; C.icount=ic; IN(); continue; }
            }
            goto fallback;
        }
        if(oa==6||o0==5||o0==7)goto fallback;
        a=r[oa]; addr=0; b=0;
        switch(o1){
        case 0: pc++; ic-=6; addr=(r[5]+(op&63))&0xffff; if(o0!=13)RD(b,addr); break;
        case 1: pc++; ic-=2; b=op&63; break;
        case 3: { if(ob>=6)goto fallback;
            pc++; ic-=6; unsigned form=on&3; bool ds=on>>2; u32 w=r[ob];
            if(form==3){ w=(w+1)&0xffff; r[ob]=w; if(ds&&!w)r[6]=(r[6]+0x400)&0xffff; }
            addr=ds?DS(w):w;
            if(form==1){ r[ob]=(w-1)&0xffff; if(ds&&!w)r[6]=(r[6]-0x400)&0xffff; }
            else if(form==2){ w=(w+1)&0xffff; r[ob]=w; if(ds&&!w)r[6]=(r[6]+0x400)&0xffff; }
            if(o0!=13)RD(b,addr); break; }
        case 4:
            if(ob>=6)goto fallback;
            switch(on){
            case 0: pc++; ic-=3; b=r[ob]; break;
            case 1: ic-=4; a=r[ob]; b=code[pc+1]; pc+=2; break;
            case 2: ic-=7; a=r[ob]; addr=code[pc+1]; pc+=2; if(o0!=13)RD(b,addr); break;
            case 3: ic-=7; b=a; a=r[ob]; addr=code[pc+1]; pc+=2; if(o0==13){ WR(addr,b); goto done; } break;
            default: { pc++; ic-=3; u32 s=r[ob]<<4|C.sb; if(s&0x80000)s|=0xf00000; s>>=on-3; C.sb=s&15; b=s>>4&0xffff; }
            } break;
        case 5: if(ob>=6)goto fallback; pc++; ic-=3;
            if(on&4){ u32 s=(r[ob]<<4|C.sb)>>(on-3); C.sb=s&15; b=s>>4&0xffff; }
            else { u32 s=(C.sb<<16|r[ob])<<(on+1); C.sb=s>>16&15; b=s&0xffff; } break;
        case 7: pc++; ic-=5; addr=op&63; if(o0!=13)b=ram[addr]; break;
        default: goto fallback;
        }
        switch(o0){
        case 0: v=a+b; nf=zf=cv=v; xs=a^b; break;
        case 1: v=a+b+(cv>>16&1); nf=zf=cv=v; xs=a^b; break;
        case 2: b=~b&0xffff; v=a+b+1; nf=zf=cv=v; xs=a^b; break;
        case 3: b=~b&0xffff; v=a+b+(cv>>16&1); nf=zf=cv=v; xs=a^b; break;
        case 4: b=~b&0xffff; v=a+b+1; nf=zf=cv=v; xs=a^b; goto done;
        case 6: v=-b; nf=zf=v; break;
        case 8: v=a^b; nf=zf=v; break;
        case 9: v=b; nf=zf=v; break;
        case 10: v=a|b; nf=zf=v; break;
        case 11: v=a&b; nf=zf=v; break;
        case 12: v=a&b; nf=zf=v; goto done;
        default: WR(addr,a); goto done;
        }
        if(UNLIKELY(o1==4&&on==3))WR(addr,v&0xffff); else r[oa]=v&0xffff;
    done:
        if(LIKELY(!slow))continue;
        goto check;
    fallback:
        OUT(); step(); IN();
    check:
        if(UNLIKELY(C.lines)){ OUT(); interrupts(); IN(); }
        if(UNLIKELY(C.halted))break;
        if(UNLIKELY(pc<GPL_ROM_BASE)){ OUT(); run_reference(); return; }
    }
    OUT();
}
