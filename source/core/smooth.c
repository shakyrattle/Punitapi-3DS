// SPDX-License-Identifier: GPL-2.0-or-later
// Smooths the game's 128x160 picture on its way to 192x240. Stair steps are found by comparing colours around every corner of a pixel, as Hyllian's
// xBR does, and cut off along a straight line. Done at 2x, then again on the result, whose pixels are averaged to 1.5x.
// An Old 3DS is too slow for that: g_smooth_light goes straight from the picture to 1.5x, with the same cuts made once.
// Only what changed since the last picture is redone, and two halves can be done at the same time.
#include "gpl.h"
#include <string.h>
#if defined(__arm__)
static inline u32 dist(u32 a,u32 b){ u32 r; __asm__("usad8 %0,%1,%2":"=r"(r):"r"(a),"r"(b)); return r; }
#else
static inline u32 dist(u32 a,u32 b){ u32 r=0; for(int i=0;i<32;i+=8){ int d=(int)(a>>i&255)-(int)(b>>i&255); r+=d<0?-d:d; } return r; }
#endif
#define SAME 12 // colours nearer than this count as equal
#define PAD 2
typedef struct { u32 rb[2*LCD_W+2*PAD],g[2*LCD_W+2*PAD],yuv[2*LCD_W+2*PAD]; } Row; // red and blue, green, and weighted luma and chroma for dist()
static struct { Row src[8],mid[8]; u32 acc[3][3*LCD_W/2][2]; } work[2];
static u16 last[LCD_W*LCD_H],need[LCD_H/2+2],mx[192],my[240]; static u32 yr[32],yg[32],yb[32]; /* parts of the packed colour, 10 bits each */ static u8 cut2[4][4][4],cut3[4][4][4][4][4]; // cut3: shape, corner, row and column phase, part
static u8 cut1[4][4][2][2][4]; // the same for the light way: shape, corner, row and column phase, part
static bool ready; bool g_smooth_light;
static bool inside(int kind,int q,float u,float v){ float a=q==0||q==3?u:1-u,e=q<2?v:1-v; return a+e>1.5f||((kind&1)&&a+2*e>2)||((kind&2)&&2*a+e>2); }
static void tables(void){
    for(int i=0;i<32;i++){ float c=i<<3|i>>2; // luma, then the two kinds of chroma, moved up so that nothing goes below 0
        yr[i]=(u32)(c*.287f*4+.5f)|(u32)((255-c)*.047f*4+.5f)<<10|(u32)(c*.14f*4+.5f)<<20; yg[i]=(u32)(c*.5635f*4+.5f)|(u32)((255-c)*.093f*4+.5f)<<10|(u32)((255-c)*.117f*4+.5f)<<20;
        yb[i]=(u32)(c*.1094f*4+.5f)|(u32)(c*.14f*4+.5f)<<10|(u32)((255-c)*.023f*4+.5f)<<20; }
    for(int i=0;i<240;i++){ int m=(i&1)|(i&2)<<1|(i&4)<<2; if(i<192)mx[i]=(i>>3)*64+m; my[i]=(i>>3)*256*8+m*2; }
    for(int k=0;k<4;k++)for(int q=0;q<4;q++){
        for(int s=0;s<4;s++)for(int i=0;i<16;i++)cut2[k][q][s]+=inside(k,q,((s&1)+(i%4+.5f)/4)/2,((s>>1)+(i/4+.5f)/4)/2);
        for(int y=0;y<4;y++)for(int x=0;x<4;x++)for(int i=0;i<144;i++){ int sx=i%12,sy=i/12; if(!inside(k,q,(sx+.5f)/12,(sy+.5f)/12))continue; // which of the four averaged pixels below this sample falls in
            cut3[k][q][y][x][((y*3+sy/4)/4>y*3/4)*2+((x*3+sx/4)/4>x*3/4)]++; } }
    for(int k=0;k<4;k++)for(int q=0;q<4;q++)for(int y=0;y<2;y++)for(int x=0;x<2;x++)for(int i=0;i<144;i++){ int sx=i%12,sy=i/12; if(inside(k,q,(sx+.5f)/12,(sy+.5f)/12))cut1[k][q][y][x][((y*12+sy)/8>y)*2+((x*12+sx)/8>x)]+=4; }
    ready=true; }
