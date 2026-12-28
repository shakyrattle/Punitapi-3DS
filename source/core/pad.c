// SPDX-License-Identifier: GPL-2.0-or-later
// Turns the 3DS controls into presses on the toy's own inputs: three buttons, the straw's push switch and its two side contacts.
// The toy has one "next" button. In 3DS mode the directions work too: the cursor is put one place before the target, then the
// original program does the move itself on a normal Select press, with its own sound, checks and drawing.
#include "gpl.h"
#define OK     BTN_PB3
#define STRAW  BTN_PB4
#define SELECT BTN_PB5
#define BACK   BTN_PB6
#define SWING_TICKS 5   // shortest time between two side contacts, 6 a second: about as fast as a hand can swing the real straw (estimate)
#define REPEAT_WAIT 12
#define REPEAT      5
// Offsets in the scene's data. page 0 = the menu has one page (offset 0 is always the scene's state).
enum { V_ALL, V_SHOP, V_PANTRY, V_DRINKS, V_CHARS, V_COUNT };
typedef struct { u8 scene,state,cur,page,cols,per,valid,slide; } Menu; // slide: see page_back
static const Menu menus[]={
    {0x0c,1,0x02,0,   3,6, V_ALL},     // drink colours
    {0x13,1,0x03,0x04,4,12,V_SHOP,0x2b},    // shop
    {0x17,1,0x07,0x05,4,12,V_PANTRY,0x0a},  // ingredients for the blender
    {0x1a,1,0x01,0,   3,6, V_ALL},     // games
    {0x21,1,0x01,0,   2,3, V_ALL},     // library folders
    {0x22,1,0x01,0,   3,6, V_ALL},     // drink ranks
    {0x23,1,0x07,0x04,2,4, V_DRINKS,0x09},  // drinks
    {0x24,1,0x04,0,   6,6, V_ALL},     // character groups
    {0x24,2,0x05,0x07,2,4, V_CHARS,0x0b},   // characters
    {0x25,1,0x03,0x01,4,12,V_COUNT,0x09},   // ingredient library
};
typedef struct { u32 cur,page; int setcur,setpage; } Hop; // -1000 = leave alone
#define KEEP (-1000)
static Hop hops[2]; static int nhop,step,waited; static u32 press; static u16 oldcur,oldpage; static u8 hop_scene,hop_state;
static u32 last_dir; static int held; static u32 queued;
static int pos,since;
// The drink list in the drink set-up only rolls forward: to reach the drink before, the original would roll through all the others.
// Its state is {drink, pixels rolled, ?, five places of 11 words {drink or 6 = unknown, x, ...}}; the places are drawn from "pixels rolled"
// on every tick, so moving back means naming the new drinks first and then counting the pixels down.
#define ROLL_SIZE 32
#define ROLL_STEP 8
static u32 roll; static int roll_left,roll_to;
static u32 find_roll(void){
    const u16 *r=M.ram; for(u32 a=0;a+58<0x7000;a++){ int i=0; if(r[a]>5||r[a+1])continue; while(i<5&&r[a+4+11*i]==0x15+ROLL_SIZE*i)i++; if(i==5)return a; } return 0; }
static void roll_name(u32 d,int first){ for(int i=0;i<5;i++){ int k=(first+i)%6; M.ram[roll+3+11*i]=M.ram[d+7+k]?k:6; } M.ram[roll]=first; }
static void roll_back(u32 d,int to){ roll=find_roll(); if(!roll)return; roll_name(d,to); roll_to=to; roll_left=ROLL_SIZE; }
static void roll_tick(void){
    if(!roll_left)return; u32 o=M.ram[0x1180]; if(M.ram[o+5]!=0x0d||M.ram[roll]!=roll_to){ roll_left=0; return; }
    roll_left-=ROLL_STEP; M.ram[roll+1]=roll_left; }
