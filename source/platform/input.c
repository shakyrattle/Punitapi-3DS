// SPDX-License-Identifier: GPL-2.0-or-later
// Reads the 3DS controls and the touch screen's drawing of the toy. What they do in the game is decided in core/pad.c.
#include "platform.h"
#include <math.h>
#include <stdlib.h>
#define STICK_ON  70   // of about 155
#define STICK_OFF 45
static u32 held, latched, hold_ticks[12], visual; static bool l_layout, l_pause, l_guide, l_perf, l_any; // bits 3-6: buttons, 8-11: directions
static u32 stick; static int tilt, tilt_latch;
static struct { bool straw, moved, push, corner; int x0,y0,age; float lean; } pen;
static float lean; // drawn position of the straw, -1 to 1

static u32 read_stick(void) { // the longer axis wins, and it stays on until clearly let go
    circlePosition c; hidCircleRead(&c); int ax=abs(c.dx), ay=abs(c.dy), lim=stick?STICK_OFF:STICK_ON;
    if (ax<lim && ay<lim) return 0;
    return ax>=ay ? (c.dx<0?DIR_LEFT:DIR_RIGHT) : (c.dy<0?DIR_DOWN:DIR_UP);
}
static u32 read_touch(u32 h, u32 d) { // same places as in screen.c
    if (!(h&KEY_TOUCH)) { bool tap=pen.straw&&!pen.moved&&!pen.push; pen.straw=false; pen.push=pen.corner=false; pen.lean=0; return tap?BTN_PB4:0; }
    touchPosition t; hidTouchRead(&t);
    if (d&KEY_TOUCH && t.py<38 && (t.px<96||t.px>264)) { pen.corner=true; if(t.px<96)l_pause=true; else l_guide=true; }
    if (pen.corner) return 0;
    if (d&KEY_TOUCH) { pen.straw=t.py<TOY_BUTTONS_Y; pen.moved=pen.push=false; pen.x0=t.px; pen.y0=t.py; pen.age=0; pen.lean=0; }
    if (!pen.straw) return t.py<TOY_BUTTONS_Y ? 0 : t.px<120 ? BTN_PB5 : t.px<200 ? BTN_PB3 : BTN_PB6;
    int dx=t.px-pen.x0, dy=t.py-pen.y0; pen.age++;
    if (abs(dx)>10) pen.moved=true;
    if (pen.moved) { pen.push=false; float l=(t.px-160)/70.f; pen.lean=l<-1?-1:l>1?1:l; }
    else if (dy>16 || pen.age>18) pen.push=true;                  // pulled down, or held still
    return pen.push?BTN_PB4:0;
}
void input_scan(void) {
    hidScanInput(); u32 h=hidKeysHeld(), d=hidKeysDown();
    static const struct { u32 key, bit; } map[]={ {KEY_A,BTN_PB3},{KEY_B,BTN_PB6},{KEY_X|KEY_Y,BTN_PB4},
        {KEY_DLEFT,DIR_LEFT<<8},{KEY_DRIGHT,DIR_RIGHT<<8},{KEY_DUP,DIR_UP<<8},{KEY_DDOWN,DIR_DOWN<<8} };
    held=0; for(unsigned i=0;i<sizeof map/sizeof *map;i++) if(h&map[i].key) held|=map[i].bit;
    stick=read_stick(); held|=read_touch(h,d); latched|=held;
    float at=pen.lean, lim=tilt?.35f:.5f;
    tilt = h&(KEY_L|KEY_ZL) ? -1 : h&(KEY_R|KEY_ZR) ? 1 : at<-lim ? -1 : at>lim ? 1 : 0; if(tilt)tilt_latch=tilt;
    if(d&KEY_SELECT)l_layout=true; if(d&KEY_START)l_pause=true;
    if((h&KEY_L)&&(h&KEY_R)&&(d&KEY_SELECT)){ l_layout=false; l_perf=true; }
    if(d&~(KEY_SELECT|KEY_START))l_any=true;
    float want=pen.straw&&pen.moved?pen.lean:pad_straw(); lean+=(want-lean)*.45f;
}
void input_tick(Input *o) {
    // a tap shorter than a tick still lasts two ticks, which the firmware's debounce needs
    u32 b=held; for(int i=3;i<12;i++){ if(latched>>i&1)hold_ticks[i]=2; if(hold_ticks[i]){ b|=1u<<i; hold_ticks[i]--; } } latched=0;
    o->pad=(Pad){ b&0x7e, b>>8&15, stick, tilt?tilt:tilt_latch }; tilt_latch=0;
    visual=b; o->layout=l_layout; o->pause=l_pause; o->guide=l_guide; o->perf=l_perf; o->any=l_any||held||stick;
    l_layout=l_pause=l_guide=l_perf=l_any=false;
}
float input_straw(void){ return lean; }
u32 input_visual(void){ return visual; }
