// Native Snd9 startup and platform speaker-pan allocation.
// ARTIST 0x82B7D338, 0x82B7D3C0 and 0x82B85D18.
#include "types.hpp"
#include "SDKs/EATech/include/snd/sndsys.h"
#include "SDKs/EATech/include/snd/sndmix.h"
#include "SDKs/EATech/include/snd/sndhal.h"
#include "SDKs/EATech/include/snd/snd_panning_x360.h"
#include "rw/audio/core/PlugIn.h"
#include <cstring>
using rw::audio::core::System;
// Native worker callback, owned by the independent Snd9 voice lane.
extern "C" void SNDVOICEI_free(s32 channel);
// The initial seeds: the audio MAP's writable .data array SNDIrandseedorig (SNDSYSI_init adds the configured seed to each).
u32 SNDIrandseedorig[6] = {0xf22d0e56u, 0x883126e9u, 0xc624dd2fu, 0x0702c49cu, 0x9e353f7du, 0x6fdf3b64u};
extern "C" s32 SNDPLATFORM_init()
{
    System::GetInstance()->Lock();
    // ARTIST 0x82B7D374 / 0x82B7D38C: the byte count is formed from the signed `lha` of voicestotal for the
    // allocation and again for the memset (a call in between), not held in a variable.
    snddrv.voice=static_cast<SNDDRVVOICE*>(
        System::GetInstance()->Alloc(sndgs.voicestotal*sizeof(SNDDRVVOICE),"Platform voices",16,0));
    std::memset(snddrv.voice,0,sndgs.voicestotal*sizeof(SNDDRVVOICE));
    System::GetInstance()->Unlock();
    return 0;
}
extern "C" s32 SNDPLATFORM_restore()
{
    System::GetInstance()->Lock();
    System::GetInstance()->Free(snddrv.voice,0);
    System::GetInstance()->Unlock();
    return 0;
}
extern "C" s32 SNDSYSI_init()
{
    using namespace Snd9;
    if (sndgs.installed) return 0;
    if (!sndgs.voicestotal)
    {
        const s32 result=SNDSYS_getopts(&sndgs.sso);
        if (result<0) return result;
        SNDSYS_setopts(&sndgs.sso);
    }
    for (s32 i=0;i<6;++i) SNDIrandseed[i]=SNDIrandseedorig[i]+sndgs.sso.set.randomseed;
    sndgs.installed=1;
    System::GetInstance()->Lock();
    SNDSYSI_chanpubinit();
    // ARTIST 0x82B85DB4 / 0x82B85DD4 forms the byte count from the `lhz` of maxbanks twice (allocation, memset).
    sndgs.banklist=static_cast<BANKLIST*>(System::GetInstance()->Alloc(sndgs.sso.set.maxbanks*sizeof(BANKLIST),"Bank List Array",16,0));
    std::memset(sndgs.banklist,0,sndgs.sso.set.maxbanks*sizeof(BANKLIST));
    System::GetInstance()->Unlock();
    sndgs.audiotick=0; gMasterVol=1.0f;
    sndgs.numuserdataclients=0; sndgs.numserverclients100hz=0; sndgs.numserverclients=0;
    const s32 status=SNDPLATFORM_init();
    if (status<0) { SNDPLATFORM_restore(); sndgs.installed=0; return status; }
    MIXCONFIG params;
    // ARTIST 0x82B85E34..0x82B85E58 stores the block in this order: outputinterleaved, inputchannels, outputchannels,
    // outputrate, chanovercallback.
    params.outputinterleaved=0;
    params.inputchannels=sndgs.sso.set.voicesmaincpu;
    params.outputchannels=static_cast<u8>(sndgs.sso.set.outputchannels+sndgs.sso.set.outputlfe);
    params.outputrate=48000;
    params.chanovercallback=&SNDVOICEI_free;
    MIX_create(&params);
    gTotalOutputChannels=static_cast<u8>(sndgs.sso.set.outputchannels+sndgs.sso.set.outputlfe);
    SNDI_spkrconfig();
    SNDI_precalcaztospkrvol();
    return 0;
}

// ARTIST 0x82B7E4F8. The original does not clear freed pointers/callbacks.
extern "C" s32 SNDSYS_restore()
{
    using namespace Snd9;
    if (sndgs.installed != 1) return -14;
    if (sndgs.aemsrestore) sndgs.aemsrestore();
    if (sndgs.aemsstreamrestore) sndgs.aemsstreamrestore();
    if (sndgs.streamrestore) sndgs.streamrestore();
    SNDI_freespkrtable();
    if (sndgs.bankremove) sndgs.bankremove(-1);
    MIX_destroy();
    SNDPLATFORM_restore();
    System::GetInstance()->Lock();
    System::GetInstance()->Free(sndgs.chan,0);
    System::GetInstance()->Free(sndgs.banklist,0);
    System::GetInstance()->Unlock();
    sndgs.installed=0;
    return 0;
}
