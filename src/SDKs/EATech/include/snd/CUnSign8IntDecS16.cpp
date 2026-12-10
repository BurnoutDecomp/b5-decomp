// ============================================================================
// SDKs/EATech/include/snd/CUnSign8IntDecS16.cpp
//
// Out-of-line definitions for Snd::CUnSign8IntDecS16 (unsigned 8-bit source,
// biased by -128 and shifted into the high byte of the s16 destination):
//
//   - Snd::CUnSign8IntDecS16::Decode                        @ 0x82B7A7D8
//   - Snd::CUnSign8IntDecS16::~CUnSign8IntDecS16  (scalar deleting dtor) @ 0x82B7D048
//
// Cited by X360 address only -- no reference-source provenance.
// ============================================================================

#include "SDKs/EATech/include/snd/SampleDecoder.h"

namespace Snd
{
    // 0x82B7A7D8. For each of aiCount samples and each channel, convert the next
    // unsigned 8-bit source byte to a signed s16 by biasing -128 and shifting up
    // 8 bits into apDest[channel][sample]. The source cursor advances by 1 byte
    // per channel sample.
    //
    // Store-for-store with the X360:
    //   lwz +0xC remaining; bail (return 0) if 0; clamp aiCount to remaining.
    //   lha +0x14 channel count (signed); inner do/while over channels.
    //   lwz +4 source; lbz +0 source byte; (byte-0x80)<<8; sth +0; stw +8 last-dest.
    //   source += 1; stw +0xC remaining -= aiCount; return aiCount.
    s32 CUnSign8IntDecS16::Decode(s16* const* apDest, s32 aiCount)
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

                *mpDst = static_cast<s16>((static_cast<s32>(*lpSource) - 128) << 8);

                mpSrc += 1;
            }
        }

        mRemainingSamples -= aiCount;
        return aiCount;
    }

    // 0x82B7D048. Scalar-deleting destructor: vtable store + conditional delete.
    CUnSign8IntDecS16::~CUnSign8IntDecS16()
    {
    }
    // ARTIST holds one body for every decoder's Feed and SetState: all six vtables (0x82156550 .. 0x821565AC) point
    // slot 0 at 0x82B7A7A0 and slot 2 at 0x82B7A888, and the X360 audio PDB declares both in each class (the
    // linker folded the identical bodies, ledger name Snd::CSign24IntDecS16::Feed / Snd::CSign8IntDecS16::SetState).
    // 0x82B7A7A0 (folded with the other decoders' Feed). Hand a source span to the decoder. Fails (-1) when no source
    // is supplied or a previous span is still pending (mRemainingSamples != 0). On success it records the source cursor,
    // the capacity and the remaining-sample count, then returns 0.
    s32 CUnSign8IntDecS16::Feed(void* apSource, s32 aiCapacity, s32 aiRemaining)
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
    void CUnSign8IntDecS16::SetState(const s16* apNumChannels)
    {
        mChannels = *apNumChannels;
    }

} // namespace Snd
