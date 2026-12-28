// SPDX-License-Identifier: GPL-2.0-or-later
// GeneralPlus GPL951xx runtime: public interface and machine state.
// Hardware behaviour derived from MAME (see docs/CREDITS.md) and from the firmware itself.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;

#define STATE_VERSION  1
#define TICK_HZ        32              // game logic rate; gpl_run_frame() advances one tick
#define GPL_CLOCK      48000000u
#define GPL_RAM_WORDS  0x2800
#define GPL_ROM_BYTES  0x800000
#define GPL_ROM_WORDS  (GPL_ROM_BYTES/2)
#define GPL_ROM_BASE   0x9000          // CPU word address of flash offset 0
#define GPL_ENTRY      0x90fe          // from the flash header
#define SAVE_OFFSET    0x6e000         // two mirrored 4 KiB save sectors
#define SAVE_SIZE      0x2000
#define LCD_W 128
#define LCD_H 160
#define SPU_RATE_X4    140625          // output rate = 35156.25 Hz
#define SPU_CHANNELS   32
#define NEVER          UINT64_MAX

// Button lines, as wired to Port B (bits 1-2 active high, 3-6 active low)
enum { BTN_PB1=1<<1, BTN_PB2=1<<2, BTN_PB3=1<<3, BTN_PB4=1<<4, BTN_PB5=1<<5, BTN_PB6=1<<6 };

enum { EV_VBLANK, EV_VBLANK_END, EV_TBA, EV_TBB, EV_TBC, EV_RTC, EV_TMR0, EV_TMR7=EV_TMR0+7, EV_SPU, EV_COUNT };

typedef struct {
    u32 r[16];                 // r[6] keeps DS+flags only; CS lives in pc
    u32 pc;                    // 22-bit linear program counter
    u32 sb, aq, fra, bnk, ine, pri, fir_move;
    u32 irq_en, fiq_en, in_irq, in_fiq;
    u32 bank2[4];
    u32 divq_bit, divq_dividend, divq_divisor, divq_a;
    u32 lines;                 // pending lines: bit0 FIQ, bit1..8 IRQ0..7
    s32 icount;
    u32 halted;
} Cpu;

typedef struct { u32 addr, loop; s32 prev, cur; s32 h0, h1; u32 frac; u16 header; u8 remaining, shift; u32 env_addr; s32 env_frame, ramp_frame; } Voice;

typedef struct {
    u32 magic, version;
    Cpu cpu;
    u64 now, ev[EV_COUNT];
    u16 ram[GPL_RAM_WORDS];
    u16 io[0x1000];            // 0x7000-0x7fff raw register file
    u16 sprram[0x800];
    u16 palram[0x400];
    u16 vstat, vien;
    u8  rtc[256]; u64 rtc_base;
    u8  fl_cmd, fl_wel, fl_sr; u32 fl_addr, fl_pos;
    u8  rxf[512]; u32 rx_n, rx_p; u16 rx_latch;
    u16 dma_latched;
    Voice v[SPU_CHANNELS];
    u32 beat_base; u64 spu_time;
    u32 buttons, rng;
    u32 frame;
} Machine;
extern Machine M;
extern u16 *g_rom;             // GPL_ROM_WORDS words, little endian
extern u16 g_lcd[LCD_W*LCD_H]; // RGBA5551, one word per pixel
extern bool g_flash_dirty;     // set when the game erases/programs flash
extern bool g_render;          // clear to skip drawing a frame
extern bool g_hold;            // set by pad.c for a tick or two: keep the last picture, the game's variables are not fit to be seen
extern u16 (*g_mic)(void);     // optional microphone source (0x8000 = silence)
extern int g_trace;
extern bool g_slow_cpu;        // use the plain reference interpreter
extern bool g_idle_skip;       // idle-loop fast-forward (bit-exact, on by default)