static void load(Row *o,const u16 *s){
    for(int x=0;x<LCD_W;x++){ u32 v=s[x],r=v>>11,g=v>>6&31,b=v>>1&31,R=r<<3|r>>2,G=g<<3|g>>2,B=b<<3|b>>2; o->rb[x+PAD]=R<<16|B; o->g[x+PAD]=G;
        u32 y=yr[r]+yg[g]+yb[b]; o->yuv[x+PAD]=(y>>2&255)|(y>>12&255)<<8|(y>>22&255)<<16; }
}
static void edges(Row *o,int n){ for(int i=0;i<PAD;i++){ o->rb[i]=o->rb[PAD]; o->g[i]=o->g[PAD]; o->yuv[i]=o->yuv[PAD]; o->rb[n+PAD+i]=o->rb[n+PAD-1]; o->g[n+PAD+i]=o->g[n+PAD-1]; o->yuv[n+PAD+i]=o->yuv[n+PAD-1]; } }
// The corner towards c (left or right) and the row p1. Returns 0, or 4 + the shape of the cut, + 8 if the colour comes from the side and not from p1.
static inline int corner(const u32 *m1,const u32 *r0,const u32 *p1,const u32 *p2,int c){
    u32 E=*r0,F=r0[c],H=*p1,J=p1[c],hf=4*dist(H,F),ej=dist(E,J),limit=4*ej;
    u32 B=*m1,D=r0[-c],I4=p1[2*c],I5=p2[c],hd=dist(H,D),hi=dist(H,I5),fi=dist(F,I4),fb=dist(F,B); limit+=hd+hi+fi+fb; if(hf>=limit)return 0; // most corners end here
    u32 C=m1[c],G=p1[-c],ec=dist(E,C),eg=dist(E,G); if(hf+ec+eg>=limit||hf+ec+eg+dist(J,*p2)+dist(J,r0[2*c])>=limit)return 0;
    if(!((fb>=SAME&&hd>=SAME)||(ej<SAME&&fi>=SAME&&hi>=SAME)||eg<SAME||ec<SAME))return 0;
    u32 ke=dist(F,G),ki=dist(H,C); int k=4; if(2*ke<=ki&&eg>=SAME&&dist(D,G)>=SAME)k|=1; if(ke>=2*ki&&ec>=SAME&&dist(B,C)>=SAME)k|=2;
    return dist(E,F)<=dist(E,H)?k|8:k; }
static inline int corners(const Row *const r[5],int x,int kind[4]){ // how many corners of this pixel are cut
    const u32 *z=r[2]->yuv+x,*u=r[1]->yuv+x,*d=r[3]->yuv+x; u32 E=*z; if(E==z[1]&&E==z[-1])return 0; if(E==*u&&E==*d)return 0;
    bool R=dist(E,z[1])>=SAME,L=dist(E,z[-1])>=SAME; if(!R&&!L)return 0; bool U=dist(E,*u)>=SAME,D=dist(E,*d)>=SAME; int n=0; kind[0]=kind[1]=kind[2]=kind[3]=0;
    if(D){ const u32 *dd=r[4]->yuv+x; if(R)n+=!!(kind[0]=corner(u,z,d,dd,1)); if(L)n+=!!(kind[1]=corner(u,z,d,dd,-1)); }
    if(U){ const u32 *uu=r[0]->yuv+x; if(L)n+=!!(kind[2]=corner(d,z,u,uu,-1)); if(R)n+=!!(kind[3]=corner(d,z,u,uu,1)); }
    if(n>1)for(int q=0;q<4;q++)kind[q]&=~3; // the plain cuts never overlap
    return n; }
