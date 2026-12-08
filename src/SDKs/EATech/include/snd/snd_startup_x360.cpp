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
namespace Snd9 {
    u32 gauRandomSeeds[6];             // 0x832776E8
    f32 gfSystemScale = 1.0f;          // 0x82F883CC
}
extern "C" s32 SNDPLATFORM_init()
{
    System::GetInstance()->Lock();
    const u32 bytes=24u*static_cast<u32>(static_cast<u16>(sndgs.voicestotal));
    Snd9::Hal::gpChannelPan=static_cast<Snd9::Hal::SpeakerVol*>(
        System::GetInstance()->Alloc(bytes,"Platform voices",16,0));
    std::memset(Snd9::Hal::gpChannelPan,0,bytes);
    System::GetInstance()->Unlock();
    return 0;
}
extern "C" s32 SNDPLATFORM_restore()
{
    System::GetInstance()->Lock();
    System::GetInstance()->Free(Snd9::Hal::gpChannelPan,0);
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
    static const u32 kInitialSeeds[6]={0xf22d0e56u,0x883126e9u,0xc624dd2fu,
                                       0x0702c49cu,0x9e353f7du,0x6fdf3b64u};
    for (s32 i=0;i<6;++i) gauRandomSeeds[i]=kInitialSeeds[i]+sndgs.sso.set.randomseed;
    sndgs.installed=1;
    System::GetInstance()->Lock();
    SNDSYSI_chanpubinit();
    const u32 bankBytes=static_cast<u32>(sndgs.sso.set.maxbanks)*8u;
    sndgs.banklist=static_cast<BANKLIST*>(System::GetInstance()->Alloc(bankBytes,"Bank List Array",16,0));
    std::memset(sndgs.banklist,0,bankBytes);
    System::GetInstance()->Unlock();
    sndgs.audiotick=0; gfSystemScale=1.0f;
    sndgs.numuserdataclients=0; sndgs.numserverclients100hz=0; sndgs.numserverclients=0;
    const s32 status=SNDPLATFORM_init();
    if (status<0) { SNDPLATFORM_restore(); sndgs.installed=0; return status; }
    Mix::CreateParams params;
    params.miSampleRate=48000;
    params.mpVoiceFree=&SNDVOICEI_free;
    params.mucVoiceCount=sndgs.sso.set.voicesmaincpu;
    params.mucOutputCount=static_cast<u8>(sndgs.sso.set.outputchannels+sndgs.sso.set.outputlfe);
    params.mucFlags=0;
    MIX_create(&params);
    Hal::gucNumSpeakers=static_cast<u8>(sndgs.sso.set.outputchannels+sndgs.sso.set.outputlfe);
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
