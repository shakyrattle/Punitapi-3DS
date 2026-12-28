// SPDX-License-Identifier: GPL-2.0-or-later
// Pictures, text and the toy on the bottom screen, and the drink behind the game on the top screen.
#include "ui.h"
#include <math.h>
#include <string.h>
static C2D_SpriteSheet sheet,back,front,menu; static C2D_Font font[2]; static float unit[2]; static C2D_TextBuf buf;
static C2D_Image img(int s){ return C2D_SpriteSheetGetImage(sheet,s); }
bool ui_init(void){
    sheet=C2D_SpriteSheetLoad("romfs:/sprites.t3x"); back=C2D_SpriteSheetLoad("romfs:/back.t3x"); front=C2D_SpriteSheetLoad("romfs:/front.t3x"); menu=C2D_SpriteSheetLoad("romfs:/menu.t3x");
    font[0]=C2D_FontLoad("romfs:/body.bcfnt"); font[1]=C2D_FontLoad("romfs:/title.bcfnt"); buf=C2D_TextBufNew(1024);
    for(int i=0;i<2;i++)if(font[i]){ C2D_FontSetFilter(font[i],GPU_LINEAR,GPU_LINEAR); unit[i]=C2D_FontGetInfo(font[i])->tglp->cellHeight/30.f; } // citro2d scales every font to 30 pixels: undo it
    return sheet&&back&&front&&menu&&font[0]&&font[1]&&C2D_SpriteSheetCount(sheet)==S_COUNT; }
static C3D_Tex art; static Box box[ART_COUNT]; static bool have_art; // 8x8 cells of 64 pixels
_Static_assert(ART_COUNT<=64,"the texture is full");
void ui_load_art(void){
    static u16 px[ART_SIZE*ART_SIZE]; if(have_art||!C3D_TexInit(&art,512,512,GPU_RGBA5551))return;
    C3D_TexSetFilter(&art,GPU_NEAREST,GPU_NEAREST); memset(art.data,0,art.size); u16 *d=art.data; have_art=true;
    for(int k=0;k<ART_COUNT;k++){ if(!art_decode(k,px,&box[k])){ box[k].w=0; continue; }
        for(int y=0;y<ART_SIZE;y++)for(int x=0;x<ART_SIZE;x++){ int X=k%8*ART_SIZE+x,Y=k/8*ART_SIZE+y,m=0; for(int b=0;b<3;b++)m|=(X>>b&1)<<2*b|(Y>>b&1)<<(2*b+1); d[((Y>>3)*64+(X>>3))*64+m]=px[y*ART_SIZE+x]; } } // 8x8 Morton tiles
    C3D_TexFlush(&art); }
void ui_art(int k,float x,float y,bool dark){
    if(!have_art||k<0||k>=ART_COUNT||!box[k].w)return; const Box *b=&box[k]; float l=k%8*ART_SIZE+b->x,t=k/8*ART_SIZE+b->y;
    Tex3DS_SubTexture s={b->w,b->h,l/512,1-t/512,(l+b->w)/512,1-(t+b->h)/512}; C2D_Image im={&art,&s}; C2D_ImageTint shade; C2D_PlainImageTint(&shade,RGB(0x6d4a63),1);
    C2D_DrawImageAt(im,floorf(x-b->w/2.f+.5f),floorf(y-b->h/2.f+.5f),0,dark?&shade:NULL,1,1); }
void ui_exit(void){ if(have_art)C3D_TexDelete(&art); if(sheet)C2D_SpriteSheetFree(sheet); if(back)C2D_SpriteSheetFree(back); if(front)C2D_SpriteSheetFree(front); if(menu)C2D_SpriteSheetFree(menu);
    for(int i=0;i<2;i++)if(font[i])C2D_FontFree(font[i]); C2D_TextBufDelete(buf); }
