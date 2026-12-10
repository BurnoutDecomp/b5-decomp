// ============================================================================
// SDKs/EATech/include/snd/CSign16IntDecS16.cpp
//
// Out-of-line definitions for Snd::CSign16IntDecS16 (signed 16-bit source, byte-
// swapped into the s16 destination):
//
//   - Snd::CSign16IntDecS16::Decode                       @ 0x82B7A4E0
//   - Snd::CSign16IntDecS16::~CSign16IntDecS16  (vector deleting dtor) @ 0x82B7D0E8
//
// Cited by X360 address only -- no reference-source provenance.
// ============================================================================

#include "SDKs/EATech/include/snd/SampleDecoder.h"

namespace Snd
{
    // 0x82B7A4E0. For each of aiCount samples and each channel, byte-swap the
    // next 16-bit source word into apDest[channel][sample]. The source cursor
    // advances by 2 bytes per channel sample.
    //
    // Store-for-store with the X360:
    //   lwz +0xC remaining; bail (return 0) if 0; clamp aiCount to remaining.
    //   lha +0x14 channel count (signed); inner do/while over channels.
    //   lwz +4 source; lhz +0 source word; (word<<8)|(word>>8) byte-swap; sth +0.
    //   stw +8 last-dest; source += 2; stw +0xC remaining -= aiCount; return aiCount.
    s32 CSign16IntDecS16::Decode(s16* const* apDest, s32 aiCount)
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
                // The source cursor is a byte pointer (PDB mpSrc, `unsigned char*`); ARTIST reads each sample with lhz (0x82B7A4E0).
                const u16* lpSource = reinterpret_cast<const u16*>(mpSrc);
                mpDst = apDest[liChannel] + liSample;

                const u16 luWord = *lpSource;
                *mpDst = static_cast<s16>((luWord << 8) | (luWord >> 8));

                mpSrc += 2;
            }
        }

        mRemainingSamples -= aiCount;
        return aiCount;
    }

    // 0x82B7D0E8. Vector-deleting destructor: vtable store + conditional delete.
    CSign16IntDecS16::~CSign16IntDecS16()
    {
    }
    // ARTIST holds one body for every decoder's Feed and SetState: all six vtables (0x82156550 .. 0x821565AC) point
    // slot 0 at 0x82B7A7A0 and slot 2 at 0x82B7A888, and the X360 audio PDB declares both in each class (the
    // linker folded the identical bodies, ledger name Snd::CSign24IntDecS16::Feed / Snd::CSign8IntDecS16::SetState).
    // 0x82B7A7A0 (folded with the other decoders' Feed). Hand a source span to the decoder. Fails (-1) when no source
    // is supplied or a previous span is still pending (mRemainingSamples != 0). On success it records the source cursor,
    // the capacity and the remaining-sample count, then returns 0.
    s32 CSign16IntDecS16::Feed(void* apSource, s32 aiCapacity, s32 aiRemaining)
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
    void CSign16IntDecS16::SetState(const s16* apNumChannels)
    {
        mChannels = *apNumChannels;
    }

} // namespace Snd
