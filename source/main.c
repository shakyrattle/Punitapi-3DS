// SPDX-License-Identifier: GPL-2.0-or-later
// Punitapi-chan for Nintendo 3DS: runs the toy's original program on a GPL951xx runtime.
#include "platform/menu.h"
#include <stdio.h>
#include <time.h>
#ifndef PERF_ON
#define PERF_ON 0
#endif
#define POWER_TICKS 64   // the toy switches on after a hold of 41-48 ticks: hold for 55, then release
// Hands the console's date and time to the game, which wants the day counted as in a leap year (29 February is day 60).
static void sync_clock(void){
    static time_t last; time_t t=time(NULL); if(t==last)return; last=t; struct tm *l=gmtime(&t); // the console's clock is local time
    static const u16 before[12]={0,31,60,91,121,152,182,213,244,274,305,335};
    if(l)mods_clock(before[l->tm_mon]+l->tm_mday,l->tm_hour*3600+l->tm_min*60+(l->tm_sec>59?59:l->tm_sec));
}
static Options opt; static int power; // power: ticks left of holding the toy's Power button
static void apply(void){ // after every change in the settings
    static int mode=-1; if(opt.mode!=mode){ if(mode>=0)storage_set_mode(opt.mode); mode=opt.mode; mods_enable(mode!=MODE_ORIGINAL); english_set(g_mods&&mode==MODE_ENGLISH); if(g_mods&&M.cpu.halted)power=POWER_TICKS; }
    static bool small,black; if(opt.small!=small||opt.black!=black){ small=opt.small; black=opt.black; storage_set_display(small,black); } screen_layout(small,black); }
// Batteries inserted: the firmware initialises and sleeps, then expects a long press on Power. Returns how long to hold it.
static int cold_boot(void){ g_render=false; for(int i=0;i<TICK_HZ*3&&!M.cpu.halted;i++){ gpl_set_buttons(0); gpl_run_frame(); audio_push(); } g_render=true; return POWER_TICKS; }
static double ms(u64 t){ return (double)t*1000.0/SYSCLOCK_ARM11; }
static void log_perf(const Perf *p){ FILE *f=fopen(DATA_DIR"/perf.txt","a"); if(!f)return;
    fprintf(f,"%s tick_avg_ms=%.2f tick_max_ms=%.2f video_ms=%.2f sound_ms=%.2f gpu_ms=%.2f dropped=%lu underruns=%lu\n",p->is_new?"new3ds":"old3ds",p->cpu_ms,p->cpu_max,p->video_ms,p->sound_ms,p->gpu_ms,(unsigned long)p->dropped,(unsigned long)p->underruns); fclose(f); }
