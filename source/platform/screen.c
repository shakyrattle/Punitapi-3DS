// SPDX-License-Identifier: GPL-2.0-or-later
// Top screen: the game's 128x160 picture. What is around it and on the bottom screen: ui.c and menu.c.
#include "menu.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
static C3D_RenderTarget *top,*bot; static C3D_Tex tex; static C3D_Tex big; static C3D_RenderTarget *rt; static bool small,black,smooth=true,art;
static C3D_Tex fine; static u8 mort[8]; // fine: the smoothed picture, at its size on screen
static Thread helper; static LightEvent go,done; static volatile bool quit; static volatile int split; // a New 3DS smooths half of the picture on its spare core
#define COL(r,g,b) C2D_Color32(r,g,b,255)
static void help(void *arg){ for(;;){ LightEvent_Wait(&go); if(quit)return; smooth_rows(1,split,LCD_H/2,fine.data); LightEvent_Signal(&done); } }
void screen_init(void) {
    gfxInitDefault(); C3D_Init(C3D_DEFAULT_CMDBUF_SIZE); C2D_Init(4096); C2D_Prepare();
    top=C2D_CreateScreenTarget(GFX_TOP,GFX_LEFT); bot=C2D_CreateScreenTarget(GFX_BOTTOM,GFX_LEFT);
    C3D_TexInit(&tex,128,256,GPU_RGBA5551); C3D_TexSetFilter(&tex,GPU_NEAREST,GPU_NEAREST); memset(tex.data,0,tex.size); C3D_TexFlush(&tex);
    // 1.5x is not an integer, so go nearest 3x into VRAM first and let the GPU average down 2:1
    C3D_TexInitVRAM(&big,512,512,GPU_RGB565); C3D_TexSetFilter(&big,GPU_LINEAR,GPU_LINEAR); rt=C3D_RenderTargetCreateFromTex(&big,GPU_TEXFACE_2D,0,GPU_RB_DEPTH16);
    for(int i=0;i<8;i++) mort[i]=(i&1)|(i&2)<<1|(i&4)<<2;
    C3D_TexInit(&fine,256,256,GPU_RGB565); C3D_TexSetFilter(&fine,GPU_NEAREST,GPU_NEAREST); memset(fine.data,0,fine.size);
    bool is_new=false; APT_CheckNew3DS(&is_new); g_smooth_light=!is_new; LightEvent_Init(&go,RESET_ONESHOT); LightEvent_Init(&done,RESET_ONESHOT);
    if(is_new){ s32 prio=0x30; svcGetThreadPriority(&prio,CUR_THREAD_HANDLE); helper=threadCreate(help,NULL,8192,prio,2,false); } // without it the main thread does both halves
    art=ui_init();
}
static void upload(bool all) {
    if(smooth&&!small){ split=smooth_begin(g_lcd,all); if(!split)return; // the same picture as before
        if(helper){ LightEvent_Signal(&go); smooth_rows(0,0,split,fine.data); LightEvent_Wait(&done); } else { smooth_rows(0,0,split,fine.data); smooth_rows(1,split,LCD_H/2,fine.data); }
        C3D_TexFlush(&fine); return; }
    // linear -> 8x8 Morton tiles
    u16 *d=tex.data; const u16 *s=g_lcd;
    for(int ty=0;ty<LCD_H;ty+=8) for(int tx=0;tx<LCD_W;tx+=8,d+=64)
        for(int y=0;y<8;y++){ const u16 *r=s+(ty+y)*LCD_W+tx; u16 *o=d+(mort[y]<<1); for(int x=0;x<8;x++) o[mort[x]]=r[x]; }
    GSPGPU_FlushDataCache(tex.data,128*160*2);
}
void screen_upload(void){ upload(false); }
void screen_layout(bool s,bool b,bool f){ bool same=s==small&&f==smooth; small=s; black=b; smooth=f; if(!same)upload(true); }
static void picture(float x,float y){
    if(smooth&&!small){ Tex3DS_SubTexture st={192,240,0,1,192/256.f,16/256.f}; C2D_DrawImageAt((C2D_Image){&fine,&st},x,y,0,NULL,1,1); return; }
    Tex3DS_SubTexture one={128,160,0,1,1,96.f/256},three={384,480,0,1,384.f/512,32.f/512}; C2D_Image im=small?(C2D_Image){&tex,&one}:(C2D_Image){&big,&three};
    C2D_DrawImageAt(im,x,y,0,NULL,small?1:.5f,small?1:.5f); }
