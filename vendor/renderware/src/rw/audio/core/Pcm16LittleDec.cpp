// rw::audio::core::Pcm16LittleDec, from ARTIST 0x82B95BE0 and its descriptor at 0x82F8A50C. Names and statement order follow the
// X360 audio PDB (decpcm16little.h, decpcm16littleprocess.cpp).

#include "rw/audio/core/Pcm16LittleDec.h"
#include "rw/audio/core/DecoderRegistry.h"

namespace rw
{
namespace audio
{
namespace core
{

// ARTIST 0x82F8A50C: {GetSize 0x82B91E48, CreateInstanceEvent 0x82B91E58, no release, DecodeEvent 0x82B95BE0, 'P6L0'}. The first two
// are the bodies Pcm16BigDec has too: ARTIST keeps one copy.
DecoderDesc Pcm16LittleDec::sDecoderDesc =
{
    &Pcm16LittleDec::GetSize,
    &Pcm16LittleDec::CreateInstanceEvent,
    0,
    &Pcm16LittleDec::DecodeEvent,
    0,
    0x50364C30, // 'P6L0'
    0
};

DecoderDesc *Pcm16LittleDec::GetDecoderDesc()
{
    return &sDecoderDesc;
}

u32 Pcm16LittleDec::GetSize(u32 numChannels, u32 *pAlignment)
{
    *pAlignment = 16;
    return sizeof(Pcm16LittleDec);
}

bool Pcm16LittleDec::CreateInstanceEvent(Decoder *pDecoder)
{
    static_cast<Pcm16LittleDec *>(pDecoder)->Reset();
    return true;
}

// ARTIST 0x82B95BE0. Unlike Pcm16BigDec it scales by 1/32767 (ARTIST 0x820AA8F8) and ignores the request's start sample.
s32 Pcm16LittleDec::DecodeEvent(Decoder *pDecoder, DecoderBuffer *pSampleBuffer, s32 numSamples)
{
    Pcm16LittleDec *pThis = static_cast<Pcm16LittleDec *>(pDecoder);

    if (pThis->mRemainingSamples <= 0)
    {
        DecoderRequest *pRequestDesc = pThis->GetCurrentRequestDesc();

        if (!pRequestDesc->mucContinue)
            pThis->Reset();

        pThis->mpSrc = reinterpret_cast<u32>(pRequestDesc->mpFedData);
        pThis->mRemainingSamples = pRequestDesc->miEndSample;
    }

    const s16 *pEncodedSample = reinterpret_cast<const s16 *>(pThis->mpSrc);
    const u8 numChannels = pThis->mucChannelCount;
    for (u32 channel = 0; channel < numChannels; channel++)
    {
        const s16 *pSrc = pEncodedSample + channel;
        f32 *pDst = pSampleBuffer->mpData + pSampleBuffer->muStride * channel;

        for (s32 i = 0; i < numSamples; i++)
        {
            s16 convertedSample;
            const s16 sample = *pSrc;

            pSrc += numChannels;
            reinterpret_cast<u8 *>(&convertedSample)[0] = reinterpret_cast<const u8 *>(&sample)[1];
            reinterpret_cast<u8 *>(&convertedSample)[1] = reinterpret_cast<const u8 *>(&sample)[0];
            *pDst++ = static_cast<f32>(convertedSample) * (1.0f / 32767.0f);
        }
    }

    pThis->mpSrc += numChannels * numSamples * sizeof(s16);
    pThis->mRemainingSamples -= numSamples;
    return numSamples;
}

} // namespace core
} // namespace audio
} // namespace rw
