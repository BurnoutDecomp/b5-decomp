#include "SDKs/EATech/include/snd/sndservice.h"
#include "SDKs/EATech/include/snd/sndsys.h"
#include "SDKs/EATech/include/snd/sndhal.h"
#include "rw/audio/core/PlugIn.h"
#include <cstddef>
#include <cstring>

using rw::audio::core::System;

extern "C" s32 iSNDcalcpitch(s32 aiVoice);
extern "C" s32 SNDPLATFORM_setpitch(s32 aiVoice);
extern "C" s32 iSNDcalcvol(s32 aiVoice);
extern "C" s32 SNDstop(s32 aiVoiceHandle);

namespace Snd9
{
    CListDStack gVariableTimerList;
}
CGS_STATIC_ASSERT((sizeof(Snd9::VariableTimerClient) == 16), "ARTIST variable timer node");
CGS_STATIC_ASSERT((offsetof(Snd9::VariableTimerClient, pClientFunc) == 8), "ARTIST timer callback");
CGS_STATIC_ASSERT((offsetof(Snd9::VariableTimerClient, pClientData) == 12), "ARTIST timer user");

// ARTIST 0x82B74570 (the audio MAP: Snd9::Util::ReallocBuf; the X360 audio PDB's parameters buffer, curSize, newMinSize,
// sizeofDataType). Grow a buffer to hold newMinSize elements: the first size is the request itself, later sizes double
// the current one until it is big enough; the old contents move to the new block (16-byte aligned) and the old block is
// freed.
void Snd9::Util::ReallocBuf(void** appBuffer, s32* apCurSize, s32 aiNewMinSize, s32 aiSizeofDataType)
{
    const s32 liOldSize = *apCurSize;
    if (*apCurSize < aiNewMinSize)
    {
        if (*apCurSize == 0)
        {
            *apCurSize = aiNewMinSize;
        }
        else
        {
            while (*apCurSize < aiNewMinSize)
                *apCurSize <<= 1;
        }
        void* lpOld = *appBuffer;
        void* lpNew = SNDMEMI_alloc(0, *apCurSize * aiSizeofDataType);
        if (lpOld)
        {
            std::memcpy(lpNew, lpOld, liOldSize * aiSizeofDataType);
            SNDMEMI_free(lpOld);
        }
        *appBuffer = lpNew;
    }
}

// ARTIST82B74610: cache next before calling; a callback may unlink its own node.
extern "C" void SNDSYSI_variabletimerservice()
{
    CListDNode* lpNode = Snd9::gVariableTimerList.GetHead();
    while (lpNode)
    {
        CListDNode* lpNext = lpNode->GetNext();
        // Cast: the list links the clients' first member (the X360 audio PDB's VariableTimerClient::ln at +0); ARTIST
        // 0x82B74610 reads the argument at +0xC (0x82B74634) and the callback at +8 (0x82B74638) of each node.
        Snd9::VariableTimerClient* lpClient = reinterpret_cast<Snd9::VariableTimerClient*>(lpNode);
        lpClient->pClientFunc(lpClient->pClientData);
        lpNode = lpNext;
    }
}

// ARTIST82B74940: the signed count is re-read after each callback.
extern "C" void SNDSYS_service()
{
    if (sndgs.installed)
    {
        for (s32 i = 0; i < sndgs.numserverclients; ++i)
            sndgs.serverclient[i]();
    }
}

// ARTIST82B80098: advance the service callbacks and active voice modulation.
extern "C" void SNDSYSI_100hzserver()
{
    using namespace Snd9;
    ++sndgs.audiotick;
    for (s32 i = 0; i < sndgs.numserverclients100hz; ++i)
        sndgs.serverclient100hz[i]();

    for (s32 i = 0; i < sndgs.voicestotal; ++i)
    {
        CHANPUB& lrChannel = sndgs.chan[i];
        if (lrChannel.status != 1)
            continue;
        if (lrChannel.handle >= 0 && lrChannel.ppitchlfo)
        {
            lrChannel.curpitchlfoentry = static_cast<u8>(lrChannel.curpitchlfoentry + 1);
            if (lrChannel.curpitchlfoentry >= lrChannel.pitchlfolength)
                lrChannel.curpitchlfoentry = 0;
            lrChannel.detunepitch = 0;
            iSNDcalcpitch(i);
            SNDPLATFORM_setpitch(i);
        }
        s32 liUpdateVolume = 0;
        if (lrChannel.pvollfo)
        {
            liUpdateVolume = 1;
            lrChannel.curvollfoentry = static_cast<u8>(lrChannel.curvollfoentry + 1);
            if (lrChannel.curvollfoentry >= lrChannel.vollfolength)
                lrChannel.curvollfoentry = 0;
        }
        if (lrChannel.fadePer100Hz != 0.0f)
        {
            lrChannel.programmedVol += lrChannel.fadePer100Hz;
            liUpdateVolume = 1;
            if (lrChannel.fadePer100Hz < 0.0f)
            {
                if (lrChannel.programmedVol <= lrChannel.fadeTargetVol)
                {
                    lrChannel.programmedVol = lrChannel.fadeTargetVol;
                    lrChannel.fadePer100Hz = 0.0f;
                }
            }
            else
            {
                if (lrChannel.programmedVol >= lrChannel.fadeTargetVol)
                {
                    lrChannel.programmedVol = lrChannel.fadeTargetVol;
                    lrChannel.fadePer100Hz = 0.0f;
                }
            }
            if (lrChannel.programmedVol < 0.0f)
            {
                SNDstop(lrChannel.handle);
                continue;
            }
        }
        lrChannel.envduration = static_cast<s32>(static_cast<u32>(lrChannel.envduration) - 1u);
        if (lrChannel.envpertick)
        {
            liUpdateVolume = 1;
            lrChannel.envvol = static_cast<s32>(static_cast<u32>(lrChannel.envvol) + static_cast<u32>(lrChannel.envpertick));
        }
        if (!lrChannel.envduration)
        {
            lrChannel.curenvelope = static_cast<s8>(static_cast<u8>(lrChannel.curenvelope) + 1u);
            if (lrChannel.curenvelope >= lrChannel.numenvelopes)
            {
                SNDstop(lrChannel.handle);
                continue;
            }
            const ENVELOPE& lrSegment = lrChannel.paenvelope[lrChannel.curenvelope];
            lrChannel.envduration = lrSegment.duration;
            if (lrChannel.envduration < 0)
                lrChannel.envduration = 0x7FFFFFFF;
            lrChannel.envpertick = ((lrSegment.targetvol << 16) - lrChannel.envvol) / lrChannel.envduration;
        }
        if (liUpdateVolume)
            Hal::SetVol(iSNDcalcvol(i));
    }
}
