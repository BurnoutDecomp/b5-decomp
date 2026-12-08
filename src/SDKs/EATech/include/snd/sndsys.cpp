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

// ARTIST 0x82B73130 (the audio MAP: ?SND_attrsetdef@@YAHPAUSNDSAMPLEATTR@@@Z). The default attributes: full volume,
// centred pan, nothing else set; the four user-data slots and the six azimuth and time-stretch slots are cleared by
// two counted loops (0x82B7315C..0x82B7316C, 0x82B7317C..0x82B7319C). The sizes of the time-stretch data are left alone.
extern "C" s32 SND_attrsetdef(SNDSAMPLEATTR* apAttr)
{
    apAttr->priority = 0;
    apAttr->detune = 0;
    apAttr->vol = 127;
    apAttr->pan = 64;
    apAttr->fxlevel0 = 0;
    apAttr->platformver = 0;
    for (s32 i = 0; i < 4; ++i)
    {
        apAttr->puserdata[i] = 0;
        apAttr->userdatasize[i] = 0;
    }
    for (s32 i = 0; i < 6; ++i)
    {
        apAttr->azimuth[i] = 0;
        apAttr->ptsdata[i] = 0;
    }
    return 0;
}

// ARTIST 0x8214B360 (36 bytes; the audio MAP's Snd9::gAzimuthSpacingsLut, a const array of six rows of six bytes). Row n is
// the layout of an (n + 1)-leg sample: mono 0, stereo 315 and 45 degrees, quad, and 5.1 (left, centre, right, the two
// surrounds, LFE); the rows the library never uses hold ones.
const u8 Snd9::gAzimuthSpacingsLut[6][6] =
{
    { 0x00, 0x01, 0x01, 0x01, 0x01, 0x01 },
    { 0xE0, 0x20, 0x01, 0x01, 0x01, 0x01 },
    { 0x01, 0x01, 0x01, 0x01, 0x01, 0x01 },
    { 0xE0, 0x20, 0xA0, 0x60, 0x01, 0x01 },
    { 0x01, 0x01, 0x01, 0x01, 0x01, 0x01 },
    { 0xE0, 0x00, 0x20, 0xA0, 0x60, 0x00 }
};

// ARTIST 0x82B732C8 (the audio MAP: ?SetDefaultAzimuths@Util@Snd9@@SAXPAUCHANPUB@@@Z). The azimuth is the table byte
// shifted into the high byte (rotlwi 8, 0x82B73308, then sth, 0x82B73318). The row of the table is addressed once,
// before the loop's guard (0x82B732CC..0x82B732E4), and the leg count is read again after every store.
void Snd9::Util::SetDefaultAzimuths(CHANPUB* apChannel)
{
    const u8* lpRow = gAzimuthSpacingsLut[apChannel->numchan - 1];
    for (s32 i = 0; i < apChannel->numchan; ++i)
        sndgs.chan[apChannel->voices[i]].azimuth = static_cast<u16>(lpRow[i] << 8);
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

// ARTIST 0x82B73440 (the audio MAP: ?SNDI_getb@@YAHPAXH@Z). Reads a big-endian signed integer of one to four bytes: the
// bytes are accumulated one at a time (lbz, 0x82B73454) and the one, two and three byte values are then sign extended
// by their own limits (0x82B73474, 0x82B7348C, 0x82B734AC).
extern "C" s32 SNDI_getb(void* apData, s32 aiSize)
{
    const u8* lpBytes = static_cast<const u8*>(apData); // lbz at 0x82B73454 reads unsigned bytes through the void*
    s32 liValue = 0;
    // The loop counts the parameter's own register down (addic. r4, r4, -1, 0x82B7345C) after the size is copied to
    // r8 (0x82B73448) for the sign tests.
    const s32 liSize = aiSize;
    for (; aiSize != 0; --aiSize)
        liValue = (liValue << 8) + *lpBytes++;

    if (liSize == 1)
    {
        if (liValue > 0x7F)
            liValue -= 0x100;
    }
    else if (liSize == 2)
    {
        if (liValue > 0x7FFF)
            liValue -= 0x10000;
    }
    else if (liSize == 3)
    {
        if (liValue > 0x7FFFFF)
            liValue -= 0x1000000;
    }
    return liValue;
}