void gpl_reset(u16 *rom);
void gpl_run_frame(void);      // run to the next vertical blank
void gpl_set_buttons(u32 pressed);
void gpl_rtc_catchup(u32 seconds);
// player controls, see pad.c
enum { DIR_LEFT=1, DIR_RIGHT=2, DIR_UP=4, DIR_DOWN=8 };
typedef struct { u32 buttons, dpad, stick; int tilt; } Pad; // buttons: BTN_ mask; dpad, stick: DIR_ masks; tilt: straw left -1, right 1
u32 pad_tick(const Pad *p);   // call once per game tick; returns what to pass to gpl_set_buttons()
int pad_straw(void);          // where the straw is now: -1, 0 or 1
// optional 3DS mode, see mods.c
extern bool g_mods;
bool mods_enable(bool on);     // patches or restores the program in memory; false if off or the dump is another revision
bool english_load(u8 *patch, size_t n); // the English pictures (data/english.bin); kept and written to, not copied. False if they are for another dump
bool english_set(bool on);     // puts them in the copy of the dump in memory, or takes them out again; returns what is shown now
void mods_tick(void);          // call after every gpl_run_frame()
u32  mods_buttons(u32 b);     // filters the player's buttons: holding OK does not switch the toy off
int  mods_intro(void);        // new game: 1 during the opening story (any button skips it), 2 on the title, else 0
void mods_clock(int day, u32 sec);
bool mods_time(int *month, int *day, u32 *sec); // false while the game shows its own clock, or has none
int  mods_drink(void);        // colour of the drink on the home screen, 0-5
bool mods_liquid(int *x, int *level); // how far that drink has moved sideways and risen, while the game shows it
size_t gpl_state_size(void);
bool gpl_state_load(const void *p, size_t n);
size_t spu_read(s16 *stereo, size_t frames); // drain mixed audio
// smooth.c: call smooth_begin with a new picture. It returns the row to split the work at, 0 if nothing changed. Then smooth_rows(0,0,split,..)
// and smooth_rows(1,split,LCD_H/2,..), in any order or at once, write the 192x240 result to a 256x256 RGB565 texture.
extern bool g_smooth_light; // cheaper and a little less smooth, for an Old 3DS; pass all after changing it
int smooth_begin(const u16 *pic, bool all); // all: also what has not changed
void smooth_rows(int half, int from, int to, u16 *tex);
// art.c: sprites of the game, for the guide. ART_FIND to ART_GEAR are the castle's own menu icons, ART_CARD the cards of the six small games.
enum { ART_FIND, ART_SWAP, ART_BEAR, ART_CART, ART_MIX, ART_BOOK, ART_GEAR, ART_CARD, ART_GIRL=ART_CARD+6, ART_STALL, ART_BOOTH, ART_BIG,
    ART_TAPI=ART_BIG, ART_HAPPY, ART_SAD, ART_SHOCK, ART_CAT, ART_RABBIT, ART_PANDA, ART_BERRY, ART_BIRTHDAY, ART_MOON, ART_RAINBOW, ART_DEVIL, ART_SANTA, ART_STAR, ART_PEARL,
    ART_D_RABBIT, ART_D_PANDA, ART_D_BIRD, ART_D_MELON, ART_D_PINE, ART_D_BERRY, ART_MILK, ART_CANDY, ART_COOKIE, ART_MATCHA, ART_CHOCO, ART_HONEY, ART_COUNT };
#define ART_SIZE 64
typedef struct { u8 x,y,w,h; } Box;
bool art_decode(int id, u16 *px, Box *box); // 64x64 RGB5551 pixels, clear where the sprite is, and the part that is used
size_t spu_avail(void);
#define TOY_VOLUME 0x4b        // the sound unit's master volume at the toy's default setting
enum { CLIP_MOVE, CLIP_OK, CLIP_BACK, CLIP_COUNT }; // the three sounds every menu of the game uses
size_t spu_clip(int clip, s16 *mono, size_t max, int *rate); // decodes one from the dump, as loud as the game plays it; 0 if it is not there

// internal
void cpu_run(void);
void cpu_reset_idle(void);
void cpu_slice_start(void);
u16  io_read(u32 a);
void io_write(u32 a, u16 v);
void video_render(void);
void spu_sync(void);
void spu_write(u32 a, u16 v);
u16  spu_readreg(u32 a);
void spu_reset(void);
void set_line(int bit, bool on);
void gpl_log(const char *fmt, ...);
static inline u16 rom_word(u32 w){ return g_rom[w & (GPL_ROM_WORDS-1)]; }
static inline u16 bus_read(u32 a){
    if (a < GPL_RAM_WORDS) return M.ram[a];
    // Register 7810 banks 0x200000-0x3fffff, but the firmware stores (address>>21) there while keeping the
    // window address linear, so for an 8 MiB part banks 0 and 1 are both the identity mapping.
    if (a >= GPL_ROM_BASE) return rom_word(a-GPL_ROM_BASE);
    if (a >= 0x7000 && a < 0x8000) return io_read(a);
    return 0;
}
static inline void bus_write(u32 a, u16 v){
    if (a < GPL_RAM_WORDS) M.ram[a]=v;
    else if (a >= 0x7000 && a < 0x8000) io_write(a,v);
}
// optional time source; when set, time spent drawing and mixing is summed for the SELFTEST build
extern u64 (*g_clock)(void); extern u64 g_t_video, g_t_sound;

