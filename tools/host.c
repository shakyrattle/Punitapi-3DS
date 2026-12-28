// SPDX-License-Identifier: GPL-2.0-or-later
// Desktop test harness: runs the core headless from a small input script.
//   host ROM [-t level] [-o dir] [-w audio.raw] [-l state] [-s state] TOKEN...
// Tokens:  N        run N frames            K:N   hold keys K (hex mask) N frames, then release 5 (K:N:Z releases Z)
//          @name    write a screenshot      /N    while running, also take a shot every N frames (0 = off)
//          R        start over: blank save and power cycle, in the same process
//   -mods turns 3DS mode on, -newgame starts with a blank save
//          xN       repeat the next token N times          !N  assert screen is not a single colour
#include "../source/core/gpl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static u16 *rom; static const char *dir="."; static FILE *w; static FILE *hl; static FILE *rec; // -rec FILE: one byte of buttons per tick, for the SELFTEST build
 static int shot,every,fno,clk,ctl,swings; static u32 lastk;
static u64 hsh=14695981039346656037ull; static void mixh(const void *p,size_t n){ const u8 *b=p; while(n--)hsh=(hsh^*b++)*1099511628211ull; }
static long long nz; static int peak;
static void dump(const char *nm){ char p[1024]; if(nm)snprintf(p,1024,"%s/%04d_%s.ppm",dir,shot++,nm); else snprintf(p,1024,"%s/%04d.ppm",dir,shot++);
    FILE *o=fopen(p,"wb"); if(!o){perror(p);exit(1);} fprintf(o,"P6 128 160 255\n");
    for(int x=0;x<LCD_W*LCD_H;x++){ u16 q=g_lcd[x]; u8 t[3]={(q>>11&31)*255/31,(q>>6&31)*255/31,(q>>1&31)*255/31}; fwrite(t,1,3,o); } fclose(o); }
static void run(int n,u32 k){ s16 a[4096]; size_t g; while(n--){ u32 K=k; if(ctl){ Pad p={k&0x7e,k>>8&15,0,k&0x1000?-1:k&0x2000?1:0}; K=pad_tick(&p); if((K&~lastk)&6)swings++; lastk=K; } gpl_set_buttons(K); if(rec)fputc((int)k,rec); gpl_run_frame(); mods_tick(); if(clk)mods_clock(clk/100000,clk%100000); fno++; mixh(g_lcd,sizeof g_lcd); mixh(&M.ram[0x130e],16);
    if(hl)fprintf(hl,"%d rng %04x%04x lcd %016llx sp %04x now %llu\n",fno,M.ram[0x1315],M.ram[0x1314],(unsigned long long)hsh,M.cpu.r[0],(unsigned long long)M.now);
    while((g=spu_read(a,2048))){ for(size_t i=0;i<g*2;i++){ int v=abs(a[i]); if(v)nz++; if(v>peak)peak=v; } mixh(a,g*4); if(w)fwrite(a,4,g,w); }
    if(every&&fno%every==0)dump(0); } }
