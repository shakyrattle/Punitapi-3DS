// SPDX-License-Identifier: GPL-2.0-or-later
// GPL951xx peripherals: event scheduler, timers, timebase, RTC, ADC, ports, DMA and SPI flash.
// Register layout from MAME's gpl951xx device (David Haywood, BSD-3-Clause) and firmware analysis.
#include "gpl.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
Machine M; u16 *g_rom; bool g_flash_dirty, g_render=true; u16 (*g_mic)(void); int g_trace;
#define IO(a) M.io[(a)&0xfff]
// LCD refresh. The panel clock divider is undocumented; the firmware paces itself from a separate 32 Hz
// timebase and then waits for vblank, so refresh must exceed 32 Hz. 64 Hz gives two refreshes per tick.
#define VBL_HZ_NUM 64

void gpl_log(const char *fmt,...){
    static int n; if(!g_trace||n>20000)return; n++;
    va_list ap; va_start(ap,fmt); fprintf(stderr,"[f%u t%.4f pc%06x] ",M.frame,(double)M.now/GPL_CLOCK,M.cpu.pc);
    vfprintf(stderr,fmt,ap); fputc('\n',stderr); va_end(ap);
}
void set_line(int bit,bool on){ if(on)M.cpu.lines|=1u<<bit; else M.cpu.lines&=~(1u<<bit); }
// cpu time inside the current slice
static u64 slice_end;
static inline u64 tnow(void){ return slice_end-(s64)M.cpu.icount; }
static void sched(int ev,u64 t){ M.ev[ev]=t; if(t<slice_end&&M.cpu.icount>0){ s64 cut=slice_end-t; M.cpu.icount-=cut; slice_end=t; } }

