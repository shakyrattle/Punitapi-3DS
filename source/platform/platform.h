// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <3ds.h>
#include <citro2d.h>
#include "../core/gpl.h"
#define DATA_DIR "sdmc:/3ds/punitapi"

#define TOY_BUTTONS_Y 170               // touch screen: the toy's three buttons are below this line, the straw above
typedef struct { Pad pad; bool any; bool layout; bool pause; bool guide; } Input;
enum { UI_PLAY, UI_ASLEEP, UI_MENU, UI_WELCOME };

void input_scan(void);                 // call once per displayed frame
void input_tick(Input *out);           // call once per game tick
float input_straw(void);               // where to draw the straw, -1 left to 1 right
u32  input_visual(void);               // buttons to highlight
bool audio_init(void);
void audio_push(void);                 // drain the SPU into the DSP queue
void audio_pause(bool on);
void audio_load_clips(void);            // the game's menu sounds, once the dump is in memory
void audio_clip(int clip);             // plays one (CLIP_ in gpl.h), also while the game is paused
void audio_exit(void);
void screen_init(void);
bool screen_ready(void);               // the pictures and fonts were found
void screen_upload(void);
void screen_layout(bool small, bool black, bool smooth); // size of the picture; black or the drink behind it; smoothed edges
void screen_draw(int ui, const char *msg, bool wait);  // wait: sync to the display refresh
void screen_exit(void);
u16 *storage_load_rom(char *err, size_t n); // NULL: err is a title and lines for menu_error()
bool storage_load(void);               // battery save + suspended state; false = cold boot
bool storage_has_save(void);           // a game was started on this SD card before
bool storage_dump_has_game(void);      // the dump contains its previous owner's progress
void storage_new(bool from_dump);      // blank save, or the one in the dump
bool storage_backup(void);             // set the current save aside as save_oldN.bin and suspend_oldN.bin
s64  storage_copy_time(void);           // when the player's backup was made, in seconds since 1970; 0 without one
bool storage_copy_make(void);          // backup.bin: the save and the exact moment; the one before becomes backup_old.bin
int  storage_copy_restore(void);       // go back to it, setting the current game aside first. 0 failed, 1 only the save fits this version, 2 all
enum { MODE_ENGLISH, MODE_JAPANESE, MODE_ORIGINAL }; // 3DS mode in either language, or like the original toy
int  storage_get_mode(void);
void storage_set_mode(int mode);
void storage_get_display(bool *small, bool *black, bool *smooth);
void storage_set_display(bool small, bool black, bool smooth);
bool storage_load_english(void);       // hands the English pictures in the program to english_load()
void storage_flash_poll(void);
void storage_suspend(void);
