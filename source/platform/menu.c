// SPDX-License-Identifier: GPL-2.0-or-later
// Pause menu, settings, starting over and the guide. Works by touch, or with the D-pad, A and B.
#include "menu.h"
#include "guide.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#define SLIDE 5 // the menu slides in or out in 1/5 s
enum { CONTINUE=1, HOWTO, SETTINGS, OVER, EXIT, BACK, NEW, DUMP, ENGLISH, JAPANESE, MODE_3DS, MODE_TOY, LARGE, SMALL, DRINK, BLACK, SMOOTH, SHARP, SAVES, COPY, RESTORE, GO_BACK, PREV, NEXT, TOPIC };
typedef struct { int id,style,icon; float x,y,w; const char *text; bool off; } Button; // style: a large pill, or a small one
static Button b[20]; static int n,page,topic,leaf,focus,touched; static bool keys; static float shown=1; static bool closing; static const char *error; static float slide; static int slide_dir; static Options *opt; static s64 copied; static int told; // copied: time of the backup; told: 1 it was just made, 2 it failed
static int pages(void){ int k=1; while(k<GUIDE_PAGES&&guide[topic].page[k].head)k++; return k; }
static bool small(const Button *q){ return q->style>=S_PINK_S; }
static void add(int id,int style,int icon,float x,float y,float w,const char *text){ b[n++]=(Button){id,style,icon,x,y,w,text,false}; }
static void pair(float y,int id,const char *t1,const char *t2,bool second,bool off){ // a setting: the chosen side is coloured
    for(int i=0;i<2;i++){ add(id+i,(i==second)&&!off?S_PINK_S:S_CREAM_S,-1,i?222:130,y,i?90:90,i?t2:t1); b[n-1].off=off; } }
static void build(void){
    n=0; if(page!=PAGE_FIRST&&page!=PAGE_PAUSE&&page!=PAGE_ERROR)add(BACK,S_PLUM_S,I_BACK,6,4,46,NULL);
    switch(page){
    case PAGE_PAUSE: add(CONTINUE,S_PINK,I_PLAY,12,56,296,"Continue"); add(HOWTO,S_BLUE,I_HELP,12,106,144,"How to play"); add(SETTINGS,S_PLUM,I_GEAR,164,106,144,"Settings");
        add(SAVES,S_BLUE,I_AGAIN,12,156,144,"Save data"); add(EXIT,S_PLUM,I_DOOR,164,156,144,"Save & exit"); break;
    case PAGE_SETTINGS: { bool toy=opt->mode==MODE_ORIGINAL;
        pair(54,ENGLISH,"English","Japanese",opt->mode!=MODE_ENGLISH,toy||!opt->has_english); pair(91,MODE_3DS,"3DS","Real toy",toy,false);
        pair(128,LARGE,"Large","Small",opt->small,false); pair(165,DRINK,"Drink","Black",opt->black,false); pair(202,SMOOTH,"On","Off",!opt->smooth,opt->small); break; }
    case PAGE_SAVES: add(COPY,S_PINK,-1,30,98,260,"Back up now"); add(RESTORE,S_BLUE,-1,30,144,260,"Restore the backup"); b[n-1].off=!copied; add(OVER,S_CREAM,-1,30,190,260,"Start over"); break;
    case PAGE_RESTORE: add(GO_BACK,S_PINK,-1,30,160,260,"Restore"); break;
    case PAGE_START: case PAGE_FIRST: { bool three=page==PAGE_FIRST&&copied&&storage_dump_has_game(); int y=three?110:130,step=three?41:50;
        add(NEW,S_PINK,-1,30,y,260,"New game"); if(storage_dump_has_game())add(DUMP,S_BLUE,-1,30,y+=step,260,"The game in my dump"); if(page==PAGE_FIRST&&copied)add(GO_BACK,S_PLUM,-1,30,y+step,260,"My backup"); break; }
    case PAGE_ERROR: add(EXIT,S_PINK,-1,90,192,140,"Exit"); break;
    case PAGE_GUIDE: for(int i=0;i<8;i++)add(TOPIC+i,S_CREAM,guide[i].icon,i&1?164:12,52+i/2*46,144,guide[i].name); break;
    case PAGE_TOPIC: if(leaf)add(PREV,S_BLUE_S,I_BACK,12,204,64,NULL); if(leaf<pages()-1)add(NEXT,S_PINK_S,I_NEXT,244,204,64,NULL); break;
    }
    if(focus>=n)focus=n-1;
}
static void go(int to,int dir){ page=to; slide=1; slide_dir=dir; touched=-1; build(); focus=page==PAGE_PAUSE||page==PAGE_FIRST?0:page==PAGE_TOPIC?n-1:1; if(focus>=n)focus=0; }
static bool hit(const Button *q,int x,int y){ int h=small(q)?PILL_S:PILL_L; return x>=q->x-3&&x<q->x+q->w+3&&y>=q->y-3&&y<q->y+h+8; }
static void steer(int dx,int dy){ // to the nearest button in that direction
    if(!keys){ keys=true; audio_clip(CLIP_MOVE); return; } const Button *f=&b[focus]; float fx=f->x+f->w/2,fy=f->y,best=1e9f; int to=-1;
    for(int i=0;i<n;i++){ float x=b[i].x+b[i].w/2-fx,y=b[i].y-fy,along=x*dx+y*dy,across=fabsf(x*dy)+fabsf(y*dx); if(i==focus||b[i].off||along<8)continue; if(dx&&across>20)continue; float d=along+across*.6f; if(d<best){ best=d; to=i; } }
    if(to>=0){ focus=to; audio_clip(CLIP_MOVE); } }