#ifdef SELFTEST
// Replays a session recorded with "host -rec replay.bin", timing every tick. The final hash must equal the host's.
static u64 hsh=14695981039346656037ull;
static void mixh(const void *p,size_t n){ const u8 *b=p; u64 h=hsh; while(n--)h=(h^*b++)*1099511628211ull; hsh=h; }
static void selftest(u16 *rom){
    static u8 in[32768]; static s16 a[4096]; FILE *f=fopen(DATA_DIR"/replay.bin","rb"); size_t n=f?fread(in,1,sizeof in,f):0,g; if(f)fclose(f);
    f=fopen(DATA_DIR"/selftest.txt","w"); if(!f)return; gpl_reset(rom); g_clock=svcGetSystemTick; double sum=0,all=0; float mx=0; u32 over=0;
    for(size_t i=0;i<n&&aptMainLoop();i++){
        gpl_set_buttons(in[i]); u64 t=svcGetSystemTick(); gpl_run_frame(); float m=ms(svcGetSystemTick()-t); sum+=m; all+=m; if(m>mx)mx=m; over+=m>1000.f/TICK_HZ;
        mixh(g_lcd,sizeof g_lcd); mixh(&M.ram[0x130e],16); while((g=spu_read(a,2048)))mixh(a,g*4);
        if(i%64==63){ fprintf(f,"%u avg %.1f max %.1f video %.1f sound %.1f over %lu\n",(unsigned)i+1,sum/64,mx,ms(g_t_video)/64,ms(g_t_sound)/64,(unsigned long)over); sum=0; mx=0; g_t_video=g_t_sound=0; screen_upload(); screen_draw(UI_PLAY,NULL,NULL,false); if(i%512==511)fflush(f); }
    }
    fprintf(f,"done ticks %u mean %.2f over-budget %lu hash %016llx\n",(unsigned)n,all/n,(unsigned long)over,hsh); fclose(f);
}
#endif
int main(void) {
    osSetSpeedupEnable(true); romfsInit(); screen_init();
    Perf perf={0}; APT_CheckNew3DS(&perf.is_new); char err[256]="";
    u16 *rom=storage_load_rom(err,sizeof err);
    if(!rom){ while(aptMainLoop()){ hidScanInput(); if(hidKeysDown()&KEY_START)break; screen_draw(UI_ERROR,err,NULL,true); } screen_exit(); romfsExit(); return 0; }
#ifdef SELFTEST
    selftest(rom); screen_exit(); romfsExit(); return 0;
#endif
    audio_init();
    gpl_reset(rom); bool first=!storage_has_save(),resumed=storage_load();
    for(int i=0;i<LCD_W*LCD_H;i++)g_lcd[i]=1; // opaque black until the first picture
    screen_upload();
    opt.mode=storage_get_mode(); opt.has_english=storage_load_english(); opt.perf=PERF_ON; storage_get_display(&opt.small,&opt.black); if(opt.mode==MODE_ENGLISH&&!opt.has_english)opt.mode=MODE_JAPANESE; apply(); power=0;
    if(first&&!resumed){ int c=storage_dump_has_game()?menu_run(PAGE_FIRST,&opt,apply):MENU_NEW; if(c==MENU_EXIT){ audio_exit(); screen_exit(); romfsExit(); return 0; } storage_new(c==MENU_DUMP); }
    if(!resumed)power=cold_boot(); else if(M.cpu.halted&&g_mods)power=POWER_TICKS; // saved while asleep: wake up by itself
    const u64 tick=SYSCLOCK_ARM11/TICK_HZ; u64 last=svcGetSystemTick(),acc=0; int ask=-1; bool quit=false; double sum=0; u32 cnt=0; float mx=0;
    while(aptMainLoop()&&!quit) {
        u64 now=svcGetSystemTick(),dt=now-last; last=now; input_scan();
        if(dt>SYSCLOCK_ARM11/2){ gpl_rtc_catchup((u32)(dt/SYSCLOCK_ARM11)); dt=tick; } // HOME menu or sleep mode
        if(ask>=0){
            time_t at=time(NULL); audio_pause(true); int c=menu_run(ask,&opt,apply); ask=-1; gpl_rtc_catchup((u32)(time(NULL)-at));
            if(c==MENU_EXIT)quit=true;
            else if(c!=MENU_CONTINUE){ storage_suspend(); if(storage_backup()){ storage_new(c==MENU_DUMP); gpl_reset(rom); audio_pause(false); power=cold_boot(); } }
            audio_pause(false); acc=0; last=svcGetSystemTick(); continue;
        }
        g_clock=opt.perf?svcGetSystemTick:NULL; acc+=dt; bool drawn=false;
        for(int n=0;acc>=tick;n++) {
            if(n==3){ perf.dropped+=(u32)(acc/tick); acc%=tick; break; }     // hopelessly late: slow down rather than spiral
            acc-=tick; Input in; input_tick(&in);
            if(in.pause||in.guide){ ask=in.guide?PAGE_GUIDE:PAGE_PAUSE; break; }
            if(in.layout){ opt.small=!opt.small; apply(); } if(in.perf)opt.perf=!opt.perf;
            if(M.cpu.halted&&!power&&in.any)power=POWER_TICKS;              // wake: hold Power as long as the toy needs
            u32 b=mods_buttons(pad_tick(&in.pad)); if(power){ power--; b=power>8?BTN_PB3:0; }
            g_render=acc<tick; u64 t0=svcGetSystemTick(); gpl_set_buttons(b); gpl_run_frame(); mods_tick(); sync_clock();
            float m=ms(svcGetSystemTick()-t0); sum+=m; cnt++; if(m>mx)mx=m; drawn|=g_render; g_render=true;
            audio_push(); storage_flash_poll();
        }
        if(cnt>=TICK_HZ){ perf.cpu_ms=sum/cnt; perf.cpu_max=mx; perf.video_ms=ms(g_t_video)/cnt; perf.sound_ms=ms(g_t_sound)/cnt; g_t_video=g_t_sound=0; perf.gpu_ms=C3D_GetDrawingTime(); perf.underruns=audio_underruns(); sum=0; cnt=0; mx=0; if(opt.perf)log_perf(&perf); }
        // The game runs at 32 Hz, the display at 60: draw once per tick, and only wait for the display when ahead.
        // Waiting after every picture would round a 28 ms tick up to 33 ms and fall behind.
        if(drawn){ screen_upload(); int intro=mods_intro();
            screen_draw(M.cpu.halted?UI_ASLEEP:UI_PLAY,M.cpu.halted?"Asleep: press any button":intro==1?"Press any button to skip":intro==2?"Press A or touch OK":NULL,opt.perf?&perf:NULL,false); }
        else gspWaitForVBlank();
    }
    storage_suspend(); audio_exit(); screen_exit(); romfsExit(); return 0;
}
