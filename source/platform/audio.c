// SPDX-License-Identifier: GPL-2.0-or-later
// NDSP output. The SPU core produces 35156.25 Hz stereo; the DSP resamples it.
#include "platform.h"
#include <string.h>
#define NBUF 6
#define BUFLEN 1280          // one 32 Hz tick is 1098.6 frames
#define PREFILL 2
static ndspWaveBuf wb[NBUF]; static s16 *mem; static bool ok; static int cur; static u32 under; static bool started;
bool audio_init(void) {
    if (R_FAILED(ndspInit())) return false;   // needs sdmc:/3ds/dspfirm.cdc on real hardware
    mem=linearAlloc(NBUF*BUFLEN*4); if(!mem){ ndspExit(); return false; }
    memset(mem,0,NBUF*BUFLEN*4); memset(wb,0,sizeof wb);
    ndspSetOutputMode(NDSP_OUTPUT_STEREO); ndspChnReset(0); ndspChnSetFormat(0,NDSP_FORMAT_STEREO_PCM16);
    ndspChnSetRate(0,35156.25f); ndspChnSetInterp(0,NDSP_INTERP_LINEAR);
    float mix[12]={0}; mix[0]=mix[1]=1.f; ndspChnSetMix(0,mix);
    for(int i=0;i<NBUF;i++){ wb[i].data_vaddr=mem+i*BUFLEN*2; wb[i].status=NDSP_WBUF_DONE; }
    return ok=true;
}
static void queue(size_t n){ DSP_FlushDataCache(wb[cur].data_vaddr,n*4); wb[cur].nsamples=n; ndspChnWaveBufAdd(0,&wb[cur]); cur=(cur+1)%NBUF; }
static bool is_free(int i){ return wb[i].status==NDSP_WBUF_DONE||wb[i].status==NDSP_WBUF_FREE; }
void audio_push(void) {
    static s16 junk[256];
    if (!ok) { while(spu_read(junk,128)); return; }
    int busy=0; for(int i=0;i<NBUF;i++) busy+=!is_free(i);
    if (!busy) { if(started)under++; started=true;
        for(int i=0;i<PREFILL;i++){ memset((void*)wb[cur].data_vaddr,0,1098*4); queue(1098); } }
    while (spu_avail()) { if(!is_free(cur)){ while(spu_read(junk,128)); return; }
        size_t n=spu_read((s16*)wb[cur].data_vaddr,BUFLEN); queue(n); }
}
void audio_pause(bool on){ if(ok){ ndspChnSetPaused(0,on); if(on){ ndspChnWaveBufClear(0); for(int i=0;i<NBUF;i++)wb[i].status=NDSP_WBUF_DONE; started=false; } } }
u32 audio_underruns(void){ return under; }
void audio_exit(void){ if(ok){ ndspChnWaveBufClear(0); ndspExit(); linearFree(mem); ok=false; } }