void ui_frame(void){ C2D_TextBufClear(buf); }
void ui_sprite(int s,float x,float y){ C2D_DrawImageAt(img(s),floorf(x+.5f),floorf(y+.5f),0,NULL,1,1); }
void ui_icon(int s,float x,float y,u32 col){ C2D_ImageTint t; C2D_PlainImageTint(&t,col,1); C2D_DrawImageAt(img(s),floorf(x+.5f),floorf(y+.5f),0,&t,1,1); }
void ui_text(int f,const char *s,float x,float y,int align,u32 col){
    C2D_Text t; C2D_TextFontParse(&t,font[f],buf,s); C2D_TextOptimize(&t); float k=unit[f];
    if(align==A_CENTER){ float w=0; C2D_TextGetDimensions(&t,k,k,&w,NULL); x-=w/2; }
    C2D_DrawText(&t,C2D_WithColor|C2D_AtBaseline,floorf(x+.5f),floorf(y+.5f),0,k,k,col); }
static void part(C2D_Image im,int sx,int sy,int sw,int sh,float x,float y,float w,float h){ // a piece of a picture, stretched
    Tex3DS_SubTexture a=*im.subtex,b=a; float W=a.width,H=a.height;
    b.width=sw; b.height=sh; b.left=a.left+(a.right-a.left)*sx/W; b.right=a.left+(a.right-a.left)*(sx+sw)/W; b.top=a.top+(a.bottom-a.top)*sy/H; b.bottom=a.top+(a.bottom-a.top)*(sy+sh)/H;
    im.subtex=&b; C2D_DrawImageAt(im,x,y,0,NULL,w/sw,h/sh); }
void ui_pill(int s,float x,float y,float w){
    C2D_Image i=img(s); int W=i.subtex->width,h=i.subtex->height,c=h/2+3; x=floorf(x+.5f); y=floorf(y+.5f); if(c>w/2)c=w/2; // c: width of an end
    part(i,0,0,c,h,x,y,c,h); if(w>2*c)part(i,W/2-2,0,4,h,x+c,y,w-2*c,h); part(i,W-c,0,c,h,x+w-c,y,c,h); }
void ui_card(float x,float y,float w,float h){
    C2D_Image i=img(S_CARD); static const int at[4]={0,20,44,64}; float X[4]={x,x+20,x+w-20,x+w},Y[4]={y,y+20,y+h-20,y+h};
    for(int r=0;r<3;r++)for(int c=0;c<3;c++)part(i,at[c],at[r],at[c+1]-at[c],at[r+1]-at[r],X[c],Y[r],X[c+1]-X[c],Y[r+1]-Y[r]); }
