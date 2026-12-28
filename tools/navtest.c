// SPDX-License-Identifier: GPL-2.0-or-later
// Checks 3DS mode's directions: from every position of a menu, press each one and compare cursor, page and picture with the
// same position reached by the toy's own Select button alone. Usage: navtest ROM STATE SCENE COLS PER CUR [PAGE] [KEYS]
// STATE is a home screen saved by "host -s"; SCENE is opened with the game's own scene change. KEYS (o = OK) are pressed first;
// a leading ~ skips the picture comparison, for screens that keep moving. All hex.
#include "../source/core/gpl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXP 32
#define PHASES 96
static s16 a[4096]; static u16 *rom; static u32 o,cur,page; static u16 ref[MAXP][PHASES][LCD_W*LCD_H]; static u16 key[MAXP];
static Machine st[MAXP]; static int np;
static int least=-99,wrong; // no picture may show a page before this one (pictures are a tick behind the variables)
static void run(int n,u32 b,u32 dir){ while(n--){ int shown=page?(s16)M.ram[page]:0; Pad p={b,dir,0,0}; gpl_set_buttons(pad_tick(&p)); gpl_run_frame(); mods_tick(); if(page&&least!=-99&&!g_hold&&shown<least)wrong++; while(spu_read(a,2048)); } }
static u16 at(void){ return M.ram[cur]|(page?M.ram[page]<<8:0); }
// pixels that never had this colour while the reference was watched for three seconds: ignores things that move by themselves
static int diff(const u16 *x,int r){ int n=0; for(int i=0;i<LCD_W*LCD_H;i++){ int p=0; while(p<PHASES&&ref[r][p][i]!=x[i])p++; n+=p==PHASES; } return n; }
int main(int c,char **v){
    rom=malloc(GPL_ROM_BYTES); FILE *f=fopen(v[1],"rb"); if(!f||fread(rom,1,GPL_ROM_BYTES,f)!=GPL_ROM_BYTES)return 2; fclose(f); gpl_reset(rom);
    f=fopen(v[2],"rb"); if(!f||fread(&M,sizeof M,1,f)!=1||fread((u8*)rom+SAVE_OFFSET,SAVE_SIZE,1,f)!=1)return 2; fclose(f); mods_enable(true);
    int sc=strtol(v[3],0,16),k=strtol(v[4],0,16),n=strtol(v[5],0,16); run(20,0,0); o=M.ram[0x1180]; M.ram[o+4]=sc; run(150,0,0);
    const char *q=c>8?v[8]:""; bool pics=*q!='~'; if(!pics)q++; for(;*q;q++){ run(3,BTN_PB3,0); run(60,0,0); }
    u32 d=sc==0xb?o:M.ram[o+2]; cur=d+strtol(v[6],0,16); page=c>7&&strtol(v[7],0,16)?d+strtol(v[7],0,16):0; u16 state=M.ram[M.ram[o+2]];
    for(np=0;np<MAXP;np++){ u16 w=at(); if(np&&w==key[0])break; key[np]=w; for(int p=0;p<PHASES;p++){ run(1,0,0); memcpy(ref[np][p],g_lcd,sizeof g_lcd); } st[np]=M; run(3,BTN_PB5,0); run(60,0,0); }
    int bad=0,worst=0; static const char *nm[4]={"left","right","up","down"};
    for(int i=0;i<np;i++){ printf("%x:",key[i]); for(int b=0;b<4;b++){
        M=st[i]; cpu_reset_idle(); run(1,0,0); u16 was=page?M.ram[page]:0; wrong=0; least=!b||b==2?(was?was-1:0):-99; run(3,0,1<<b); run(110,0,0); least=-99; u16 w=at(); if(wrong){ printf("(wrong page shown for %d ticks)",wrong); bad++; } int r=-1,best=1<<30; for(int j=0;j<np;j++)if(key[j]==w)r=j;
        if(M.ram[o+5]==sc&&M.ram[M.ram[o+2]]==state&&r>=0)best=diff(g_lcd,r);
        printf(" %s>",nm[b]); if(M.ram[o+5]!=sc)printf("scene %x",M.ram[o+5]); else if(M.ram[M.ram[o+2]]!=state)printf("state %x",M.ram[M.ram[o+2]]); else printf("%x",w);
        if(best<1<<30){ if(best>worst)worst=best; if(pics&&best>200){ printf("(%d px differ)",best); bad++; } } else if(r<0&&M.ram[o+5]==sc&&M.ram[M.ram[o+2]]==state){ printf("(UNKNOWN)"); bad++; } } puts(""); }
    printf("scene %02x: %d positions, worst picture difference %d of 20480 pixels, %d problems\n",sc,np,worst,bad); (void)k; (void)n; return bad!=0;
}