int main(int c,char **v){
    if(c<2)return 1; rom=malloc(GPL_ROM_BYTES); FILE *f=fopen(v[1],"rb"); if(!f||fread(rom,1,GPL_ROM_BYTES,f)!=GPL_ROM_BYTES){fprintf(stderr,"cannot read ROM\n");return 2;} fclose(f);
    const char *save=0; int rep=1,prof=0; gpl_reset(rom);
    for(int i=2;i<c;i++){ char *a=v[i];
        if(!strcmp(a,"-en")){ static u8 en[1<<19]; f=fopen(v[++i],"rb"); size_t n=f?fread(en,1,sizeof en,f):0; if(f)fclose(f); if(!english_load(en,n)||!english_set(true)){ fprintf(stderr,"English refused\n"); return 4; } continue; }
        if(!strcmp(a,"en0")||!strcmp(a,"en1")){ english_set(a[2]=='1'); continue; }
        if(!strncmp(a,"goto",4)){ M.ram[M.ram[0x1180]+4]=strtol(a+4,0,16); continue; } // the game's own scene change, safe from the home screen
        if(!strncmp(a,"clip",4)){ static s16 o[8192]; int rate=0; size_t n=spu_clip(atoi(a+4),o,8192,&rate); u64 h=14695981039346656037ull; for(size_t k=0;k<n*2;k++)h=(h^((u8*)o)[k])*1099511628211ull; printf("%zu at %d, %08x\n",n,rate,(u32)h); if(w)fwrite(o,2,n,w); continue; } // a menu sound; also written to -w
        if(!strcmp(a,"art")){ static u16 px[ART_COUNT*4096]; Box b; int ok=0; for(int k=0;k<ART_COUNT;k++)ok+=art_decode(k,px+k*4096,&b); u64 h=14695981039346656037ull; for(size_t k=0;k<sizeof px;k++)h=(h^((u8*)px)[k])*1099511628211ull; printf("%d of %d sprites, %08x\n",ok,ART_COUNT,(u32)h); if(w)fwrite(px,1,sizeof px,w); continue; } // the guide's sprites; also written to -w
        if(!strcmp(a,"light")){ g_smooth_light=true; continue; }
        if(!strncmp(a,"smooth",6)){ // smoothN: N ticks, smoothing each picture; what is done piece by piece must equal doing it all at once
            static u16 A[65536],B[65536]; int bad=0; smooth_begin(g_lcd,true); smooth_rows(0,0,LCD_H/2,A);
            for(int k=atoi(a+6);k>0;k--){ run(1,k%40<3?8:0); int at=smooth_begin(g_lcd,false); if(at){ smooth_rows(1,at,LCD_H/2,A); smooth_rows(0,0,at,A); } smooth_begin(g_lcd,true); smooth_rows(0,0,LCD_H/2,B); bad+=!!memcmp(A,B,sizeof A); }
            u64 h=14695981039346656037ull; for(size_t k=0;k<sizeof A;k++)h=(h^((u8*)A)[k])*1099511628211ull; printf("smoothed: %d wrong, %08x\n",bad,(u32)h); continue; }
        if(!strcmp(a,"time")){ int m,d; u32 t; if(mods_time(&m,&d,&t))printf("%d/%d %u:%02u\n",m,d,t/3600,t/60%60); else puts("none"); continue; }
        if(!strcmp(a,"-pad")){ ctl=1; continue; } // K may then hold directions 100 left 200 right 400 up 800 down, straw 1000 left 2000 right
        if(!strcmp(a,"R")){ memset((u8*)rom+SAVE_OFFSET,0xff,SAVE_SIZE); gpl_reset(rom); continue; }
        if(!strcmp(a,"-t"))g_trace=atoi(v[++i]); else if(!strcmp(a,"-o"))dir=v[++i]; else if(!strcmp(a,"-w"))w=fopen(v[++i],"wb");
        else if(!strcmp(a,"-p"))prof=1; else if(!strcmp(a,"-hl"))hl=fopen(v[++i],"w"); else if(!strcmp(a,"-rec"))rec=fopen(v[++i],"wb"); else if(!strcmp(a,"-mods"))mods_enable(true); else if(!strcmp(a,"-newgame"))memset((u8*)rom+SAVE_OFFSET,0xff,SAVE_SIZE); else if(!strcmp(a,"-noskip"))g_idle_skip=false; else if(!strcmp(a,"-slowcpu"))g_slow_cpu=true; else if(!strcmp(a,"-nodraw"))g_render=false; else if(!strcmp(a,"-s"))save=v[++i];
        else if(!strcmp(a,"-l")){ f=fopen(v[++i],"rb"); if(!f||fread(&M,sizeof M,1,f)!=1||fread((u8*)rom+SAVE_OFFSET,SAVE_SIZE,1,f)!=1||fread(g_lcd,sizeof g_lcd,1,f)!=1){fprintf(stderr,"bad state\n");return 3;} fclose(f); }
        else if(*a=='r'){ // rN:seed  monkey test: N frames of random human-speed input
            int n=0,seed=1; sscanf(a+1,"%d:%d",&n,&seed); srand(seed); static const u32 ks[]={8,8,8,0x20,0x20,0x20,0x10,0x40,2,4,2,4};
            while(n>0){ int q=2+rand()%4,z=5+rand()%50; u32 key=ks[rand()%12]; if(key<8)z=2; run(q,key); run(z,0); n-=q+z; } }
        else if(*a=='c')gpl_rtc_catchup(atoi(a+1)); // cN: pretend N seconds passed while closed
        else if(*a=='t')clk=atoi(a+1); // tDDDSSSSS: 3DS mode's clock, held at day DDD, second SSSSS (t0 = off)
        else if(*a=='@')dump(a+1); else if(*a=='/')every=atoi(a+1); else if(*a=='x')rep=atoi(a+1);
        else { unsigned k; int n; for(;rep>0;rep--){ int z=5; if(sscanf(a,"%x:%d:%d",&k,&n,&z)>=2){ run(n,k); run(z,0); } else run(atoi(a),0); } rep=1; } }
    if(save){ f=fopen(save,"wb"); fwrite(&M,sizeof M,1,f); fwrite((u8*)rom+SAVE_OFFSET,SAVE_SIZE,1,f); fwrite(g_lcd,sizeof g_lcd,1,f); fclose(f); }
    fprintf(stderr,"frame %u t %.2fs pc %06x halted %u ppu %04x flashdirty %d audio nonzero %lld peak %d swings %d hash %016llx\n",M.frame,(double)M.now/GPL_CLOCK,M.cpu.pc,M.cpu.halted,M.io[0x7f],g_flash_dirty,nz,peak,swings,(unsigned long long)hsh);
#ifdef PROFILE
    extern u32 g_prof[]; extern u64 g_ops; if(prof){ fprintf(stderr,"ops per frame %.0f\n",(double)g_ops/fno); for(int b=0;b<25;b++){ u64 best=0; u32 bi=0; for(u32 q=0;q<0x4000;q++){ u64 t=0; for(int z=0;z<16;z++)t+=g_prof[q*16+z]; if(t>best){best=t;bi=q;} } fprintf(stderr,"block %05x %.1f%%\n",bi*16,100.0*best/g_ops); for(int z=0;z<16;z++)g_prof[bi*16+z]=0; } } if(0)for(int j=0;j<40;j++){ u32 m=0,q=0; for(u32 i=0;i<0x40000;i++)if(g_prof[i]>m){m=g_prof[i];q=i;} fprintf(stderr,"%06x %u\n",q,m); g_prof[q]=0; }
#endif
    (void)prof; return 0;
}