// Menus with pages only turn forward too. To go back, the game is told it is one page before the target when Select is pressed. Left at
// that, it would show the wrong page sliding out, or none at all before the first. So the real page is put back while it slides out, the
// number is handed over on the tick the game counts it up, and both slides are mirrored.
enum { S_COUNT, S_STEPS, S_FROM, S_FROM_ALPHA, S_TO }; // a slide's variables; it runs twice, out to the side and in from the other
static struct { u32 page,slide,state; u16 old,to,idle; u8 on,out,scene; } back;
static void page_back(const Menu *m,u32 d,int to){ back.page=d+m->page; back.slide=d+m->slide; back.state=d; back.old=M.ram[d+m->page]; back.to=to; back.idle=M.ram[d]; back.on=1; back.out=1; back.scene=m->scene; }
static void back_tick(void){
    g_hold=false; if(!back.on)return; u16 *r=M.ram,*s=r+back.slide; if(r[r[0x1180]+5]!=back.scene){ back.on=0; return; }
    if(r[back.state]==back.idle){ g_hold=back.on==1?step<=3:nhop>0; if(back.on>1||step>3)back.on=0; return; } // over (hide the cursor's stop on the first place), or ignored
    if(back.on==1){ back.on=2; r[back.page]=back.old; g_hold=true; } // pictures are a tick behind
    if(back.out){ if(!s[S_FROM]&&s[S_TO]&&back.on==2){ s[S_TO]=-s[S_TO]; back.on=3; }
        if(back.on==3&&s[S_COUNT]==s[S_STEPS]){ r[back.page]=back.to-1; back.out=0; } }
    else if(back.on==3&&!s[S_TO]&&s[S_FROM]){ s[S_FROM]=-s[S_FROM]; back.on=4; } }
bool g_hold;
static u32 obj(void){ u32 o=M.ram[0x1180]|(u32)M.ram[0x1181]<<16; return o&&o+0x28<=GPL_RAM_WORDS?o:0; }
static u32 data(u32 o){ u32 d=M.ram[o+2]|(u32)M.ram[o+3]<<16; return d&&d+0x30<=GPL_RAM_WORDS?d:0; }
static u32 far_ptr(u32 a){ return M.ram[a]|(u32)M.ram[a+1]<<16; }
static bool filled(const Menu *m,u32 d,int page,int i){
    const u16 *r=M.ram; int n=page*m->per+i;
    switch(m->valid){
    case V_SHOP: return d+7+n<GPL_RAM_WORDS&&page<4&&r[d+7+n];
    case V_PANTRY: return bus_read(far_ptr(d+0x12)+n*2);
    case V_DRINKS: return !(bus_read(far_ptr(d+0x11)+n*2+1)&0x8000);
    case V_CHARS: return !(bus_read(far_ptr(d+0x13)+n)&0x8000);
    case V_COUNT: return page==r[d+m->page]?i<r[d+4]:page<r[d+m->page]||r[d+4]==m->per;
    }
    return i<m->per;
}
static bool valid(const Menu *m,u32 d,int page,int i){ // lists have no gaps, and another list may follow the end mark
    if(m->valid==V_ALL||m->valid==V_COUNT)return filled(m,d,page,i);
    for(int n=0;n<=page*m->per+i;n++)if(!filled(m,d,n/m->per,n%m->per))return false;
    return true;
}
static void hop(u32 cur,int setcur,u32 page,int setpage){ hops[nhop++]=(Hop){cur,page,setcur,setpage}; }
static void go(const Menu *m,u32 d,int page,int i){
    if(m->page&&page!=(s16)M.ram[d+m->page]) { if(page<(s16)M.ram[d+m->page])page_back(m,d,page); hop(d+m->cur,m->valid==V_COUNT?M.ram[d+4]-1:m->valid==V_PANTRY?M.ram[d+9]-1:m->per-1,d+m->page,page-1); } // turn the page first
    if(!nhop||i) hop(d+m->cur,i-1,0,KEEP);
}
static void menu_move(const Menu *m,u32 d,u32 dir){
    int c=(s16)M.ram[d+m->cur],p=m->page?(s16)M.ram[d+m->page]:0,n=m->per,k=m->cols; if(c<0||p<0)return;
    if(dir==DIR_RIGHT){ press=SELECT; return; }
    if(m->scene==0x24&&m->state==1&&(dir==DIR_DOWN||dir==DIR_UP)){ if(dir==DIR_DOWN)press=OK; return; } // groups are a row above the characters
    if(c>=n){ if(dir!=DIR_DOWN){ for(c=n-1;c>0&&!valid(m,d,p,c);)c--; go(m,d,p,c); } return; }            // the pantry's "done" button
    if(dir==DIR_LEFT){ if(c)go(m,d,p,c-1); else if(!m->page)go(m,d,0,n-1); else if(p)go(m,d,p-1,n-1); return; }
    if(dir==DIR_UP){ if(c>=k)go(m,d,p,c-k); else if(!m->page){ int t=(n-1)/k*k+c; go(m,d,0,t<n?t:n-1); } else if(p)go(m,d,p-1,n-k+c);
        else if(m->scene==0x24)press=BACK; return; }
    if(c+k<n){ if(valid(m,d,p,c+k)){ go(m,d,p,c+k); return; } if(!m->page){ go(m,d,0,n-1); return; } }
    else if(!m->page){ go(m,d,0,c%k); return; }
    else if(valid(m,d,p+1,c%k)){ go(m,d,p+1,c%k); return; }
    else if(valid(m,d,p+1,0)){ go(m,d,p+1,0); return; }
    if(m->valid==V_PANTRY&&M.ram[d+0x15])hop(d+m->cur,n-1,0,KEEP);
}
static void line_move(u32 at,int base,int n,u32 dir){ // a value or a row that wraps
    int c=(s16)M.ram[at]-base; if(dir==DIR_RIGHT||n<1||c<0)press=SELECT; else hop(at,base+(c+n-1)%n-1,0,KEEP); }