static void frame(float x,float y,float w,float h){ // a soft shadow and a white edge
    u32 a=C2D_Color32(60,20,50,90),z=C2D_Color32(60,20,50,0); const float s=9;
    C2D_DrawRectangle(x-s,y,0,s,h,z,a,z,a); C2D_DrawRectangle(x+w,y,0,s,h,a,z,a,z); if(small){ C2D_DrawRectangle(x,y+h,0,w,s,a,a,z,z); C2D_DrawRectangle(x,y-s,0,w,s,z,z,a,a); }
    C2D_DrawRectSolid(x-2,y-2,0,w+4,h+4,COL(255,250,252)); }
// The date in the left corner and the time in the right one, in the style of the game's own clock, when that is not on screen.
static void label(const char *s,float x,float y,float a){
    u32 edge=C2D_Color32f(1,1,1,a),ink=C2D_Color32(0xc2,0x38,0x6b,(u8)(a*255)); static const s8 o[8][2]={{-2,0},{2,0},{0,-2},{0,2},{-1,-1},{1,-1},{-1,1},{1,1}};
    for(int i=0;i<8;i++)ui_text(F_TITLE,s,x+o[i][0],y+o[i][1],A_CENTER,edge); ui_text(F_TITLE,s,x,y,A_CENTER,ink); }
static void corners(void){
    static float a; static char date[12],hour[12]; int m,d; u32 t; bool on=mods_time(&m,&d,&t);
    if(on){ if(g_mods){ time_t n=time(NULL); struct tm *l=gmtime(&n); if(l){ m=l->tm_mon+1; d=l->tm_mday; t=l->tm_hour*3600+l->tm_min*60; } } // the console's clock, which goes on while paused
        snprintf(date,sizeof date,"%d/%d",m&15,d&31); snprintf(hour,sizeof hour,"%u:%02u",(unsigned)(t/3600%24),(unsigned)(t/60%60)); }
    a+=on?.15f:-.25f; if(a<0)a=0; if(a>1)a=1; if(a>0){ label(date,50,28,a); label(hour,350,28,a); } }
void screen_draw(int ui,const char *msg,bool wait) {
    float w=small?128:192,h=small?160:240,x=200-w/2,y=120-h/2; C3D_FrameBegin(wait?C3D_FRAME_SYNCDRAW:0); if(art)ui_frame();
    if(!small&&!smooth){ C2D_TargetClear(rt,0xff000000); C2D_SceneBegin(rt); Tex3DS_SubTexture st={128,160,0,1,1,96.f/256}; C2D_Image im={&tex,&st}; C2D_DrawImageAt(im,0,0,0,NULL,3,3); C2D_Flush(); }
    C2D_TargetClear(top,COL(0,0,0)); C2D_SceneBegin(top);
    if(ui==UI_WELCOME){ liquid_draw(x,y,1.5f); ui_text(F_TITLE,"Punitapi-chan",200,127,A_CENTER,COL(110,60,50)); ui_text(F_TITLE,"Punitapi-chan",200,125,A_CENTER,COL(255,255,255)); }
    else { if(!black){ liquid_draw(x,y,small?1:1.5f); frame(x,y,w,h); } C2D_DrawRectSolid(x,y,0,w,h,COL(0,0,0)); if(ui!=UI_ASLEEP)picture(x,y); if(art)corners(); }
    C2D_TargetClear(bot,COL(255,232,240)); C2D_SceneBegin(bot);
    if(ui==UI_MENU||ui==UI_WELCOME){ float s=menu_shift(); if(s>0){ ui_toy(0,NULL); C2D_ViewTranslate(0,s); } menu_draw(); C2D_ViewReset(); } else ui_toy(input_visual(),msg);
    C3D_FrameEnd(0);
}
bool screen_ready(void){ return art; }
void screen_exit(void){ if(helper){ quit=true; LightEvent_Signal(&go); threadJoin(helper,U64_MAX); threadFree(helper); } ui_exit(); C3D_TexDelete(&tex); C3D_TexDelete(&fine); C3D_RenderTargetDelete(rt); C3D_TexDelete(&big); C2D_Fini(); C3D_Fini(); gfxExit(); }
