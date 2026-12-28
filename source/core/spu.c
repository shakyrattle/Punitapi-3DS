// SPDX-License-Identifier: GPL-2.0-or-later
// GPL951xx sound unit. Behaviour follows MAME's spg2xx_audio (Ryan Holtz, BSD-3-Clause), in
// fixed point at 35156.25 Hz so one output frame spans exactly two hardware ticks.
// ADPCM36 framing, prediction filters and VOLSEL gains follow MobiGo2Emulator
// (MaxNiftyNine, GPL-2.0-or-later), which verified them against a vendor decoder.
#include "gpl.h"
#include <string.h>
#define RING 8192
static s16 ring[RING][2]; static volatile u32 rp,wp;
#define IO(a) M.io[(a)&0xfff]
#define CT(g,o) IO(0x7b80+(g)*0x20+(o))
#define VR(c,o) IO(0x7c00+(c)*16+(o))
#define PR(c,o) IO(0x7e00+(c)*16+(o))
enum { EN=0,MVOL=1,BBASE=4,BCNT=5,ENV0=6,RAMP=0xa,STOP=0xb,CTRL=0xd,STAT=0xf,ENVM=0x15,TREL=0x16 };
static const u16 ramp_t[8]={13*2,13*8,13*32,13*128,13*512,13*2048,13*4096,13*4096};
static s32 env_t(int c){ int g=c>>4,k=c&15; u16 r=CT(g,ENV0+(k>>2)); int v=r>>((k&3)*4)&15; if(v>11)v=11; return 2<<v; }
static void stop(int c){ int g=c>>4; u16 b=1<<(c&15); CT(g,STAT)&=~b; CT(g,STOP)|=b; CT(g,RAMP)&=~b; CT(g,TREL)&=~b; }
static void start(int c){
    Voice *v=&M.v[c]; memset(v,0,sizeof *v);
    v->env_addr=(VR(c,7)&63u)<<16|VR(c,8); v->env_frame=env_t(c);
    VR(c,5)=(VR(c,5)&0x7f)|(VR(c,6)&0xff)<<8;
    CT(c>>4,STAT)|=1<<(c&15);
    gpl_log("spu ch%d start addr %06x mode %04x sel %04x phase %05x vol %04x env %04x %04x %04x",c,(VR(c,1)&63u)<<16|VR(c,0),VR(c,1),VR(c,0xd),(PR(c,0)&7u)<<16|PR(c,4),VR(c,3),VR(c,4),VR(c,5),VR(c,6));
}
static const s8 filt[32][2]={{0,0},{60,0},{115,-52},{98,-55},{122,-60},{127,-64},{64,0},{-64,0},{-75,-36},{63,-6},{6,19},
    {54,-12},{-24,-32},{73,-21},{-42,-15},{65,-3},{23,-7},{75,-14},{10,-30},{85,-34},{65,-33},{97,-47},{-9,-12},{86,-26},
    {39,15},{79,-47},{41,-27},{98,-38},{38,-50},{111,-52},{0,0},{0,0}};
static inline s32 div64(s32 v){ return (v+((v>>31)&63))>>6; } // truncate toward zero
static inline u32 waddr(int c){ return (VR(c,1)&63u)<<16|VR(c,0); }
static inline void adv(int c){ if(!++VR(c,0))VR(c,1)=(VR(c,1)&~63)|((VR(c,1)+1)&63); }
static bool end_mark(int c,Voice *v,int tone){
    if(tone==1){ int g=c>>4; stop(c); CT(g,3)|=1<<(c&15); return false; }
    VR(c,0)=VR(c,2); VR(c,1)=(VR(c,1)&0x7fc0)|(VR(c,1)>>6&63); // compressed attack continues as PCM loop
    v->shift=0; v->remaining=0; return true;
}
static inline s32 predict(u16 header,int nibble,s32 *h0,s32 *h1){ // one ADPCM sample
    const s8 *f=filt[header>>4&31]; s32 s=((s16)(nibble<<12)>>(header&15))+div64(*h0*f[0])+div64(*h1*f[1]);
    if(s>32767)s=32767; if(s<-32768)s=-32768; *h1=*h0; return *h0=s; }