static void irq_update(void){
    set_line(6, M.vstat&M.vien);                                               // IRQ5 PPU
    set_line(7, (IO(0x78b2)&0xc000)==0xc000);                                  // IRQ6 timebase C
    set_line(8, (IO(0x78b0)&0xc000)==0xc000||(IO(0x78b1)&0xc000)==0xc000||(M.rtc[0x40]&M.rtc[0x50]&0x0b)); // IRQ7
    static const u16 t[8]={0x7a00,0x7a08,0x7a10,0x7a18,0x7a20,0x7a21,0x78e0,0x78e8};
    bool ti=false; for(int i=0;i<8;i++) ti|=(IO(t[i])&0xc000)==0xc000;
    set_line(5, ti);                                                           // IRQ4 timers
}
// ---- timers -------------------------------------------------------------
static const u16 tctrl[8]={0x7a00,0x7a08,0x7a10,0x7a18,0x7a20,0x7a21,0x78e0,0x78e8};
static const u16 tpre[8]={0x7a02,0x7a0a,0x7a12,0x7a1a,0x7a24,0x7a25,0x78e2,0x78ea};
static u64 timer_period(int i){
    static const u32 fa[8]={GPL_CLOCK,GPL_CLOCK/128,32768,8192,4096,0,0,0}; // SYSCLK is 96 MHz: /2 and /256
    static const u32 fb[8]={2048,1024,256,8,1,0,0,0};
    u16 c=IO(tctrl[i]); u32 a=fa[c&7],b=fb[c>>4&7],f=a; if(b&&(!a||b<a))f=b; if(!f)return 0;
    return (u64)(0x10000-IO(tpre[i]))*GPL_CLOCK/f;
}
static void timer_start(int i){ u64 p=(IO(tctrl[i])&0x2000)?timer_period(i):0; sched(EV_TMR0+i,p?tnow()+(p<64?64:p):NEVER); }
static u64 tb_period(int t,u16 c){ int w=t<<2|(c&3); return w?GPL_CLOCK>>(w-1):0; }
static void tb_write(int t,u16 v){
    u16 old=IO(0x78b0+t); IO(0x78b0+t)=(v&0x8000)?v&0x7fff:(v|(old&0x8000));
    if((v^old)&0x2003||M.ev[EV_TBA+t]==NEVER){ u64 p=(v&0x2000)?tb_period(t,v):0; sched(EV_TBA+t,p?tnow()+p:NEVER); }
    irq_update();
}
// ---- SPI flash (MX25L64-compatible) --------------------------------------
static void rx_push(u8 b){ if(M.rx_n<sizeof M.rxf)M.rxf[M.rx_n++]=b; }
static u8 *rom8(void){ return (u8*)g_rom; }
static void flash_erase(u32 addr,u32 size){
    addr&=(GPL_ROM_BYTES-1)&~(size-1);
    if(addr<SAVE_OFFSET||addr+size>SAVE_OFFSET+SAVE_SIZE){ gpl_log("flash: refused erase %06x+%x",addr,size); return; }
    gpl_log("flash: erase %06x",addr); memset(rom8()+addr,0xff,size); g_flash_dirty=true;
}
static void flash_cmd(u16 v){
    u8 op=v&0xff; u32 addr=((u32)IO(0x7b44)<<16|IO(0x7b43))&(GPL_ROM_BYTES-1); unsigned rx=IO(0x7b48)&0x1ff;
    M.rx_n=M.rx_p=0; M.fl_cmd=op; M.fl_addr=addr; M.fl_pos=0;
    static const u8 id[3]={0xc2,0x20,0x17};
    switch(op){
    case 0x06: M.fl_wel=1; break;
    case 0x04: M.fl_wel=0; break;
    case 0x05: for(unsigned i=0;i<rx;i++)rx_push(M.fl_sr|(M.fl_wel?2:0)); break;
    case 0x15: for(unsigned i=0;i<rx;i++)rx_push(0x20); break;
    case 0x9f: for(unsigned i=0;i<rx;i++)rx_push(id[i%3]); break;
    case 0x20: if(M.fl_wel)flash_erase(addr,0x1000); M.fl_wel=0; break;
    case 0x52: case 0xd8: gpl_log("flash: block erase %02x %06x ignored",op,addr); M.fl_wel=0; break;
    case 0x01: case 0x02: break;
    case 0x66: case 0x99: case 0x00: break;
    case 0x03: case 0x0b: case 0xbb: case 0xeb: case 0xec: case 0xbc: case 0x13:
        if(rx<=sizeof M.rxf) for(unsigned i=0;i<rx;i++)rx_push(rom8()[(addr+i)&(GPL_ROM_BYTES-1)]);
        break;
    default: gpl_log("flash: unknown command %02x",op);
    }
}
static void flash_tx(u8 b){
    if(M.fl_cmd==0x02&&M.fl_wel){
        u32 a=(M.fl_addr&~0xffu)|((M.fl_addr+M.fl_pos)&0xff);
        if(a>=SAVE_OFFSET&&a<SAVE_OFFSET+SAVE_SIZE){ rom8()[a]&=b; g_flash_dirty=true; } else gpl_log("flash: refused program %06x",a);
        if(!M.fl_pos)gpl_log("flash: program %06x n=%u",a,IO(0x7b47));
    } else if(M.fl_cmd==0x01&&M.fl_pos==0) M.fl_sr=b&0xfc;
    if(++M.fl_pos>=(u32)(IO(0x7b47)&0x1ff))M.fl_wel=0;
}
// ---- RTC -------------------------------------------------------------------
static void rtc_request(u16 v){
    u8 a=IO(0x79f1);
    if(v&1){ u8 d=IO(0x79f2); if(a==0x40)M.rtc[0x40]&=d; else M.rtc[a]=d;
        if(a>=0x10&&a<=0x15){ u64 l=0; for(int i=5;i>=0;i--)l=l<<8|M.rtc[0x10+i]; M.rtc_base=l; }
        gpl_log("rtc[%02x]=%02x",a,d); irq_update(); }
    if(v&2){ u8 d=M.rtc[a];
        if(a==0||a==0x31)d=a?d:0; if(a==1)d=1;
        if(a>=0x30&&a<=0x35)d=((M.rtc_base+tnow()*32768/GPL_CLOCK)>>((a-0x30)*8))&0xff;
        IO(0x79f5)=d; }
}
static void rtc_second(void){ M.rtc[0x40]|=1|8; irq_update(); if(M.rtc[0x40]&M.rtc[0x50])M.cpu.halted=0; }
// ---- DMA -------------------------------------------------------------------
static void dma_go(int ch){
    u16 *p=&IO(0x7a80+ch*8); u16 m=p[0]; u32 s=(p[1]|(u32)p[4]<<16)&0x3fffff,d=(p[2]|(u32)p[5]<<16)&0x3fffff,n=p[3]|(u32)p[6]<<16;
    int sd=(m&0x80)?0:(m&0x20)?-1:1,dd=(m&0x40)?0:(m&0x10)?-1:1;
    gpl_log("dma%d mode %04x src %06x dst %06x len %x",ch,m,s,d,n);
    if(m&0x3000)gpl_log("dma: byte mode %04x",m);
    for(u32 i=0;i<n&&i<0x400000;i++){ bus_write(d,bus_read(s)); s+=sd; d+=dd; }
    p[0]=m&0xf7; p[1]=p[2]=p[3]=p[4]=p[5]=p[6]=0; M.dma_latched&=~(1<<ch); IO(0x7abf)|=1<<ch;
}
// ---- register file ---------------------------------------------------------
static u16 portb(void){ u32 b=M.buttons; return 0x0078^(b&0x7e); }
static u32 rnd(void){ M.rng^=M.rng<<13; M.rng^=M.rng>>17; M.rng^=M.rng<<5; return M.rng; }
u16 io_read(u32 a){
    // Channel state is only advanced on the 256 Hz SPU event and on writes, never on reads: polling
    // loops then see a constant value within a slice, which is what makes idle skipping exact.
    if((a>=0x7b80&&a<0x7bc0)||a>=0x7c00) return spu_readreg(a);
    if(a>=0x7300&&a<0x7400) return M.palram[(a&0xff)|(IO(0x703a)&0xc)<<6];
    if(a>=0x7400&&a<0x7800) return M.sprram[(a&0x3ff)|(IO(0x707e)&1)<<10];
    switch(a){
    case 0x7062: return M.vien;
    case 0x7063: return M.vstat;
    case 0x7072: return 0;
    case 0x70e0: case 0x70e1: return rnd()&0x7fff;
    case 0x705a: return 0;
    case 0x780f: return 2;
    case 0x7819: return IO(a)&~2;
    case 0x7860: case 0x7861: return IO(0x7861);
    case 0x7868: { u16 d=IO(0x786a),o=IO(0x7869); return (portb()&~d)|(o&d); }
    case 0x7870: case 0x7878: case 0x7880: case 0x7888: return IO(a+1)&IO(a+2);
    case 0x78a0: return 0;
    case 0x78a1: return ((IO(0x78b0)&0x8000)?0x100:0)|((IO(0x78b1)&0x8000)?0x200:0)|((IO(0x78b2)&0x8000)?0x400:0)|((M.rtc[0x40]&M.rtc[0x50])?2:0);
    case 0x78a2: { u16 r=0; for(int i=0;i<8;i++) if(IO(tctrl[i])&0x8000) r|=0x100<<i; return r; }
    case 0x78f2: case 0x78fa: return 0;                 // DAC FIFOs drain instantly (unused for audio here)
    case 0x79a1: return (IO(a)&~0x40)|0x8080;
    case 0x79a2: return (IO(0x79a1)&7)<6?0xffc0:0;      // battery sense: full
    case 0x79b3: return IO(a)|0x8000;
    case 0x79b4: return g_mic?g_mic():0x8000;
    case 0x79f4: return 1;
    case 0x7b40: return (IO(a)&0x3ffe)|0x8001|(M.rx_p>=M.rx_n?0x4000:0);
    case 0x7b46: return M.rx_latch;
    }
    return IO(a);
}
void io_write(u32 a,u16 v){
    if((a>=0x7b80&&a<0x7bc0)||a>=0x7c00){ spu_sync(); spu_write(a,v); return; }
    if(a>=0x7300&&a<0x7400){ M.palram[(a&0xff)|(IO(0x703a)&0xc)<<6]=v; return; }
    if(a>=0x7400&&a<0x7800){ M.sprram[(a&0x3ff)|(IO(0x707e)&1)<<10]=v; return; }
    if(g_trace>1&&IO(a)!=v) gpl_log("io %04x = %04x",a,v);
    switch(a){
    case 0x7062: M.vien=v; irq_update(); return;
    case 0x7063: M.vstat&=~v; irq_update(); return;
    case 0x7072: { u32 s=IO(0x7070),d=IO(0x7071)&0x3ff,n=v&0x3ff; u32 bank=(IO(0x707e)&1)<<10;
        for(u32 i=0;i<=n&&d+i<0x400;i++)M.sprram[bank|(d+i)]=bus_read((s+i)&0xffff);
        M.vstat|=4; irq_update(); return; }
    case 0x780d: if(v==0x500a){ gpl_log("HALT"); M.cpu.halted=1; } return;
    case 0x7860: IO(0x7861)=v; return;
    case 0x7868: IO(0x7869)=v; return;
    case 0x7870: case 0x7878: case 0x7880: case 0x7888: IO(a+1)=v; return;
    case 0x78a0: case 0x78a1: case 0x78a2: return;
    case 0x78b0: case 0x78b1: case 0x78b2: tb_write(a-0x78b0,v); return;
    case 0x79f3: rtc_request(v); return;
    case 0x7ab8: break;
    case 0x7abf: IO(a)&=~v; return;
    case 0x7af0: IO(a)=v<<8|v>>8; return;
    case 0x7b41: IO(a)=v; flash_cmd(v); return;
    case 0x7b45: flash_tx(v); return;
    case 0x7b46: { u16 lo=M.rx_p<M.rx_n?M.rxf[M.rx_p++]:0; u16 hi=M.rx_p<M.rx_n?M.rxf[M.rx_p++]:0; M.rx_latch=lo|hi<<8; return; }
    }
    if(a>=0x7a80&&a<0x7a90){ int ch=a>>3&1; IO(a)=v;
        if((a&7)==3){ M.dma_latched|=1<<ch; if(IO(0x7a80+ch*8)&1)dma_go(ch); }
        if((a&7)==0&&(v&1)&&(M.dma_latched>>ch&1))dma_go(ch);
        return; }
    for(int i=0;i<8;i++) if(a==tctrl[i]){ u16 old=IO(a); IO(a)=(v&0x8000)?v&0x7fff:v|(old&0x8000);
        if((old^v)&0x207f)timer_start(i); irq_update(); return; }
    IO(a)=v;
}
void gpl_set_buttons(u32 b){
    u32 ch=b^M.buttons; M.buttons=b;
    u16 en=IO(0x78a7)>>8;                       // key-change wakeup mask for port B
    if(M.cpu.halted&&(ch&b&(en?en:0x7e))){ M.cpu.halted=0; gpl_log("wake by key %02x",b); }
}
void gpl_reset(u16 *rom){
    g_rom=rom; memset(&M,0,sizeof M); M.magic=0x49504154; M.version=STATE_VERSION;
    for(int i=0;i<EV_COUNT;i++)M.ev[i]=NEVER;
    M.cpu.pc=GPL_ENTRY; M.cpu.fir_move=1; M.cpu.pri=8; M.cpu.divq_bit=UINT32_MAX;
    M.fl_sr=0x40; M.rng=0x1234567; IO(0x707f)=1;
    M.ev[EV_VBLANK]=GPL_CLOCK/VBL_HZ_NUM; M.ev[EV_RTC]=GPL_CLOCK; M.ev[EV_SPU]=0; spu_reset(); cpu_reset_idle();
    slice_end=0; // the time base lives outside M: left over from an earlier game, it would keep the sound unit silent for as long as that game ran
}
// Account for wall-clock time that passed while the program was not running.
void gpl_rtc_catchup(u32 s){
    if(M.cpu.halted){ M.rtc_base+=(u64)s*32768; return; } // asleep: the firmware reads this counter when it wakes
    // awake: same arithmetic as the firmware's own one-second interrupt at 0x90bb
    u64 t=(M.ram[0x130b]|(u32)M.ram[0x130c]<<16)+(u64)s; u32 day=M.ram[0x130d];
    while(t>=86400){ t-=86400; if(++day==60)day++; if(day>366)day=1; }
    M.ram[0x130b]=t; M.ram[0x130c]=t>>16; M.ram[0x130d]=day;
}
size_t gpl_state_size(void){ return sizeof M; }
bool gpl_state_load(const void *p,size_t n){
    const Machine *q=p; if(n!=sizeof M||q->magic!=0x49504154||q->version!=STATE_VERSION)return false;
    memcpy(&M,p,n); cpu_reset_idle(); slice_end=M.now+(s64)M.cpu.icount; return true;
}
u64 (*g_clock)(void); u64 g_t_video,g_t_sound;
// Runs one 1/32 s game tick (two LCD refreshes) and draws the second.
void gpl_run_frame(void){
    for(int vb=0;;){
        u64 next=NEVER; for(int i=0;i<EV_COUNT;i++) if(M.ev[i]<next)next=M.ev[i];
        if(next>M.now){
            slice_end=next; M.cpu.icount=(s32)(next-M.now);
            cpu_slice_start(); if(!M.cpu.halted)cpu_run();
            if(M.cpu.halted){ M.cpu.icount=0; slice_end=next; }
            M.now=slice_end-(s64)M.cpu.icount; M.cpu.icount=0; slice_end=M.now;
        }
        bool done=false;
        for(int i=0;i<EV_COUNT;i++) if(M.ev[i]<=M.now){
            switch(i){
            case EV_VBLANK: if(++vb==2&&g_render&&!g_hold){ u64 t0=g_clock?g_clock():0; video_render(); if(g_clock)g_t_video+=g_clock()-t0; } M.frame++; M.ev[i]+=GPL_CLOCK/VBL_HZ_NUM; M.ev[EV_VBLANK_END]=M.now+GPL_CLOCK/600;
                if(M.vien&1)M.vstat|=1; M.vstat|=0x800; done=vb==2; break;
            case EV_VBLANK_END: M.vstat&=~1; M.ev[i]=NEVER; break;
            case EV_TBA: case EV_TBB: case EV_TBC: { int t=i-EV_TBA; IO(0x78b0+t)|=0x8000; M.ev[i]+=tb_period(t,IO(0x78b0+t)); break; }
            case EV_RTC: M.ev[i]+=GPL_CLOCK; rtc_second(); break;
            case EV_SPU: { u64 t0=g_clock?g_clock():0; spu_sync(); if(g_clock)g_t_sound+=g_clock()-t0; } M.ev[i]=M.now+GPL_CLOCK/256; break;
            default: { int t=i-EV_TMR0; IO(tctrl[t])|=0x8000; u64 p=timer_period(t); M.ev[i]=p?M.now+(p<64?64:p):NEVER; }
            }
        }
        irq_update();
        if(done)return;
    }
}
u64 gpl_time(void){ return tnow(); }
