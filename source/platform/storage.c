// SPDX-License-Identifier: GPL-2.0-or-later
// ROM discovery, the emulated flash save sectors, and suspend/resume. The ROM file is opened read-only.
#include "platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
static bool try_rom(const char *path, u16 *buf) {
    struct stat st; if(stat(path,&st)||st.st_size!=GPL_ROM_BYTES)return false;
    FILE *f=fopen(path,"rb"); if(!f)return false;
    bool ok=fread(buf,1,GPL_ROM_BYTES,f)==GPL_ROM_BYTES; fclose(f);
    return ok&&!memcmp(buf,"GP-SPIF-HEADER",14)&&buf[SAVE_OFFSET/2]==0x2a2e; // "*.Tapi" save signature
}
u16 *storage_load_rom(char *err,size_t n) {
    mkdir("sdmc:/3ds",0777); mkdir(DATA_DIR,0777);
    u16 *buf=malloc(GPL_ROM_BYTES); if(!buf){ snprintf(err,n,"Not enough memory\nThe game needs 8 MB of memory.\nClose other software, then start\nPunitapi 3DS again."); return NULL; }
    if(try_rom("romfs:/punitapi.ic2",buf))return buf;
    DIR *d=opendir(DATA_DIR); struct dirent *e;
    while(d&&(e=readdir(d))){ char p[512]; snprintf(p,sizeof p,DATA_DIR"/%s",e->d_name); if(try_rom(p,buf)){ closedir(d); return buf; } }
    if(d)closedir(d); free(buf);
    snprintf(err,n,"Game data not found\nCopy your 8 MB dump of the toy\nto this folder on the SD card:\n" "SD:/3ds/punitapi/\n" "Any file name will do. Then start\nPunitapi 3DS again."); return NULL;
}
static bool put(const char *name,const void *a,size_t an,const void *b,size_t bn) {
    char p[128],t[136]; snprintf(p,sizeof p,DATA_DIR"/%s",name); snprintf(t,sizeof t,"%s.tmp",p);
    FILE *f=fopen(t,"wb"); if(!f)return false; bool ok=fwrite(a,1,an,f)==an&&(!bn||fwrite(b,1,bn,f)==bn); ok&=!fclose(f);
    if(!ok){ remove(t); return false; } remove(p); return !rename(t,p);
}
static FILE *get(const char *name){ // fall back to the .tmp if power was lost between remove and rename
    char p[128]; snprintf(p,sizeof p,DATA_DIR"/%s",name); FILE *f=fopen(p,"rb"); if(!f){ strcat(p,".tmp"); f=fopen(p,"rb"); } return f; }
static u8 *save(void){ return (u8*)g_rom+SAVE_OFFSET; }
static u8 dump_save[SAVE_SIZE]; // the save area as it is in the dump, before save.bin replaces it
static bool there(const char *name){ FILE *f=get(name); if(f)fclose(f); return f!=NULL; }
bool storage_has_save(void){ return there("save.bin")||there("suspend.bin"); }
bool storage_dump_has_game(void){ u16 day; memcpy(&day,dump_save+10,2); return day&&day!=0xffff; } // the birthday, set at the first start
void storage_new(bool from_dump){ if(from_dump)memcpy(save(),dump_save,SAVE_SIZE); else memset(save(),0xff,SAVE_SIZE); put("save.bin",save(),SAVE_SIZE,NULL,0); }
bool storage_backup(void) {
    static const char *const kind[2]={"save","suspend"}; char to[2][128];
    for(int n=1;n<1000;n++){ bool used=false; struct stat st;
        for(int i=0;i<2;i++){ snprintf(to[i],sizeof to[i],DATA_DIR"/%s_old%d.bin",kind[i],n); used|=!stat(to[i],&st); }
        if(used)continue;
        return !rename(DATA_DIR"/save.bin",to[0])&&!rename(DATA_DIR"/suspend.bin",to[1]); }
    return false;
}
typedef struct { char magic[8]; s64 when; u8 save[SAVE_SIZE]; } Copy; // the player's backup: this, then the machine's state
static Copy copy;
static bool copy_read(void){ FILE *f=get("backup.bin"); if(!f)return false; bool ok=fread(&copy,1,sizeof copy,f)==sizeof copy&&!memcmp(copy.magic,"PUNICOPY",8)&&copy.when>0; fclose(f); return ok; }
s64 storage_copy_time(void){ return copy_read()?copy.when:0; }
bool storage_copy_make(void){
    memcpy(copy.magic,"PUNICOPY",8); copy.when=time(NULL); memcpy(copy.save,save(),SAVE_SIZE); bool had=there("backup.bin");
    if(had){ remove(DATA_DIR"/backup_old.bin"); if(rename(DATA_DIR"/backup.bin",DATA_DIR"/backup_old.bin"))return false; }
    if(put("backup.bin",&copy,sizeof copy,&M,gpl_state_size()))return true;
    if(had)rename(DATA_DIR"/backup_old.bin",DATA_DIR"/backup.bin"); return false; }