void ui_menu_back(void){ C2D_DrawImageAt(C2D_SpriteSheetGetImage(menu,0),0,0,0,NULL,1,1); }
#define STRAW_FOOT 226 // the straw turns about its lower end, near the bottom of the cup
void ui_toy(u32 v,const char *msg){
    float lean=input_straw(),push=(v&BTN_PB4)?14:0; int side=pad_straw();
    C2D_DrawImageAt(C2D_SpriteSheetGetImage(back,0),0,0,0,NULL,1,1);
    ui_sprite(side<0?S_SIDE_ON:S_SIDE,28,72); C2D_Image r=img(side>0?S_SIDE_ON:S_SIDE); C2D_DrawImageAt(r,260,72,0,NULL,-1,1);
    C2D_Image st=img(S_STRAW); C3D_TexSetFilter(st.tex,GPU_LINEAR,GPU_LINEAR); // smooth when slanted
    Tex3DS_SubTexture cut=*st.subtex; float e=2*(cut.right-cut.left)/cut.width; cut.left+=e; cut.right-=e; cut.width-=4; st.subtex=&cut; // without its empty edges: smoothing would pick up the neighbours in the sheet
    C2D_DrawParams p={{160,STRAW_FOOT+push,28,156},{14,STRAW_FOOT-6},0,lean*.25f}; C2D_DrawImage(st,&p,NULL);
    C2D_DrawImageAt(C2D_SpriteSheetGetImage(front,0),0,128,0,NULL,1,1);
    ui_text(F_BODY,"swing to stir, tap to push",160,159,A_CENTER,ON_PLUM);
    static const struct { u32 bit; int s; float x; const char *t; } k[3]={{BTN_PB5,S_HEART,80,"Select"},{BTN_PB3,S_ROUND,160,"OK"},{BTN_PB6,S_HEART,240,"Back"}};
    for(int i=0;i<3;i++){ bool on=v&k[i].bit; ui_sprite(k[i].s+on,k[i].x-38,168); ui_text(F_BODY,k[i].t,k[i].x,(on?210:206)+(i==1),A_CENTER,on?INK:ON_PLUM); }
    ui_pill(S_PLUM_S,6,5,86); ui_icon(I_MENU,9,4,ON_PLUM); ui_text(F_BODY,"Menu",60,25,A_CENTER,ON_PLUM);
    ui_pill(S_PINK_S,268,5,46); ui_icon(I_HELP,275,4,ON_PINK);
    if(msg){ ui_pill(S_CREAM_S,56,40,208); ui_text(F_BODY,msg,160,60,A_CENTER,ROSE); }
}
// The drink: the game's own colours, a little darker. On its home screen the waves continue those in the picture; elsewhere they drift slowly.
#define DARK .74f
static u32 shade(u32 h,int a){ return C2D_Color32((h>>16&255)*DARK,(h>>8&255)*DARK,(h&255)*DARK,a); }
static void wave(float base,float x0,float y0,float k,float scroll,u32 h){
    u32 c=shade(h,255),clear=shade(h,0); float px=0,py=0;
    for(int i=0;i<=40;i++){ float x=i*10,y=y0+k*(base+4*cosf(((x-x0)/k+scroll)*(float)M_PI/32));
        if(i){ C2D_DrawTriangle(px,py+.7f,c,x,y+.7f,c,px,240,c,0); C2D_DrawTriangle(x,y+.7f,c,x,240,c,px,240,c,0);
            C2D_DrawTriangle(px,py-.7f,clear,x,y-.7f,clear,px,py+.7f,c,0); C2D_DrawTriangle(x,y-.7f,clear,x,y+.7f,c,px,py+.7f,c,0); }
        px=x; py=y; } }
void liquid_draw(float x0,float y0,float k){
    static const u32 colour[6][4]={{0xffe662,0xffb441},{0xffd5e6,0xffacc5},{0xeecdff,0xde8bf6},{0xc5eeff,0x8bd5f6},{0xcdff73,0x83e652},{0xa4eeff,0xa4de62,0xfff6a4,0xff83cd}};
    static float scroll,level,off,lift,speed,t; static bool with; static u64 last; u64 now=svcGetSystemTick(); float dt=(float)(now-last)/SYSCLOCK_ARM11; last=now; if(dt>.1f)dt=.1f; t+=dt;
    int gx,gy; const u32 *c=colour[mods_drink()]; float ease=expf(-5*dt);
    if(mods_liquid(&gx,&gy)){ // exactly with the game's; only the difference found on arriving fades out
        if(!with){ off=remainderf(scroll-gx,64); lift=level-gy; with=true; } off*=ease; lift*=ease; scroll=gx+off; level=gy+lift; speed=0; }
    else { with=false; static int was; int s=pad_straw(); if(s&&s!=was)speed+=30; was=s; if(speed>110)speed=110; speed*=expf(-.8f*dt); float want=speed*.11f; level+=(want-level)*(1-expf(-2*dt)); scroll=fmodf(scroll+(4+speed)*dt,64); }
    u32 sky=C2D_Color32(((c[0]>>16&255)+510)/3*DARK,((c[0]>>8&255)+510)/3*DARK,((c[0]&255)+510)/3*DARK,255); C2D_DrawRectSolid(0,0,0,400,240,sky);
    for(int i=0;i<4&&c[i];i++)wave(28+i*38.4f-level,x0,y0,k,scroll,c[i]);
    for(int i=0;i<8;i++){ float v=14+i*5%11,y=250-fmodf(t*v+i*83,300),x=(i&1?316:14)+(i*37%70)+3*sinf(t+i); C2D_DrawCircleSolid(x,y,0,3+i%4,C2D_Color32(255,255,255,46)); }
}