static void move(u32 o,u32 d,u32 dir){
    const u16 *r=M.ram; int sc=r[o+5]; bool lr=dir&(DIR_LEFT|DIR_RIGHT);
    for(unsigned i=0;i<sizeof menus/sizeof *menus;i++) if(menus[i].scene==sc&&menus[i].state==r[d]){ menu_move(&menus[i],d,dir); return; }
    switch(sc){
    case 0x0b: { // castle: three icons above, four below
        static const s8 across[7]={3,4,6,0,1,1,2}; int c=r[o+0x21]; if(c>6)return; hop(o+0x21,(lr?(dir==DIR_LEFT?(c+6)%7:(c+1)%7):across[c])-1,0,KEEP); return; }
    case 0x0d: { // drink set-up: one row each for colour, ice and sugar
        int row=r[d+2]; if(row>2)return; if(lr){ int c=(s16)r[d+4]; line_move(d+4+row,0,row?4:6,dir); if(!row&&dir==DIR_LEFT&&nhop&&c<6)roll_back(d,(c+5)%6); } else if(dir==DIR_DOWN){ if(row<2)press=OK; } else if(row)press=BACK; return; }
    case 0x14: line_move(d+4,1,r[d+5],dir==DIR_UP?DIR_RIGHT:dir==DIR_DOWN?DIR_LEFT:dir); return; // how many to buy
    case 0x1c: if(lr&&r[d+1]<2)line_move(d+2+r[d+1],0,3,dir); return;                             // cup and lid
    case 0x20: { // cards, two by two
        u32 at=d+3+(r[d+2]&1); int c=(s16)r[at]; if(r[d]!=2||c<0||c>3)return; hop(at,(lr?c^1:c^2)-1,0,KEEP); return; }
    case 0x09: case 0x26: {
        int kind=r[d+1],field=r[d+5]; if(kind<3||kind>5||field>1){ press=SELECT; return; }
        if(dir==DIR_RIGHT){ if(!field)press=OK; return; } if(dir==DIR_LEFT){ if(field)press=BACK; return; }
        static const u8 days[13]={31,31,29,31,30,31,30,31,31,30,31,30,31}; int mo=r[d+0x11]; if(mo>12)mo=0;
        line_move(d+0x11+field,kind==4?0:1,kind==4?(field?60:24):field?days[mo]:12,dir==DIR_UP?DIR_RIGHT:DIR_LEFT); return; }
    }
    press=SELECT;
}
static bool straw_scene(int s){ return s==0x0a||s==0x0e||s==0x0f||s==0x18||s==0x19||s==0x1d||s==0x1f; }
static u32 dirs(u32 now,u32 dpad){ // directions held -> buttons, in 3DS mode
    u32 o=obj(),d=o?data(o):0; if(!d){ nhop=0; press=0; step=0; return 0; }
    int sc=M.ram[o+5];
    if(sc==0x1b||sc==0x1e){ // the catching game moves with Select and OK; the dance is left, jump and right on the three buttons
        nhop=0; step=0; return (now&DIR_LEFT?SELECT:0)|(now&DIR_RIGHT?(sc==0x1b?OK:BACK):0)|(sc==0x1e&&(now&DIR_UP)?OK:0); }
    if(straw_scene(sc)){ nhop=0; step=0; queued=0; return dpad&DIR_DOWN?STRAW:0; // not on the stick, where stirring in circles would push it
        }
    u32 one=now&-now; if(one!=last_dir){ last_dir=one; held=0; if(one)queued=one; }
    else if(one&&++held>=REPEAT_WAIT&&(held-REPEAT_WAIT)%REPEAT==0)queued=one;
    if(!step){ // idle: start the next move, or the second half of one that turned a page
        bool ready=M.ram[o+4]==0xffff&&!M.ram[o+0xd];
        if(nhop){ if(sc!=hop_scene||++waited>64){ nhop=0; return 0; } if(!ready||M.ram[d]!=hop_state||waited<3)return 0; }
        else { if(!queued||!ready)return 0; u32 q=queued; queued=0; press=0; hop_scene=sc; hop_state=M.ram[d]; move(o,d,q); if(!nhop&&!press)return 0; }
        waited=0; step=1;
        if(nhop){ Hop *h=hops; press=SELECT; oldcur=M.ram[h->cur]; M.ram[h->cur]=h->setcur; if(h->setpage!=KEEP){ oldpage=M.ram[h->page]; M.ram[h->page]=h->setpage; } }
    }
    int s=step++; if(s<=2)return press;
    if(s==4){ step=0;
        if(nhop){ Hop h=hops[0]; hops[0]=hops[1]; nhop--;
            if(sc!=hop_scene)nhop=0;
            else if(M.ram[d]==hop_state&&M.ram[h.cur]==(u16)h.setcur){ M.ram[h.cur]=oldcur; if(roll_left||(hop_scene==0x0d&&roll&&M.ram[roll]==roll_to&&h.cur==d+4&&roll_to!=oldcur)){ roll_left=0; roll_name(d,oldcur); M.ram[roll+1]=0; } if(h.setpage!=KEEP)M.ram[h.page]=oldpage; nhop=0; } } } // the press was ignored: put things back
    return 0;
}
static u32 swing(int want){ // the contact closes at either end; between the ends it is open for at least a tick
    if(since<99)since++;
    if(want==pos)return pos<0?BTN_PB1:pos?BTN_PB2:0;
    if(pos||!want)pos=0; else if(since>=SWING_TICKS){ pos=want; since=0; }
    return pos<0?BTN_PB1:pos?BTN_PB2:0;
}
int pad_straw(void){ return pos; }
u32 pad_tick(const Pad *p){
    u32 b=p->buttons,o=obj(); int want=p->tilt,sc=o?M.ram[o+5]:0;
    if(!g_mods){ // the toy: Select on the D-pad, straw on the stick
        if(p->dpad&(DIR_LEFT|DIR_RIGHT))b|=SELECT; if(p->dpad&(DIR_UP|DIR_DOWN))b|=STRAW; if(!want)want=p->stick&DIR_LEFT?-1:p->stick&DIR_RIGHT?1:0; }
    else { u32 now=p->dpad|p->stick; b|=dirs(M.cpu.halted?0:now,p->dpad); if(!want&&straw_scene(sc))want=now&DIR_LEFT?-1:now&DIR_RIGHT?1:0; }
    roll_tick(); back_tick(); return b|swing(want);
}