static const char *title(void){ static char t[40]; switch(page){ case PAGE_ERROR: snprintf(t,sizeof t,"%.*s",(int)strcspn(error,"\n"),error); return t; case PAGE_PAUSE: return "Paused"; case PAGE_SETTINGS: return "Settings"; case PAGE_START: return "Start over"; case PAGE_SAVES: return "Save data"; case PAGE_RESTORE: return "Restore"; case PAGE_FIRST: return "Welcome!"; case PAGE_GUIDE: return "How to play"; } return guide[topic].name; }
static void pic(int p,float x,float y){ if(p>=DARK_ART)ui_art(p-DARK_ART,x,y,true); else if(p>=ART)ui_art(p-ART,x,y,false); else ui_sprite(p,x-20,y-20); } // around this point
static const char *when(void){ static char t[40]; static const char mon[]="JanFebMarAprMayJunJulAugSepOctNovDec"; time_t s=copied; struct tm *q=gmtime(&s); snprintf(t,sizeof t,"%d %.3s %d, %02d:%02d",q->tm_mday,mon+q->tm_mon*3,q->tm_year+1900,q->tm_hour,q->tm_min); return t; }
static void lines(const char *const *s,int k,float x,float y){ for(int i=0;i<k&&s[i];i++)ui_text(F_BODY,s[i],x,y+i*19,A_CENTER,INK); }
float menu_shift(void){ float away=1-shown; return floorf(240*(closing?away*away:away*away*away)+.5f); }
void menu_draw(void){
    C2D_DrawRectangle(0,-10,0,320,10,C2D_Color32(60,20,50,0),C2D_Color32(60,20,50,0),C2D_Color32(60,20,50,90),C2D_Color32(60,20,50,90)); // shadow, seen while it slides
    ui_menu_back(); ui_text(F_TITLE,title(),160,29,A_CENTER,ON_PINK);
    float dx=slide*slide*slide_dir*40;
    if(page==PAGE_PAUSE)ui_text(F_BODY,"B or START: back to the game",160,223,A_CENTER,ROSE);
    if(page==PAGE_SETTINGS){ static const char *const l[]={"Language","Play like","Picture","Background","Smooth"}; for(int i=0;i<5;i++)ui_text(F_BODY,l[i],14+dx,74+i*37,A_LEFT,INK); }
    if(page==PAGE_START){ static const char *const s[]={"Which game would you like to start?","Your current game is kept on the SD","card, as save_old and suspend_old."}; lines(s,3,160+dx,72); }
    if(page==PAGE_SAVES){ char t[64]; snprintf(t,sizeof t,copied?"Last backup: %s":"There is no backup yet.",when()); const char *s[]={told==1?"Your game is backed up!":told==2?"That did not work. Is the SD card full?":"Keep a copy of your game.",t}; lines(s,2,160+dx,72); }
    if(page==PAGE_RESTORE){ char t[64]; snprintf(t,sizeof t,"%s?",when()); const char *s[]={"Go back to your backup of",t,"Your current game is kept on the SD","card, as save_old and suspend_old."}; lines(s,4,160+dx,76); }
    if(page==PAGE_FIRST){ static const char *const s[]={"Start a new game, or go on with the","one saved on the toy your dump was","made from."},*const r[]={"Start a new game, or go on with the","backup on your SD card."}; bool d=storage_dump_has_game(); lines(d?s:r,d?3:2,160+dx,d&&copied?66:72); }
    if(page==PAGE_ERROR){ ui_card(8,50,304,132); char l[64]; const char *s=error+strcspn(error,"\n"); int k=0; for(const char *q=s;*q;q++)k+=*q=='\n';
        for(float y=121-(k-1)*11;*s;y+=22){ s++; size_t w=strcspn(s,"\n"); snprintf(l,sizeof l,"%.*s",(int)w,s); s+=w; ui_text(F_BODY,l,160,y,A_CENTER,strncmp(l,"SD:",3)?INK:ROSE); } }
    if(page==PAGE_TOPIC){ const GuidePage *g=&guide[topic].page[leaf]; ui_card(8+dx,50,304,150); pic(guide[topic].icon,37+dx,74); ui_text(F_TITLE,g->head,66+dx,84,A_LEFT,ROSE); bool row=g->spot->x&&!g->line[3]; for(int i=0;i<5&&g->line[i];i++)ui_text(F_BODY,g->line[i],22+dx,row?106+i*18:113+i*19,A_LEFT,INK);
        for(const Spot *s=g->spot;s->x;s++){ if(s->text)ui_text(F_BODY,s->text,s->x+dx,s->y,s->pic?A_CENTER:A_LEFT,INK); else if(s->pic==I_NEXT)ui_icon(I_NEXT,s->x-16+dx,s->y-15,ROSE); else pic(s->pic,s->x+dx,s->y); }
        for(int k=pages(),i=0;k>1&&i<k;i++)ui_sprite(i==leaf?S_DOT_ON:S_DOT,160-k*8+i*16+2,213); }
    for(int i=0;i<n;i++){ Button *q=&b[i]; bool sm=small(q),down=touched==i; float x=q->x+(q->id==BACK?0:dx),y=q->y+(down?2:0),h=sm?PILL_S:PILL_L; int kind=q->style-(sm?PILL_SMALL:0);
        ui_pill(q->style,x,y,q->w); if(keys&&i==focus)ui_pill(S_FOCUS+(sm?PILL_SMALL:0),x-4,y-4,q->w+8);
        u32 col=q->off?FAINT:kind==S_PINK?ON_PINK:kind==S_BLUE?ON_BLUE:kind==S_PLUM?ON_PLUM:INK; bool big=q->icon>=G_PAD; float ty=y+h/2+7.5f;
        if(!q->text)ui_icon(q->icon,x+q->w/2-16,y+h/2-15,col);
        else if(q->icon<0)ui_text(F_BODY,q->text,x+q->w/2,ty,A_CENTER,col);
        else if(q->id==CONTINUE){ ui_icon(q->icon,x+77,y+4,col); ui_text(F_TITLE,q->text,x+q->w/2+14,y+29,A_CENTER,col); }
        else { if(big)pic(q->icon,x+23,y+19); else ui_icon(q->icon,x+6,y+4,col); ui_text(F_BODY,q->text,x+(big?47:38),ty,A_LEFT,col); } }
}
static int act(int id,void (*apply)(void)){ // returns 0 to stay, or 1 + the player's choice
    switch(id){
    case CONTINUE: return 1+MENU_CONTINUE; case EXIT: return 1+MENU_EXIT; case NEW: return 1+MENU_NEW; case DUMP: return 1+MENU_DUMP;
    case HOWTO: go(PAGE_GUIDE,1); return 0; case SETTINGS: go(PAGE_SETTINGS,1); return 0; case OVER: go(PAGE_START,1); return 0;
    case SAVES: told=0; go(PAGE_SAVES,1); return 0; case RESTORE: go(PAGE_RESTORE,1); return 0; case GO_BACK: return 1+MENU_RESTORE;
    case COPY: told=storage_copy_make()?1:2; copied=storage_copy_time(); build(); return 0;
    case BACK: if(page==PAGE_TOPIC){ int t=topic; go(PAGE_GUIDE,-1); focus=t+1; } else if(page==PAGE_START||page==PAGE_RESTORE){ told=0; go(PAGE_SAVES,-1); } else go(PAGE_PAUSE,-1); return 0;
    case PREV: leaf--; go(PAGE_TOPIC,-1); if(leaf)focus=1; return 0; case NEXT: leaf++; go(PAGE_TOPIC,1); return 0;
    case ENGLISH: opt->mode=MODE_ENGLISH; break; case JAPANESE: opt->mode=MODE_JAPANESE; break;
    case MODE_3DS: if(opt->mode!=MODE_ORIGINAL)return 0; opt->mode=opt->has_english?MODE_ENGLISH:MODE_JAPANESE; break; case MODE_TOY: opt->mode=MODE_ORIGINAL; break;
    case LARGE: case SMALL: opt->small=id==SMALL; break; case DRINK: case BLACK: opt->black=id==BLACK; break; case SMOOTH: case SHARP: opt->smooth=id==SMOOTH; break;
    default: if(id>=TOPIC){ topic=id-TOPIC; leaf=0; go(PAGE_TOPIC,1); } return 0; }
    apply(); build(); return 0; }