static void twice(const Row *const r[5],Row *a,Row *b,u32 cells){ // one row of the picture to two rows
    for(int c=0;c<LCD_W/8;c++){ if(!(cells>>c&1))continue;
        for(int x=c*8+PAD;x<c*8+8+PAD;x++){ u32 rb=r[2]->rb[x],g=r[2]->g[x],y=r[2]->yuv[x]; int i=2*x-PAD,kind[4];
            a->rb[i]=a->rb[i+1]=b->rb[i]=b->rb[i+1]=rb; a->g[i]=a->g[i+1]=b->g[i]=b->g[i+1]=g; a->yuv[i]=a->yuv[i+1]=b->yuv[i]=b->yuv[i+1]=y;
            if(!corners(r,x,kind))continue;
            for(int s=0;s<4;s++){ u32 R=rb*16,G=g*16,Y=y&0xff00ff,V=y>>8,w; Y*=16; V*=16; bool any=false;
                for(int q=0;q<4;q++)if(kind[q]&&(w=cut2[kind[q]&3][q][s])){ const Row *n=kind[q]&8?r[2]:r[q<2?3:1]; int k=kind[q]&8?(q==0||q==3?x+1:x-1):x; u32 ny=n->yuv[k];
                    R+=(n->rb[k]-rb)*w; G+=(n->g[k]-g)*w; Y+=((ny&0xff00ff)-(y&0xff00ff))*w; V+=((ny>>8)-(y>>8))*w; any=true; }
                if(any){ Row *o=s<2?a:b; int k=i+(s&1); o->rb[k]=(R+0x80008)>>4&0xff00ff; o->g[k]=(G+8)>>4; o->yuv[k]=((Y+0x80008)>>4&0xff00ff)|((V+8)>>4&255)<<8; } } } }
    edges(a,2*LCD_W); edges(b,2*LCD_W); }
static void average(const Row *const r[5],int py,u32 (*acc)[3*LCD_W/2][2],u32 cells){ // adds one doubled row to the three rows it falls in; 256 parts make a pixel
    static const u8 v0[4]={48,16,32,48},v1[4]={0,32,16,0}; int top=py*3/4; u32 w0=v0[py],w1=v1[py];
    for(int c=0;c<LCD_W/8;c++){ if(!(cells>>c&1))continue;
        for(int k=0;k<4;k++){ int x=c*16+k*4+PAD,o=c*12+k*3; const u32 *m[2]={r[2]->rb+x,r[2]->g+x};
            for(int j=0;j<2;j++){ const u32 *p=m[j]; u32 h0=3*p[0]+p[1],h1=2*(p[1]+p[2]),h2=p[2]+3*p[3]; u32 (*t)[2]=acc[top]+o; t[0][j]+=h0*w0; t[1][j]+=h1*w0; t[2][j]+=h2*w0; if(w1){ t=acc[top+1]+o; t[0][j]+=h0*w1; t[1][j]+=h1*w1; t[2][j]+=h2*w1; } } }
        for(int x=c*16+PAD;x<c*16+16+PAD;x++){ int kind[4]; if(!corners(r,x,kind))continue; int px=(x-PAD)&3,ox=((x-PAD)>>2)*3+px*3/4; u32 rb=r[2]->rb[x],g=r[2]->g[x];
            for(int q=0;q<4;q++)if(kind[q]){ const Row *n=kind[q]&8?r[2]:r[q<2?3:1]; int k=kind[q]&8?(q==0||q==3?x+1:x-1):x; u32 R=n->rb[k]-rb,G=n->g[k]-g; const u8 *w=cut3[kind[q]&3][q][py][px];
                for(int s=0;s<4;s++)if(w[s]){ u32 *t=acc[top+(s>>1)][ox+(s&1)]; t[0]+=R*w[s]; t[1]+=G*w[s]; } } } } }
static void direct(const Row *const r[5],int py,u32 (*acc)[3*LCD_W/2][2],u32 cells){ // adds one row of the picture to the two rows it falls in; 256 parts make a pixel
    u32 (*big)[2]=acc[py*2],(*half)[2]=acc[1];
    for(int c=0;c<LCD_W/8;c++){ if(!(cells>>c&1))continue;
        for(int k=0;k<4;k++){ int x=c*8+k*2+PAD,o=c*12+k*3; const u32 *m[2]={r[2]->rb+x,r[2]->g+x};
            for(int j=0;j<2;j++){ u32 a=m[j][0]*64,b=m[j][1]*64; half[o][j]+=2*a; half[o+1][j]+=a+b; half[o+2][j]+=2*b; big[o][j]+=4*a; big[o+1][j]+=2*(a+b); big[o+2][j]+=4*b; } }
        for(int x=c*8+PAD;x<c*8+8+PAD;x++){ int kind[4]; if(!corners(r,x,kind))continue; int px=(x-PAD)&1,ox=((x-PAD)>>1)*3+px; u32 rb=r[2]->rb[x],g=r[2]->g[x];
            for(int q=0;q<4;q++)if(kind[q]){ const Row *n=kind[q]&8?r[2]:r[q<2?3:1]; int k=kind[q]&8?(q==0||q==3?x+1:x-1):x; u32 R=n->rb[k]-rb,G=n->g[k]-g; const u8 *w=cut1[kind[q]&3][q][py][px];
                for(int s=0;s<4;s++)if(w[s]){ u32 *t=acc[py+(s>>1)][ox+(s&1)]; t[0]+=R*w[s]; t[1]+=G*w[s]; } } } } }
