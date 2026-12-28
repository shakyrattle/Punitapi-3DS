// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "ui.h"
typedef struct { int mode; bool has_english, small, black, smooth; } Options;
enum { MENU_CONTINUE, MENU_EXIT, MENU_NEW, MENU_DUMP, MENU_RESTORE };       // what the player chose
enum { PAGE_PAUSE, PAGE_SETTINGS, PAGE_START, PAGE_FIRST, PAGE_GUIDE, PAGE_TOPIC, PAGE_ERROR, PAGE_SAVES, PAGE_RESTORE }; // PAGE_FIRST: the very first start
// Shows the menu until the player leaves it. apply() is called after every change of a setting.
int menu_run(int page, Options *o, void (*apply)(void));
void menu_error(const char *text);                            // why the game cannot start, until the player leaves: a title, then lines
float menu_shift(void);                                       // how far below its place the menu is, while it slides in or out
void menu_draw(void);                                         // the bottom screen's part, called by screen_draw
