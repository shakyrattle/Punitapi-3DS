// SPDX-License-Identifier: GPL-2.0-or-later
// Sprites for the guide, decoded from the dump. The addresses are those the game itself uses, read from its live sprite tables.
#include "gpl.h"
#include <string.h>
static void part(u16 *px,u32 at,u32 pal,int bpp,int x,int y,int w,int h){ // at, pal: byte offsets in the dump
    const u8 *s=(const u8*)g_rom+at; const u16 *c=g_rom+pal/2+1; int row=w*bpp/8;
    for(int j=0;j<h;j++,s+=row)for(int i=0;i<w;i++){ int bit=i*bpp; const u8 *b=s+(bit>>3); u32 v=((u32)b[0]<<8|b[1])>>(16-(bit&7)-bpp)&((1<<bpp)-1);
        if(v&&x+i<ART_SIZE&&y+j<ART_SIZE)px[(y+j)*ART_SIZE+x+i]=c[v]<<1|1; } }
bool art_decode(int id,u16 *px,Box *box){
    memset(px,0,ART_SIZE*ART_SIZE*2); if(!g_rom||id<0||id>=ART_COUNT)return false;
    static const struct { u8 kind,n,frame; } big[ART_COUNT-ART_BIG]={ // 0 character, 1 drink, 2 ingredient
        [ART_TAPI-ART_BIG]={0,0,0},[ART_HAPPY-ART_BIG]={0,0,1},[ART_SAD-ART_BIG]={0,0,2},[ART_SHOCK-ART_BIG]={0,0,3},[ART_CAT-ART_BIG]={0,1,0},[ART_RABBIT-ART_BIG]={0,2,0},
        [ART_PANDA-ART_BIG]={0,5,0},[ART_BERRY-ART_BIG]={0,16,0},[ART_BIRTHDAY-ART_BIG]={0,52,0},[ART_MOON-ART_BIG]={0,63,0},[ART_RAINBOW-ART_BIG]={0,70,0},[ART_DEVIL-ART_BIG]={0,74,0},
        [ART_SANTA-ART_BIG]={0,78,0},[ART_STAR-ART_BIG]={0,86,0},[ART_PEARL-ART_BIG]={0,92,0},[ART_D_RABBIT-ART_BIG]={1,1,0},[ART_D_PANDA-ART_BIG]={1,2,0},[ART_D_BIRD-ART_BIG]={1,3,0},
        [ART_D_MELON-ART_BIG]={1,5,0},[ART_D_PINE-ART_BIG]={1,6,0},[ART_D_BERRY-ART_BIG]={1,7,0},[ART_MILK-ART_BIG]={2,0,0},[ART_CANDY-ART_BIG]={2,1,0},[ART_COOKIE-ART_BIG]={2,5,0},[ART_MATCHA-ART_BIG]={2,9,0},
        [ART_CHOCO-ART_BIG]={2,16,0},[ART_HONEY-ART_BIG]={2,18,0} };
    if(id>=ART_BIG){ static const u32 base[3]={0x0703bc,0x24f19c,0x27679c},step[3]={0x2000,0x800,0x800},pal[3]={0x2da590,0x2e98b2,0x2defb2}; int k=big[id-ART_BIG].kind,n=big[id-ART_BIG].n;
        part(px,base[k]+n*step[k]+big[id-ART_BIG].frame*0x800,k||n?pal[k]+n*34:0x2da510,4,0,0,64,64); }
    else if(id<ART_CARD)part(px,0x320388+id*0x300,0x32d8f8,6,0,0,32,32);
    else if(id<ART_GIRL){ u32 a=0x39e240+(id-ART_CARD)*0x5a0,p=0x39df64; part(px,a,p,6,0,0,32,32); part(px,a+0x300,p,6,32,0,8,32); part(px,a+0x3c0,p,6,0,32,32,16); part(px,a+0x540,p,6,32,32,8,16); }
    else if(id==ART_GIRL){ u32 a=0x3a0f40,p=0x39dfe6; part(px,a,p,6,0,0,32,32); part(px,a+0x300,p,6,16,32,32,16); part(px,a+0x480,p,6,32,0,8,32); }
    else { u32 a=0x327af8,p=0x32dac0; part(px,a+0x300,p,6,0,0,64,32); part(px,a+0x900,p,6,0,32,64,16);
        if(id==ART_BOOTH)for(int y=0;y<ART_SIZE;y++)for(int x=0;x<ART_SIZE;x++){ int r=0,g=0,b=0,n=0; // the same at half size
            if(x<32&&y<32)for(int k=0;k<4;k++){ u16 v=px[(y*2+k/2)*ART_SIZE+x*2+k%2]; if(v){ r+=v>>11; g+=v>>6&31; b+=v>>1&31; n++; } }
            px[y*ART_SIZE+x]=n>1?(r/n)<<11|(g/n)<<6|(b/n)<<1|1:0; } } // the stall without the bushes beside it
    int x0=ART_SIZE,y0=ART_SIZE,x1=0,y1=0; for(int y=0;y<ART_SIZE;y++)for(int x=0;x<ART_SIZE;x++)if(px[y*ART_SIZE+x]){ if(x<x0)x0=x; if(x>=x1)x1=x+1; if(y<y0)y0=y; if(y>=y1)y1=y+1; }
    if(!x1)return false; *box=(Box){x0,y0,x1-x0,y1-y0}; return true; }
