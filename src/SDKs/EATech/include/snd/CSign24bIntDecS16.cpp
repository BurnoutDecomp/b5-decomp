// ============================================================================
// SDKs/EATech/include/snd/CSign24bIntDecS16.cpp
//
// Out-of-line definition for Snd::CSign24bIntDecS16 (signed 24-bit source: the
// leading two bytes are taken big-endian into the s16 destination):
//
//   - Snd::CSign24bIntDecS16::Decode  @ 0x82B7A598
//
// This TU has a single ledger function (Decode); no destructor is recorded for
// it, so none is defined here.
//
// Cited by X360 address only -- no reference-source provenance.
// ============================================================================

#include "SDKs/EATech/include/snd/SampleDecoder.h"

namespace Snd
{
    // 0x82B7A598. For each of aiCount samples and each channel, combine the first
    // two source bytes (src[0] high, src[1] low) into apDest[channel][sample]. The
    // source cursor advances by 3 bytes per channel sample (24-bit source frames).
    //
    // Store-for-store with the X360:
    //   lwz +0xC remaining; bail (return 0) if 0; clamp aiCount to remaining.
    //   lha +0x14 channel count (signed); inner do/while over channels.
    //   lwz +4 source; lbz +0 / lbz +1; (src[0]<<8)|src[1]; sth +0; stw +8 last-dest.
    //   source += 3; stw +0xC remaining -= aiCount; return aiCount.
    s32 CSign24bIntDecS16::Decode(s16* const* apDest, s32 aiCount)
    {
        const s32 liRemaining = mRemainingSamples;
        if (liRemaining == 0)
            return 0;
        if (aiCount >= liRemaining)
            aiCount = mRemainingSamples;

        for (s32 liSample = 0; liSample < aiCount; ++liSample)
        {
            for (s16 liChannel = 0; liChannel < mChannels; ++liChannel)
            {
                const u8* lpSource = mpSrc;
                mpDst = apDest[liChannel] + liSample;

                *mpDst = static_cast<s16>((static_cast<u32>(lpSource[0]) << 8)
                                           | static_cast<u32>(lpSource[1]));

                mpSrc += 3;
            }
        }

        mRemainingSamples -= aiCount;
        return aiCount;
    }
    // ARTIST holds one body for every decoder's Feed and SetState: all six vtables (0x82156550 .. 0x821565AC) point
    // slot 0 at 0x82B7A7A0 and slot 2 at 0x82B7A888, and the X360 audio PDB declares both in each class (the
    // linker folded the identical bodies, ledger name Snd::CSign24IntDecS16::Feed / Snd::CSign8IntDecS16::SetState).
    // 0x82B7A7A0 (folded with the other decoders' Feed). Hand a source span to the decoder. Fails (-1) when no source
    // is supplied or a previous span is still pending (mRemainingSamples != 0). On success it records the source cursor,
    // the capacity and the remaining-sample count, then returns 0.
    s32 CSign24bIntDecS16::Feed(void* apSource, s32 aiCapacity, s32 aiRemaining)
    {
        if (apSource == 0)
            return -1;
        if (mRemainingSamples != 0)
            return -1;

        mRemainingSamples = aiRemaining;
        mSampleDataSize = aiCapacity;
        mpSrc = static_cast<u8*>(apSource);
        return 0;
    }

    // 0x82B7A888 (folded with the other decoders' SetState). Set the output channel count from *apNumChannels:
    //   lhz +0 source word -> sth +0x14 (mChannels).
    void CSign24bIntDecS16::SetState(const s16* apNumChannels)
    {
        mChannels = *apNumChannels;
    }

} // namespace Snd
