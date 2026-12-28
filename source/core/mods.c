// SPDX-License-Identifier: GPL-2.0-or-later
// Optional "3DS mode": small changes to the original program, made only in the copy of the dump held in memory.
// Every patch checks the word it replaces, so a different dump revision simply runs unmodified.
#include "gpl.h"
#define NEW_BIRTHDAY_X 0x14
#define NEW_RESET_X    0x44
#define NEW_ICON_Y     0x44
#define OFF_SCREEN_Y   0xb0
static const struct { u32 addr; u16 was, now; } patch[]={
    // first-start screens: a list of pages {date, time, birthday, end} becomes {birthday, end}
    {0x3f410,3,5},{0x3f411,4,0xffff},
    // settings menu: after the last icon go back to icon 4 (birthday) instead of 0 (volume)
    {0x10735,0x9440,0x9444},
    // settings icons, y of volume, brightness, date and time; then x,y of birthday and reset
    {0x3f44f,0x2c,OFF_SCREEN_Y},{0x3f451,0x2c,OFF_SCREEN_Y},{0x3f453,0x2c,OFF_SCREEN_Y},{0x3f455,0x60,OFF_SCREEN_Y},
    {0x3f456,0x2c,NEW_BIRTHDAY_X},{0x3f457,0x60,NEW_ICON_Y},{0x3f458,0x54,NEW_RESET_X},{0x3f459,0x60,NEW_ICON_Y},
};
enum { N_PATCH=sizeof patch/sizeof *patch };
bool g_mods;
bool mods_enable(bool on){
    u16 *w=g_rom-GPL_ROM_BASE;
    for(int i=0;i<N_PATCH;i++) if(w[patch[i].addr]!=patch[i].was&&w[patch[i].addr]!=patch[i].now)return g_mods=false;
    for(int i=0;i<N_PATCH;i++) w[patch[i].addr]=on?patch[i].now:patch[i].was;
    return g_mods=on;
}
// English: every word in the game is a picture, so the patch is a list of changed words made by tools/english/english.py:
// "PTEN", u32 runs, u32 hash of the words replaced, then {u32 offset, u16 count, words}. Turning it on swaps the words with the
// dump's, so the same list turns it off again.
static u8 *en; static size_t en_size; static bool en_on;
static u32 en_u32(size_t at){ return en[at]|en[at+1]<<8|(u32)en[at+2]<<16|(u32)en[at+3]<<24; }
static bool en_walk(bool swap){
    u32 h=2166136261u,runs=en_u32(4); size_t p=12;
    while(runs--){
        if(p+6>en_size)return false; u32 at=en_u32(p),n=en[p+4]|en[p+5]<<8; p+=6;
        if(at+n>GPL_ROM_WORDS||p+n*2>en_size||(at<SAVE_OFFSET/2+SAVE_SIZE/2&&at+n>SAVE_OFFSET/2))return false;
        for(u32 i=0;i<n;i++,p+=2){ u16 *w=g_rom+at+i,o=*w; if(swap){ *w=en[p]|en[p+1]<<8; en[p]=o; en[p+1]=o>>8; } else h=(h^o)*16777619u; }
    }
    return p==en_size&&(swap||h==en_u32(8));
}
bool english_load(u8 *patch,size_t n){
    en=NULL; en_on=false; if(n<12||patch[0]!='P'||patch[1]!='T'||patch[2]!='E'||patch[3]!='N')return false;
    en=patch; en_size=n; if(!en_walk(false))en=NULL; return en!=NULL;
}
bool english_set(bool on){ if(en&&on!=en_on){ en_walk(true); en_on=on; } return en_on; }
// The game's variables: a scene object whose address is at 1180, and a copy of the saved settings at 1124.
#define SCENE_STORY    0x01   // the opening story is scenes 1 to 3; the original ignores every button until the title
#define SCENE_STORY_END 0x03
#define SCENE_TITLE    0x04
#define SCENE_SETUP    0x09
#define SCENE_SETTINGS 0x26
#define SCENE_HOME     0x0a
#define IDLE     0x0003   // 128ths of a second since the last button; the toy switches off at 50 s. Its own story scenes clear it too
#define VOLUME   0x1124   // 0 off, 1-3
#define SCENE_TANK     0x11   // choosing what swims on the home screen
#define HOME_CLOCK   0x216  // word in the home screen's data: 1 while the big clock is shown; Back switches it
#define SAVE_DRINK    9   // word in the save: colour of the drink on the home screen
#define SAVE_BIRTHDAY 5   // word in the save in flash: day of the year, 0 until the first start is finished
#define SAVE_PENDING  0x45 // word in the save: 1 = the last setup page continues with scene 5 instead of the home screen
#define CLOCK_LO 0x130b   // seconds since midnight, 32 bits
#define CLOCK_HI 0x130c
#define CLOCK_DAY 0x130d  // 1-366, counted as in a leap year
static u32 scene(void){ u32 o=M.ram[0x1180]|(u32)M.ram[0x1181]<<16; return o&&o+8<=GPL_RAM_WORDS?o:0; }
static bool new_game(void){ u16 b=g_rom[SAVE_OFFSET/2+SAVE_BIRTHDAY]; return !b||b==0xffff; }
int mods_intro(void){
    u32 o=scene(); if(!g_mods||M.cpu.halted||!o||!new_game())return 0;
    u16 id=M.ram[o+5]; return id>=SCENE_STORY&&id<=SCENE_STORY_END?1:id==SCENE_TITLE?2:0;
}
// OK is also the toy's power switch: held for about two seconds it switches off. Let go of it after one.
u32 mods_buttons(u32 b){ static int held; held=(b&BTN_PB3)?held+1:0; return g_mods&&held>TICK_HZ?b&~BTN_PB3:b; }
void mods_tick(void){
    static u32 before; u32 now=M.buttons&(BTN_PB3|BTN_PB4|BTN_PB5|BTN_PB6),pressed=now&~before; before=now;
    if(!g_mods||M.cpu.halted)return;
    u16 *r=M.ram; u32 o=scene(); if(!o)return;
    r[IDLE]=0;                                                             // never fall asleep
    u32 d=r[o+2]|(u32)r[o+3]<<16; if(!d||d+0x20>GPL_RAM_WORDS)return;
    if(pressed&&mods_intro()==1&&r[o+4]==0xffff)r[o+4]=SCENE_TITLE;        // skip the story: ask for the title as the story's last scene does
    if(r[o+5]==SCENE_SETTINGS&&r[d+3]<4)r[d+3]=4;                          // start on the birthday icon
    const u16 *save=g_rom+SAVE_OFFSET/2;
    if(r[o+5]==SCENE_SETUP&&!new_game()&&r[d]==1){ r[d+0x1f]=save[SAVE_PENDING]==1?5:SCENE_HOME; r[d]=3; } // nothing left to ask: leave as the last page does
    // the volume screen is gone, so a save with the sound off or low would stay that way: use the toy's default
    if(r[o+5]==SCENE_HOME&&r[VOLUME]<2){ r[VOLUME]=2; bus_write(0x7b81,0x4b); }
}
// Sets the game's clock if it is off by two seconds or more. Day is 1-366 with 29 February as day 60.
void mods_clock(int day,u32 sec){
    if(!g_mods||M.cpu.halted||M.cpu.in_irq||M.cpu.in_fiq)return;
    s64 is=(s64)M.ram[CLOCK_DAY]*86400+(M.ram[CLOCK_LO]|(u32)M.ram[CLOCK_HI]<<16),want=(s64)day*86400+sec,e=want-is;
    if(e>-2&&e<2)return;
    M.ram[CLOCK_DAY]=day; M.ram[CLOCK_LO]=sec; M.ram[CLOCK_HI]=sec>>16;
}
static bool big_clock(u32 o){ u32 d=M.ram[o+2]|(u32)M.ram[o+3]<<16; return M.ram[o+5]==SCENE_HOME&&!(d&&d+HOME_CLOCK<GPL_RAM_WORDS&&!M.ram[d+HOME_CLOCK]); }
// The game's date and time, for when it does not show them. False while the home screen shows its big clock,
// while the toy is off, and while the original's first-start pages have yet to ask for them.
bool mods_time(int *month,int *day,u32 *sec){
    static const u8 len[12]={31,29,31,30,31,30,31,31,30,31,30,31}; u32 o=scene(); int d=M.ram[CLOCK_DAY],m=0;
    if(!o||M.cpu.halted||big_clock(o)||(!g_mods&&new_game())||d<1||d>366)return false;
    while(d>len[m])d-=len[m++];
    *month=m+1; *day=d; *sec=M.ram[CLOCK_LO]|(u32)M.ram[CLOCK_HI]<<16; return *sec<86400;
}
int mods_drink(void){ if(!g_rom)return 5; u16 d=g_rom[SAVE_OFFSET/2+SAVE_DRINK]; return d<6?d:0; }
bool mods_liquid(int *x,int *level){ // it is background 0: scrolled sideways while stirred, and up as it swells
    u32 o=scene(); if(!o||M.cpu.halted)return false; int s=M.ram[o+5]; if(s!=SCENE_HOME&&s!=SCENE_TANK)return false;
    int y=(int)M.io[0x11]-0x94; if(y<-8||y>24)return false; *x=M.io[0x10]&63; *level=y; return true; }
