// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "platform.h"
// Pictures in data/ui/sprites.t3s, in that order. The pills and focus rings come in two heights, large then small.
enum { S_STRAW, S_HEART, S_HEART_ON, S_ROUND, S_ROUND_ON, S_SIDE, S_SIDE_ON, S_PINK, S_BLUE, S_PLUM, S_CREAM, S_FOCUS,
    S_PINK_S, S_BLUE_S, S_PLUM_S, S_CREAM_S, S_FOCUS_S, S_CARD, S_DOT, S_DOT_ON,
    I_PLAY, I_BACK, I_NEXT, I_MENU, I_HELP, I_AGAIN, I_DOOR, I_GEAR, G_PAD, S_COUNT };
#define PILL_SMALL (S_PINK_S-S_PINK)
#define PILL_L 38   // heights
#define PILL_S 28
#define RGB(h) C2D_Color32((h)>>16&255,(h)>>8&255,(h)&255,255)
// Lettering is dark on light everywhere, at least 5:1 contrast on the darkest part of what is behind it
#define INK  RGB(0x4a2c1c)
#define ROSE RGB(0x8a1f4b)
#define ON_PINK RGB(0x5e0f31)
#define ON_BLUE RGB(0x123f63)
#define ON_PLUM RGB(0x35185c)
#define FAINT RGB(0x9a7f8a)
enum { F_BODY, F_TITLE };                       // Cherry Bomb One at 16 and 24 pixels
enum { A_LEFT, A_CENTER };
bool ui_init(void);
void ui_exit(void);
void ui_frame(void);                            // call once per picture, before any text
void ui_sprite(int s, float x, float y);        // top left corner
void ui_icon(int s, float x, float y, u32 col); // a white picture, in this colour
void ui_load_art(void);                         // the game's sprites, once the dump is in memory
void ui_art(int id, float x, float y, bool dark); // one of them (ART_ in gpl.h), centred on this point; dark: only its silhouette
void ui_text(int font, const char *s, float x, float baseline, int align, u32 col);
void ui_pill(int s, float x, float y, float w); // s: a large or small pill or focus ring
void ui_card(float x, float y, float w, float h);
void ui_menu_back(void);
void ui_toy(u32 buttons, const char *msg);      // the bottom screen while playing
void liquid_draw(float x0, float y0, float scale); // the drink behind the game, whose picture starts at x0,y0