size_t spu_clip(int clip,s16 *o,size_t max,int *rate){
    static const u32 at[CLIP_COUNT]={0x2e5dbe,0x2e5a09,0x2e5b00}; // word offsets in the dump
    if(!g_rom||clip<0||clip>=CLIP_COUNT)return 0; const u16 *w=g_rom+at[clip]; if(memcmp(w,"SPF2ALP",7))return 0;
    *rate=w[8]; w+=20; size_t n=0; s32 h0=0,h1=0;
    while(*w!=0xffff){ u16 h=*w++; int k=(h>>9&31)+1,i=0; for(;i<k&&n<max;i++){ s32 s=predict(h,w[i>>2]>>(i&3)*4&15,&h0,&h1)*2*TOY_VOLUME/127; o[n++]=s>32767?32767:s<-32768?-32768:s; } if(i<k)break; w+=(k+3)>>2; }
    return n; }
static bool fetch(int c,Voice *v){
    v->prev=v->cur;
    for(int tries=0;tries<2;tries++){
        u16 md=VR(c,1); int tone=md>>12&3; bool ad=md&0x8000,a36=ad&&(VR(c,0xd)&0x8000);
        if(!tone){ v->cur=(s16)(VR(c,0xb)^0x8000); return true; }
        if(a36&&!v->remaining){
            v->header=bus_read(waddr(c));
            if(v->header==0xffff){ if(!end_mark(c,v,tone))return false; continue; }
            adv(c); v->shift=0; v->remaining=(v->header>>9&31)+1;
        }
        u16 raw=bus_read(waddr(c));
        if(a36){
            v->cur=predict(v->header,raw>>v->shift&15,&v->h0,&v->h1); v->shift+=4; v->remaining--;
            if(v->shift==16||!v->remaining){ v->shift=0; adv(c); }
        } else if(ad){ // IMA mode is not used by this title: report it rather than guess
            static bool once; if(!once){ once=true; gpl_log("spu: unsupported IMA ADPCM on ch%d",c); }
            stop(c); return false;
        } else if(md&0x4000){
            if(raw==0xffff){ if(!end_mark(c,v,tone))return false; continue; }
            v->cur=(s16)(raw^0x8000); adv(c);
        } else {
            u8 b=raw>>v->shift; if(b==0xff){ if(!end_mark(c,v,tone))return false; continue; }
            v->cur=(s16)((b*0x101)^0x8000); v->shift^=8; if(!v->shift)adv(c);
        }
        return true;
    }
    return true;
}
static void envelope(int c,Voice *v){
    u32 cnt=VR(c,5)>>8,edd=VR(c,5)&0x7f; if(cnt)cnt--;
    if(!cnt){
        u16 e0=VR(c,4); int tgt=e0>>8&0x7f,inc=e0&0x7f; int ne=edd;
        if(ne!=tgt){ if(e0&0x80){ ne-=inc; if(ne<0)ne=0; else if(ne<tgt)ne=tgt; if(!ne){ stop(c); return; } }
            else { ne+=inc; if(ne>tgt)ne=tgt; } }
        if(ne==tgt){
            if(VR(c,6)&0x100){ int rep=(VR(c,6)>>9)-1;
                if(rep<=0){ VR(c,4)=bus_read(v->env_addr); VR(c,6)=bus_read(v->env_addr+1); VR(c,0xa)=bus_read(v->env_addr+2);
                    v->env_addr=((VR(c,7)&63u)<<16|VR(c,8))+(VR(c,0xa)&0x1ff); }
                else VR(c,6)=(VR(c,6)&0x1ff)|rep<<9; }
            else { VR(c,4)=bus_read(v->env_addr); VR(c,6)=bus_read(v->env_addr+1); v->env_addr+=2; }
        }
        cnt=VR(c,6)&0xff; edd=ne;
    }
    VR(c,5)=cnt<<8|edd;
}
static void beat(void){
    for(int k=0;k<2;k++){
        if(M.beat_base)M.beat_base--;
        if(!M.beat_base){ M.beat_base=CT(0,BBASE)&0x7ff; u16 r=CT(0,BCNT),n=r&0x3fff; if(n)n--; r=(r&0xc000)|n; if(!n&&(r&0x8000))r|=0x4000; CT(0,BCNT)=r; }
    }
}
static void frame(s32 *L,s32 *Rr){
    s32 l=0,r=0;
    for(int g=0;g<2;g++){ u32 st=CT(g,STAT);
        while(st){ int k=__builtin_ctz(st); st&=st-1; int c=g*16+k; Voice *v=&M.v[c];
            v->frac+=(PR(c,0)&7u)<<16|PR(c,4); bool ok=true;
            while(v->frac>=0x10000&&ok){ v->frac-=0x10000; ok=fetch(c,v); }
            if(!ok)continue;
            s32 s=v->prev+(((v->cur-v->prev)*(s32)(v->frac>>8))>>8);
            s=(s*(s32)(VR(c,5)&0x7f))>>7;
            s32 vol=VR(c,3)&0x7f,pan=VR(c,3)>>8&0x7f,pl,pr;
            if(pan<0x40){ pl=0x7f*vol; pr=pan*2*vol; } else { pl=(0x7f-pan)*2*vol; pr=0x7f*vol; }
            l+=(s*pl)>>14; r+=(s*pr)>>14;
            u16 b=1<<k;
            if(CT(g,RAMP)&b){ if(--v->ramp_frame<=0){ int e=(VR(c,5)&0x7f)-(VR(c,0xa)>>9); if(e<=0)stop(c); else { VR(c,5)=(VR(c,5)&~0x7f)|e; v->ramp_frame=ramp_t[PR(c,3)&7]; } } }
            else if(!(CT(g,ENVM)&b)){ if(--v->env_frame<=0){ envelope(c,v); v->env_frame=env_t(c); } }
        } }
    static const u8 vs[4]={5,3,1,0}; int sh=vs[CT(0,CTRL)>>6&3]; // x1/16 x1/4 x1 x2, in half steps
    s32 mv=CT(0,MVOL)&0x7f; l=(((l*2)>>sh)*mv)>>7; r=(((r*2)>>sh)*mv)>>7;
    *L=l>32767?32767:l<-32768?-32768:l; *Rr=r>32767?32767:r<-32768?-32768:r;
}
void spu_sync(void){
    extern u64 gpl_time(void); u64 t=gpl_time();
    // samples due = t * 35156.25 / 48e6 = t * 3 / 4096
    u64 due=(t*3)>>12;
    while(M.spu_time<due){
        s32 l,r; M.spu_time++; beat(); frame(&l,&r);
        u32 w=wp,n=(w+1)&(RING-1); if(n!=rp){ ring[w][0]=l; ring[w][1]=r; wp=n; }
    }
}
u16 spu_readreg(u32 a){ return IO(a); }
void spu_write(u32 a,u16 v){
    if(a>=0x7c00){ if(g_trace>1)gpl_log("spu reg %04x = %04x",a,v); IO(a)=v; return; }
    int g=a>>5&1,o=a&31; u16 old=IO(a);
    if(g_trace>1)gpl_log("spu ctl %04x = %04x",a,v);
    switch(o){
    case EN: IO(a)=v; for(int k=0;k<16;k++){ u16 b=1<<k; if(!((old^v)&b))continue;
        if(v&b){ if(!(CT(g,STOP)&b)&&!(CT(g,STAT)&b))start(g*16+k); } else if(CT(g,STAT)&b)stop(g*16+k); } return;
    case STOP: IO(a)=old&~v; for(int k=0;k<16;k++){ u16 b=1<<k; if((old&v&b)&&(CT(g,EN)&b)&&!(CT(g,STAT)&b))start(g*16+k); } return;
    case BBASE: IO(a)=v&0x7ff; if(!g)M.beat_base=v&0x7ff; return;
    case BCNT: IO(a)=(old&~v&0x4000)|(v&~0x4000); return;
    case RAMP: IO(a)=v&CT(g,STAT); for(int k=0;k<16;k++) if((v&~old)>>k&1)M.v[g*16+k].ramp_frame=ramp_t[PR(g*16+k,3)&7]; return;
    case STAT: return;
    case 3: case 0x17: IO(a)=old&~v; return;
    }
    IO(a)=v;
}
void spu_reset(void){ rp=wp=0; }
size_t spu_avail(void){ return (wp-rp)&(RING-1); }
size_t spu_read(s16 *o,size_t n){ size_t i=0; while(i<n&&rp!=wp){ o[i*2]=ring[rp][0]; o[i*2+1]=ring[rp][1]; rp=(rp+1)&(RING-1); i++; } return i; }
