#include "SDKs/EATech/include/snd/sndsys.h"

#include "SDKs/EATech/include/snd/sndhal.h"
#include "SDKs/EATech/include/snd/sndmix.h"
#include "rw/audio/core/PlugIn.h"
#include <cstddef>
#include <cstring>

using rw::audio::core::System;
using namespace Snd9;

namespace Snd9
{
    f32 gVariableTimerPeriod;
}

// The library's global state: one structure (sndtypes.h), the audio MAP's public `sndgs`. Its prevset member is the
// saved copy of the output options (ARTIST 0x83277854).
SNDGLOBALSTATE sndgs;

static s32 giOptionsStatus;               // ARTIST 0x83277CB4
static s32 giOptionsInitialized;          // ARTIST 0x83277CB8

// ARTIST 0x82B74668 / 0x82B74678: the critical section of the audio System (Lock / Unlock through System::spInstance,
// 0x83271928), which the AEMS instance callbacks take around their work (SNDAEMSI_CreateModuleInstance 0x82B71408).
void SNDSYS_entercritical()
{
    System::GetInstance()->Lock();
}

void SNDSYS_leavecritical()
{
    System::GetInstance()->Unlock();
}

// ARTIST 0x82B74780.
extern "C" s32 SNDSYS_getopts(SNDSYSOPTS* apOptions)
{
    if (!giOptionsInitialized)
    {
        sndgs.sso.cap.voicesmaincpumax = 0xFF;
        giOptionsStatus = 0;
        sndgs.sso.set.maxbanks = 16;
        sndgs.sso.set.maxstreams = 16;
        sndgs.sso.set.stealequalpriorityvoices = 1;
        sndgs.sso.set.voicesmaincpu = 32;
        sndgs.sso.set.resamplequality = 25;
        sndgs.sso.set.outputchannels = 5;
        sndgs.sso.set.outputlfe = 1;
        giOptionsInitialized = 1;
        sndgs.prevset = sndgs.sso.set;
    }
    *apOptions = sndgs.sso;
    return giOptionsStatus;
}

// ARTIST 0x82B7D2E0.
extern "C" s32 SNDPLATFORM_outputset()
{
    const u8 lucMode = sndgs.sso.set.resamplequality;
    sndmix.resamplequality = lucMode;
    if (sndgs.installed)
    {
        sndgs.sso.set = sndgs.prevset;
        sndgs.sso.set.resamplequality = lucMode;
    }
    return 0;
}

// ARTIST 0x82B7E410.
extern "C" s32 SNDSYS_setopts(SNDSYSOPTS* apOptions)
{
    sndgs.sso.set = apOptions->set;
    sndgs.sso.vec = apOptions->vec;
    if (sndgs.sso.set.maxstreams > 32)
        sndgs.sso.set.maxstreams = 32;
    if (sndgs.sso.set.voicesmaincpu > sndgs.sso.cap.voicesmaincpumax)
        sndgs.sso.set.voicesmaincpu = sndgs.sso.cap.voicesmaincpumax;
    sndgs.voicestotal = sndgs.sso.set.voicesmaincpu;
    // ARTIST 0x82B7E494..0x82B7E4A4 clamps the short to 255 after the store (extsh, cmpwi 0xFF, li 0xFF, sth); the XDK
    // does not fold it away.
    if (sndgs.voicestotal > 255)
        sndgs.voicestotal = 255;

    SNDPLATFORM_outputset();
    gVariableTimerPeriod = 10.0f; // ARTIST 0x82004A20
    sndgs.prevset = sndgs.sso.set;
    return 0;
}

// ARTIST 0x82B74848. The caller holds the audio system lock.
extern "C" s32 SNDSYSI_chanpubinit()
{
    const u32 luBytes = (sizeof(CHANPUB) + sizeof(f32) * gMaxFxBuses) * sndgs.voicestotal;
    sndgs.chan = static_cast<CHANPUB*>(
        System::GetInstance()->Alloc(luBytes, "Common Voice State", 16, 0));
    std::memset(sndgs.chan, 0, luBytes);

    // One allocation holds the channel array and, after it, one FXVOLUME row of giNumOutputs entries per channel
    // (the byte count above; ARTIST 0x82B74848 points each channel's pFxVolume into the block behind the channels).
    FXVOLUME* lpGains = reinterpret_cast<FXVOLUME*>(sndgs.chan + sndgs.voicestotal);
    for (s32 i = 0; i < sndgs.voicestotal; ++i)
    {
        sndgs.chan[i].pFxVolume = lpGains;
        // ARTIST 0x82B748F4..0x82B74900 reloads sndgs.chan and the row pointer for every store of the inner loop.
        for (s32 j = 0; j < gMaxFxBuses; ++j)
            sndgs.chan[i].pFxVolume[j].fxLevel = 1.0f; // ARTIST 0x82001C98
        lpGains += gMaxFxBuses;
    }
    return 0;
}

// ARTIST 0x82B72FA8.
extern "C" s32 SNDVOICEI_get(s32 aiVoiceHandle)
{
    if (aiVoiceHandle < 0)
        return -8;

    s32 liVoice = static_cast<u8>(aiVoiceHandle);
    if (liVoice >= sndgs.voicestotal)
        return -8;

    // ARTIST 0x82B72FF4 / 0x82B72FF8: the failure arm writes -8 into the register that holds the voice index, and the
    // function returns that register.
    const CHANPUB& lrChannel = sndgs.chan[liVoice];
    if (!lrChannel.status || lrChannel.handle != aiVoiceHandle)
        liVoice = -8;
    return liVoice;
}

// ARTIST 0x82B733E0.
extern "C" s32 SNDDRV_getsamplechan(s32 aiVoice)
{
    const s32 liParent = sndgs.chan[aiVoice].masterchan;
    if (liParent != -1)
    {
        const CHANPUB& lrPrimary = sndgs.chan[liParent];
        for (s32 i = 1; i < 6; ++i)
        {
            if (lrPrimary.voices[i] == aiVoice)
                return i;
        }
    }
    return 0;
}