int smooth_begin(const u16 *pic,bool all){
    if(!ready){ tables(); all=true; } u16 diff[LCD_H/2]; int sum=0,at=0;
    for(int y=0;y<LCD_H/2;y++){ const u32 *a=(const u32*)(pic+y*2*LCD_W); u32 *b=(u32*)(last+y*2*LCD_W); u32 d=0; // 8 pixels are 4 words
        for(int c=0;c<LCD_W/8;c++){ const u32 *p=a+c*4,*q=b+c*4; if((p[0]^q[0])|(p[1]^q[1])|(p[2]^q[2])|(p[3]^q[3])|(p[64]^q[64])|(p[65]^q[65])|(p[66]^q[66])|(p[67]^q[67]))d|=1u<<c; }
        diff[y]=all?0xffff:d; }
    memcpy(last,pic,sizeof last);
    for(int y=0;y<LCD_H/2;y++){ u32 d=0; for(int k=y-2;k<=y+2;k++)if(k>=0&&k<LCD_H/2)d|=diff[k]; need[y+1]=d|d<<1|d>>1; sum+=__builtin_popcount(need[y+1]); }
    int half=0; while(at<LCD_H/2&&half*2<sum)half+=__builtin_popcount(need[++at]);
    return sum?at:0; }
void smooth_rows(int half,int from,int to,u16 *tex){
    Row *src=work[half].src,*mid=work[half].mid; int have=-9,done=-9; // the last row loaded, and the last doubled
    for(int y=from;y<to;y++){ if(!need[y+1])continue; u32 cells=need[y+1]; for(int k=0;k<3;k++)for(int c=0;c<LCD_W/8;c++)if(cells>>c&1)memset(work[half].acc[k][c*12],0,12*8);
        int first=y*2-!g_smooth_light,end=y*2+1+!g_smooth_light; if(done+1>first)first=done+1; if(first<0)first=0; if(end>LCD_H-1)end=LCD_H-1;
        for(int s=first;s<=end;s++){ const Row *r[5]; int lo=s-2; if(have<lo-1)have=lo-1; if(have<-1)have=-1; while(have<s+2&&have<LCD_H-1){ have++; load(&src[have&7],last+have*LCD_W); edges(&src[have&7],LCD_W); }
            for(int k=0;k<5;k++){ int t=s-2+k; t=t<0?0:t>LCD_H-1?LCD_H-1:t; r[k]=&src[t&7]; }
            if(g_smooth_light){ direct(r,s&1,work[half].acc,cells); continue; }
            int p=s/2+1; u32 n=need[p]|need[p-1]|need[p+1]; twice(r,&mid[s*2&7],&mid[(s*2+1)&7],n|n<<1|n>>1); done=s; }
        if(!g_smooth_light)for(int k=0;k<4;k++){ const Row *r[5]; for(int j=0;j<5;j++){ int t=y*4+k-2+j; t=t<0?0:t>2*LCD_H-1?2*LCD_H-1:t; r[j]=&mid[t&7]; } average(r,k,work[half].acc,cells); }
        for(int k=0;k<3;k++){ u16 *o=tex+my[y*3+k]; for(int c=0;c<LCD_W/8;c++)if(cells>>c&1)for(int x=c*12;x<c*12+12;x++){ const u32 *a=work[half].acc[k][x]; o[mx[x]]=(a[0]>>27)<<11|(a[1]>>10&63)<<5|(a[0]>>11&31); } } } }
