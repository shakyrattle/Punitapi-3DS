// SPDX-License-Identifier: GPL-2.0-or-later
// GPL951xx picture unit, software rendered per scanline into a 128x160 RGBA5551 buffer.
// Behaviour follows MAME's gpl_renderer (David Haywood, Ryan Holtz, BSD-3-Clause).
#include "gpl.h"
#include <string.h>
#define IO(a) M.io[(a)&0xfff]
u16 g_lcd[LCD_W*LCD_H] __attribute__((aligned(4)));
#define MARGIN 64
static u16 line_buf[MARGIN+LCD_W+MARGIN] __attribute__((aligned(4))); static u16 *const line=line_buf+MARGIN;
static inline u16 gfx(u32 a){ a&=0x7ffffff; return a>=GPL_ROM_BASE?rom_word(a-GPL_ROM_BASE):bus_read(a); }
static inline u16 mix(u16 b,u16 t,u32 al){
    // 5-bit lerp on packed 555 channels
    u32 x=(b|(u32)b<<16)&0x03e07c1f,y=(t|(u32)t<<16)&0x03e07c1f;
    u32 r=((x*(32-al)+y*al)>>5)&0x03e07c1f; return (u16)(r|r>>16)&0x7fff;
}
// Draws one row of w pixels at x. The line buffer has a 64-pixel margin on both sides, so tiles that overlap an edge
// need no clipping. Pixels are a big-endian bit stream, so whole blank groups of four can be skipped.
static inline __attribute__((always_inline)) void put(u16 *d,u32 q,int al){ if(!(q&0x8000)) *d=al<32?mix(*d,q,al):q; }
static inline __attribute__((always_inline)) void row4(const u16 *s,u16 *d,int w,int dx,const u16 *P,int al){
    bool t0=P[0]&0x8000;
    for(;w>0;w-=4,d+=4*dx){ u32 b=*s++; if(!b&&t0)continue;
        put(d,P[b>>4&15],al); put(d+dx,P[b&15],al); put(d+2*dx,P[b>>12],al); put(d+3*dx,P[b>>8&15],al); }
}
static inline __attribute__((always_inline)) void row6(const u16 *s,u16 *d,int w,int dx,const u16 *P,int al){
    bool t0=P[0]&0x8000;
    for(;w>0;w-=8,s+=3){ u32 g=(s[0]&0xffu)<<16|(s[0]&0xff00u)|(s[1]&0xffu);
        if(g||!t0){ put(d,P[g>>18],al); put(d+dx,P[g>>12&63],al); put(d+2*dx,P[g>>6&63],al); put(d+3*dx,P[g&63],al); }
        d+=4*dx; g=(s[1]>>8)<<16|(s[2]&0xffu)<<8|s[2]>>8;
        if(g||!t0){ put(d,P[g>>18],al); put(d+dx,P[g>>12&63],al); put(d+2*dx,P[g>>6&63],al); put(d+3*dx,P[g&63],al); }
        d+=4*dx; }
}
static void strip(u32 m,int w,int x,bool fx,unsigned bpp,u32 pal,int al){
    if(x<=-w||x>=LCD_W)return;
    const u16 *P=M.palram+pal; m&=0x7ffffff;
    if((bpp==4||bpp==6)&&w<=MARGIN&&m>=GPL_ROM_BASE&&m-GPL_ROM_BASE<GPL_ROM_WORDS-64){
        const u16 *s=g_rom+(m-GPL_ROM_BASE);
        if(!fx){ // leave out whole groups beyond the edges
            int k=x<0?(-x&~7):0; s+=k*bpp>>4; x+=k; w-=k; if(x+w>LCD_W)w=(LCD_W-x+7)&~7;
            u16 *d=line+x;
            if(bpp==4){ if(al<32)row4(s,d,w,1,P,al); else row4(s,d,w,1,P,32); }
            else { if(al<32)row6(s,d,w,1,P,al); else row6(s,d,w,1,P,32); }
        } else { u16 *d=line+x+w-1;
            if(bpp==4){ if(al<32)row4(s,d,w,-1,P,al); else row4(s,d,w,-1,P,32); }
            else { if(al<32)row6(s,d,w,-1,P,al); else row6(s,d,w,-1,P,32); } }
        return;
    }
    u32 bits=0; int n=0; const u32 mask=(1u<<bpp)-1; int dx=fx?-1:1,px=fx?x+w-1:x;
    for(int i=0;i<w;i++,px+=dx){
        if(n<(int)bpp){ u16 b=gfx(m++); b=b<<8|b>>8; bits=bits<<16|b; n+=16; }
        n-=bpp; if((unsigned)px<LCD_W)put(line+px,P[bits>>n&mask],al);
    }
}
static u32 seg(u32 lo,u32 hi){ return (IO(0x707f)&0x40)?(IO(hi)&0x7ffu)<<16|IO(lo):IO(lo)*0x40u; }
static const u8 lv[4]={8,16,24,32};
static void page(int which,int y){
    static const u16 rb[3]={0x7010,0x7016,0x7000},lo[3]={0x7020,0x7021,0x7023},hi[3]={0x702b,0x702c,0x702e};
    const u16 *s=&IO(rb[which]),*r=s+(which==2?4:2);
    u32 attr=r[0],ctrl=r[1],base=seg(lo[which],hi[which]);
    unsigned bpp=((attr&3)+1)*2; u32 palhi=(IO(hi[which])&0x8000)?0x200:0;
    if(ctrl&1){ // line map: one graphics address per scanline
        u32 l=(y+s[1])&0xff; u32 t=bus_read(r[2]+l); u16 p=bus_read(r[3]+l/2); p=(l&1)?p>>8:p&0xff;
        u32 a=base+(t|(u32)p<<16);
        if(ctrl&0x80){ for(int i=0;i<LCD_W;i++){ u16 q=gfx(a+i); if(!(q&0x8000))line[i]=q; } }
        else strip(a,LCD_W,0,false,bpp,((attr&0xf00)>>4>>bpp<<bpp)|palhi,32);
        return;
    }
    if(ctrl&0x40){ /* vertical compression: identity when step/offset are default */ }
    u32 th=8u<<(attr>>6&3),tws=3+(attr>>4&3),tw=1u<<tws,W=(attr&0x8000)?1024:512,ym=((attr&0x8000)?0x200:0x100)<<(attr>>14&1);
    u32 cols=W>>tws,yy=(y+s[1])&(ym-1),row=yy/th,ty=yy%th,xs=s[0];
    if(ctrl&0x10)xs+=(s16)IO(0x7100+(y&0xff));
    bool direct=IO(0x707f)&4; u32 bpr=bpp*tw/16,wpt=direct?8:bpr*th; int al0=lv[IO(0x702a)&3];
    for(int c=0,n=LCD_W/tw+1;c<=n;c++){
        u32 rc=(c+(xs>>tws))&(cols-1),ta=(ctrl&4)?0:rc+cols*row; u32 t=bus_read((r[2]+ta)&0xffff);
        if(!t&&(IO(0x707f)&2))continue;
        u32 at=attr,ct=ctrl;
        if(direct||!(ctrl&2)){ u16 e=bus_read((r[3]+ta/2)&0xffff); e=(rc&1)?e>>8:e&0xff;
            if(direct)t|=(u32)e<<16; else { at=(at&~0xf0cu)|(e>>2&0xc)|(e&15)<<8; ct=(ct&~0x100u)|(e<<2&0x100); } }
        u32 fy=(at&8)?th-1-ty:ty;
        strip(base+wpt*t+bpr*fy,tw,(int)(c*tw)-(int)(xs&(tw-1)),at&4,bpp,((at&0xf00)>>4>>bpp<<bpp)|palhi,(ct&0x100)?al0:32);
    }
}
// Zoom/rotate. MAME has no model for this; derived from the firmware's own sprite tables (docs/HARDWARE.md):
// zoom field z: 0 = off, 1..32 = z/32, above 32 = 1+(z-32)/4, always about the sprite centre.
// The angle field is 1/64 turn; no scene seen so far uses it, so its direction is unverified.
static u32 zoom_fx(u32 z){ return !z?0x10000:z<=32?z<<11:0x10000+((z-32)<<14); }
static const s16 qsin[17]={0,1606,3196,4756,6270,7723,9102,10394,11585,12665,13623,14449,15137,15679,16069,16305,16384};
static s32 sin64(u32 a){ a&=63; if(a<16)return qsin[a]; if(a<32)return qsin[32-a]; if(a<48)return -qsin[a-32]; return -qsin[64-a]; }
typedef struct { // a sprite with everything that does not depend on the scanline worked out
    s16 y0,h,x,w; u32 m; u16 bpr,pal; u8 bpp,al; bool fx,fy,xf;
    s16 cy,x0,x1; s32 ca,sa; s64 px,py; float ica,isa;
} Spr;
static Spr spr[256];
static void xform(const Spr *q,int y){
    int w=q->w,h=q->h; s32 k=2*(y-q->cy)+1,ca=q->ca,sa=q->sa;
    s32 px=(s32)((q->px+(s64)k*sa)>>1)+(w<<15),py=(s32)((q->py+(s64)k*ca)>>1)+(h<<15);
    const u16 *P=M.palram+q->pal; const u32 mask=(1u<<q->bpp)-1; u32 bpp=q->bpp; int al=q->al;
    u32 m=q->m&0x7ffffff; const u8 *src=m>=GPL_ROM_BASE&&m-GPL_ROM_BASE<GPL_ROM_WORDS-4096?(const u8*)(g_rom+(m-GPL_ROM_BASE)):NULL;
    if(!sa&&src&&ca>0&&(bpp==4||bpp==6)){ // zoom only: one source row, and the covered span is known in advance
        int v=py>>16; if((unsigned)v>=(unsigned)h)return; if(q->fy)v=h-1-v;
        const u8 *b=src+v*q->bpr*2; int x=q->x0,x1=q->x1; s32 end=w<<16;
        while(x<x1&&px<0){ x++; px+=ca; }
        if(q->fx){ px=end-1-px; ca=-ca; }
        u16 *d=line+x,*de=line+x1;
        #define SPAN(fetch) for(;d<de&&(u32)px<(u32)end;d++,px+=ca){ u32 u=(u32)px>>16; put(d,P[fetch],al); }
        if(bpp==4)SPAN((b[u>>1]>>((~u&1)<<2))&15)
        else SPAN(((u32)b[u*6>>3]<<8|b[(u*6>>3)+1])>>(10-(u*6&7))&63)
        return;
    }
    // Narrow the row to where it can cross the sprite, one pixel generous; the loop still tests every pixel.
    int n0=0,n1=q->x1-q->x0;
    #define CROSS(p,inv,step,lim) if(step){ float a=-(float)(p)*(inv),b=((float)((lim)<<16)-(float)(p))*(inv); if(a>b){ float t=a; a=b; b=t; } \
        if(a>(float)n1||b<-1.f)return; if(a-1.f>(float)n0)n0=(int)(a-1.f); if(b+2.f<(float)n1)n1=(int)(b+2.f); } else if((u32)(p)>=(u32)(lim)<<16)return;
    CROSS(px,q->ica,ca,w) CROSS(py,-q->isa,sa,h)
    px+=n0*ca; py-=n0*sa;
    if(src&&(bpp==4||bpp==6)){ // mirroring becomes a mirrored start and step, so the loop itself has no special cases
        s32 du=ca,dv=-sa; if(q->fx){ px=(w<<16)-1-px; du=-du; } if(q->fy){ py=(h<<16)-1-py; dv=-dv; }
        const u32 W=(u32)w<<16,H=(u32)h<<16,st=q->bpr*2; u16 *d=line+q->x0+n0,*de=line+q->x0+n1;
        #define ROT(fetch) for(;d<de;d++,px+=du,py+=dv){ if((u32)px>=W||(u32)py>=H)continue; u32 u=(u32)px>>16; const u8 *b=src+((u32)py>>16)*st; put(d,P[fetch],al); }
        if(bpp==4&&al==32){ al=32; ROT((b[u>>1]>>((~u&1)<<2))&15) }
        else if(bpp==4)ROT((b[u>>1]>>((~u&1)<<2))&15)
        else if(al==32){ al=32; ROT(((u32)b[u*6>>3]<<8|b[(u*6>>3)+1])>>(10-(u*6&7))&63) }
        else ROT(((u32)b[u*6>>3]<<8|b[(u*6>>3)+1])>>(10-(u*6&7))&63)
        return;
    }
    for(int x=q->x0+n0,xe=q->x0+n1;x<xe;x++,px+=ca,py-=sa){
        int u=px>>16,v=py>>16; if((unsigned)u>=(unsigned)w||(unsigned)v>=(unsigned)h)continue;
        if(q->fx)u=w-1-u; if(q->fy)v=h-1-v;
        u32 bit=u*bpp,c;
        if(src){ const u8 *b=src+v*q->bpr*2+(bit>>3); c=((u32)b[0]<<8|b[1])>>(16-(bit&7)-bpp)&mask; }
        else { u32 a=m+v*q->bpr+(bit>>4); u16 b=gfx(a); b=b<<8|b>>8; int sh=16-(int)(bit&15)-(int)bpp;
            if(sh>=0)c=b>>sh&mask; else { u16 b2=gfx(a+1); b2=b2<<8|b2>>8; c=((u32)b<<16|b2)>>(16+sh)&mask; } }
        put(line+x,P[c],al);
    }
}
static bool sprite_setup(u32 n,u32 base,Spr *q){
    const u16 *s=M.sprram+n*4; u32 t=s[0],at=s[3]; if(!t)return false;
    u32 ctl=IO(0x7042); int h=8<<(at>>6&3),w=8<<(at>>4&3); int sx=s[1]&0x3ff,sy=s[2]&0x3ff;
    if(!(ctl&2)){ sx=160+(s16)(s[1]<<6)/64-w/2; sy=128-(s16)(s[2]<<6)/64-h/2; }
    u32 z=(ctl&0xc0)?s[2]>>10:0,ang=(ctl&0xc0)?s[1]>>10:0; bool xf=(z&&z!=32)||ang;
    bool v3=IO(0x707f)&0x200; u16 e=M.sprram[0x400+(v3?n*4:n)];
    q->al=(at&0x4000)?((ctl&4)?(e>>8&63)/2+1:lv[IO(0x702a)&3]):32; q->fx=!v3&&(at&4); q->fy=!v3&&(at&8);
    unsigned bpp=((at&3)+1)*2; u32 bpr=bpp*w/16,wpt=bpr*h; if(ctl&0x10){ t|=(u32)(e&0xff)<<16; wpt=8; }
    u32 pal=(at&0xf00)>>4; if(IO(0x703a)&1)pal|=0x100; if(at&0x8000)pal|=0x200;
    q->pal=pal>>bpp<<bpp; q->bpp=bpp; q->bpr=bpr; q->m=base+wpt*t; q->w=w; q->h=h; q->xf=xf;
    if(!xf){ sx&=0x1ff; sy&=0x1ff; if(sx>=0x200-64)sx-=0x200; if(sy>0x200-h)sy-=0x200;
        q->x=sx; q->y0=sy; return sx>-w&&sx<LCD_W&&sy>-h&&sy<LCD_H; }
    sx=(s16)(sx<<6)/64; sy=(s16)(sy<<6)/64; int cx=sx+w/2,cy=sy+h/2;
    u32 sc=zoom_fx(z); s32 inv=(s32)((1ull<<32)/sc); int rad=(int)(((u64)(ang?w+h:w)*sc)>>17)+1,vr=(int)(((u64)(ang?w+h:h)*sc)>>17)+1;
    int x0=cx-rad,x1=cx+rad; if(x0<0)x0=0; if(x1>LCD_W)x1=LCD_W; if(x0>=x1)return false;
    q->ca=(s32)(((s64)inv*sin64(ang+16))>>14); q->sa=(s32)(((s64)inv*sin64(ang))>>14); q->cy=cy; q->x0=x0; q->x1=x1; q->y0=cy-vr; q->x=2*vr+1;
    // sample at pixel centres
    q->ica=q->ca?1.f/q->ca:0; q->isa=q->sa?1.f/q->sa:0;
    q->px=(s64)(2*(x0-cx)+1)*q->ca; q->py=-(s64)(2*(x0-cx)+1)*q->sa;
    return true;
}
static inline void sprite(const Spr *q,int y){
    u32 d=(u32)(y-q->y0);
    if(q->xf){ if(d<(u32)q->x)xform(q,y); return; }  // x holds the height of the affected band
    if(d<(u32)q->h)strip(q->m+q->bpr*(q->fy?q->h-1-d:d),q->w,q->x,q->fx,q->bpp,q->pal,q->al);
}
void video_render(void){
    if(!(IO(0x707f)&1)){ return; }
    if(g_trace){ static u32 seen; u32 f=0; // report features this renderer does not implement
        if(IO(0x7042)&0xc0)f|=1; if(IO(0x707f)&0x80)f|=2; if(IO(0x707f)&0x200)f|=4;
        static const u16 pc[3]={0x7013,0x7019,0x7005}; for(int i=0;i<3;i++)if(IO(pc[i])&8){ if(IO(pc[i])&0x40)f|=8<<i; if(IO(pc[i])&0x10)f|=64<<i; if(IO(pc[i])&1)f|=512<<i; }
        if(f&~seen){ seen|=f; gpl_log("video: feature bits %x (7042=%04x 707f=%04x)",f,IO(0x7042),IO(0x707f)); } }
    static const u16 at[3]={0x7012,0x7018,0x7004};
    u32 sb=seg(0x7022,0x702d),ctl=IO(0x7042),lim=ctl>>8?ctl>>8:256; int fade=IO(0x7030)&0xff;
    // bucket sprites by priority once per frame
    static u8 lst[4][256]; int cnt[4]={0}; bool on[3]; for(int l=0;l<3;l++)on[l]=IO(at[l]+1)&8;
    if(ctl&1)for(u32 n=0;n<lim;n++) if(sprite_setup(n,sb,&spr[n])){ int p=M.sprram[n*4+3]>>12&3; lst[p][cnt[p]++]=n; }
    u8 f5[32]; for(int i=0;i<32;i++){ int v=(i<<3|i>>2)-fade; f5[i]=v<0?0:v>>3; }
    for(int y=0;y<LCD_H;y++){
        memset(line,0,LCD_W*2);
        for(int p=0;p<4;p++){
            for(int l=0;l<3;l++) if(on[l]&&(IO(at[l])>>12&3)==p) page(l,y);
            for(int i=0;i<cnt[p];i++) sprite(&spr[lst[p][i]],y);
        }
        u16 *o=g_lcd+y*LCD_W;
        if(!fade){ const u32 *i=(const u32*)line; u32 *w=(u32*)o; for(int x=0;x<LCD_W/2;x++)w[x]=(i[x]<<1&0xfffefffeu)|0x10001u; }
        else for(int x=0;x<LCD_W;x++){ u16 c=line[x]; o[x]=f5[c>>10&31]<<11|f5[c>>5&31]<<6|f5[c&31]<<1|1; }
    }
}