int storage_copy_restore(void){
    if(!copy_read())return 0; size_t n=gpl_state_size(); void *p=malloc(n); FILE *f=get("backup.bin"); if(!p||!f){ free(p); if(f)fclose(f); return 0; }
    fseek(f,sizeof copy,SEEK_SET); bool whole=fread(p,1,n,f)==n&&fgetc(f)==EOF; fclose(f); // read everything before the current game is touched
    if(storage_has_save()){ storage_suspend(); if(!storage_backup()){ free(p); return 0; } }
    memcpy(save(),copy.save,SAVE_SIZE); whole=whole&&gpl_state_load(p,n); free(p);
    if(!whole){ put("save.bin",save(),SAVE_SIZE,NULL,0); return 1; }
    s64 dt=(s64)time(NULL)-copy.when; if(dt>0&&dt<(s64)86400*3660)gpl_rtc_catchup((u32)dt);
    storage_suspend(); return 2; }
int storage_get_mode(void){ return there("original.txt")?MODE_ORIGINAL:there("japanese.txt")?MODE_JAPANESE:MODE_ENGLISH; }
static void flag(const char *name,const char *text,bool on){ char p[128]; if(on){ put(name,text,strlen(text),NULL,0); return; } snprintf(p,sizeof p,DATA_DIR"/%s",name); remove(p); }
void storage_set_mode(int mode){
    flag("original.txt","While this file exists, the game runs exactly like the original toy.\n",mode==MODE_ORIGINAL);
    flag("japanese.txt","While this file exists, 3DS mode keeps the original Japanese.\n",mode==MODE_JAPANESE); }
void storage_get_display(bool *small,bool *black,bool *smooth){ *small=there("small.txt"); *black=there("black.txt"); *smooth=!there("sharp.txt"); }
void storage_set_display(bool small,bool black,bool smooth){ flag("small.txt","While this file exists, the game's picture is small.\n",small); flag("black.txt","While this file exists, the background is black.\n",black);
    flag("sharp.txt","While this file exists, the game's picture is not smoothed.\n",!smooth); }
bool storage_load_english(void){
    FILE *f=fopen("romfs:/english.bin","rb"); if(!f)return false; fseek(f,0,SEEK_END); long n=ftell(f); rewind(f);
    u8 *p=n>0?malloc(n):NULL; bool ok=p&&fread(p,1,n,f)==(size_t)n&&english_load(p,n); fclose(f); if(!ok)free(p); return ok; }
bool storage_load(void) {
    memcpy(dump_save,save(),SAVE_SIZE);
    static u8 tmp[SAVE_SIZE]; FILE *f=get("save.bin");
    if(f){ if(fread(tmp,1,SAVE_SIZE,f)==SAVE_SIZE)memcpy(save(),tmp,SAVE_SIZE); fclose(f); }
    f=get("suspend.bin"); if(!f)return false;
    s64 when=0; size_t n=gpl_state_size(); void *p=malloc(n); bool ok=p&&fread(&when,8,1,f)==1&&fread(p,1,n,f)==n&&gpl_state_load(p,n);
    fclose(f); free(p);
    if(ok){ s64 dt=(s64)time(NULL)-when; if(dt>0&&dt<(s64)86400*3660)gpl_rtc_catchup((u32)dt); }
    return ok;
}
// The firmware erases and programs two sectors in a burst; write once it has been quiet for a second.
void storage_flash_poll(void) { static int quiet; if(g_flash_dirty){ g_flash_dirty=false; quiet=TICK_HZ; } else if(quiet&&!--quiet)put("save.bin",save(),SAVE_SIZE,NULL,0); }
void storage_suspend(void) { s64 now=time(NULL); put("save.bin",save(),SAVE_SIZE,NULL,0); put("suspend.bin",&now,8,&M,gpl_state_size()); }