static int leave(int choice,int clip){ // slide out, then hand over the choice
    audio_clip(clip); shown=1-sqrtf((1-shown)*(1-shown)*(1-shown)); closing=true; u64 last=svcGetSystemTick(); if(page==PAGE_ERROR||choice==MENU_EXIT)return choice;
    while(aptMainLoop()&&shown>0){ u64 now=svcGetSystemTick(); shown-=(float)(now-last)/SYSCLOCK_ARM11*SLIDE; last=now; if(shown<0)shown=0; hidScanInput(); screen_draw(page==PAGE_FIRST?UI_WELCOME:UI_MENU,NULL,true); }
    return choice; }
int menu_run(int first,Options *o,void (*apply)(void)){
    closing=false; shown=first==PAGE_FIRST||first==PAGE_ERROR; if(!shown)audio_clip(CLIP_OK); opt=o; keys=false; copied=storage_copy_time(); go(first,1); slide=0; u64 last=svcGetSystemTick(); hidScanInput(); // the press that opened the menu does nothing in it
    while(aptMainLoop()){
        u64 now=svcGetSystemTick(); slide-=(float)(now-last)/SYSCLOCK_ARM11*6; if(slide<0)slide=0; shown+=(float)(now-last)/SYSCLOCK_ARM11*SLIDE; if(shown>1)shown=1; last=now;
        hidScanInput(); u32 d=hidKeysDown(),h=hidKeysHeld(),u=hidKeysUp(); int id=0; if(shown<.5f)d=h=u=0; static touchPosition t; build();
        if(d&KEY_TOUCH){ hidTouchRead(&t); keys=false; touched=-1; for(int i=0;i<n;i++)if(!b[i].off&&hit(&b[i],t.px,t.py))touched=i; }
        else if(h&KEY_TOUCH){ hidTouchRead(&t); if(touched>=0&&!hit(&b[touched],t.px,t.py))touched=-1; }
        else if((u&KEY_TOUCH)&&touched>=0){ id=b[touched].id; focus=touched; touched=-1; }
        if(page==PAGE_ERROR&&(d&(KEY_START|KEY_A|KEY_B)))return MENU_EXIT;
        if(d&KEY_START&&page!=PAGE_FIRST)return leave(MENU_CONTINUE,CLIP_BACK);
        if(d&KEY_SELECT&&apply){ o->small=!o->small; apply(); audio_clip(CLIP_OK); }
        if(page==PAGE_TOPIC&&(d&(KEY_LEFT|KEY_L))&&leaf)id=PREV; else if(page==PAGE_TOPIC&&(d&(KEY_RIGHT|KEY_R))&&leaf<pages()-1)id=NEXT;
        else if(d&KEY_LEFT)steer(-1,0); else if(d&KEY_RIGHT)steer(1,0); else if(d&KEY_UP)steer(0,-1); else if(d&KEY_DOWN)steer(0,1);
        if(d&KEY_A){ if(!keys&&page!=PAGE_TOPIC)keys=true; else if(!b[focus].off)id=b[focus].id; if(!id)audio_clip(CLIP_MOVE); }
        if(d&KEY_B){ if(page==PAGE_PAUSE)return leave(MENU_CONTINUE,CLIP_BACK); if(page!=PAGE_FIRST)id=BACK; }
        if(id){ int r=act(id,apply); if(r)return leave(r-1,CLIP_OK); audio_clip(id==BACK?CLIP_BACK:id==PREV||id==NEXT?CLIP_MOVE:CLIP_OK); }
        screen_draw(page==PAGE_FIRST||page==PAGE_ERROR?UI_WELCOME:UI_MENU,NULL,true); // before the first game there is no picture yet
    }
    return MENU_EXIT;
}
void menu_error(const char *text){ error=text; menu_run(PAGE_ERROR,NULL,NULL); }
