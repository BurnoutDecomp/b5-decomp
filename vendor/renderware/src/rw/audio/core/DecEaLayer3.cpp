// rw::audio::core::EaLayer3Dec (decealayer3.cpp): the older EALayer3 decoder over HELPER_CEALayer3DecF.

#include "rw/audio/core/EaLayer3Dec.h"
#include "rw/audio/core/HELPER_CEALayer3DecF.h"
#include "rw/audio/core/ibase.h" // LinearAlloc
#include "rw/audio/core/MixKernels.h" // ScaleSamples

#include <new>

namespace rw
{
namespace audio
{
namespace core
{

CGS_STATIC_ASSERT(sizeof(EaLayer3Dec) == 0x40, "PDB EaLayer3Dec");

// ARTIST 0x82B920A8
u32 EaLayer3Dec::GetSize(u32, u32 *pAlignment)
{
    *pAlignment = 16;
    return sizeof(EaLayer3Dec) + sizeof(HELPER_CEALayer3DecF);
}

// ARTIST 0x82B94418. The helper decoder lies behind this object, eight-byte aligned.
bool EaLayer3Dec::CreateInstanceEvent(Decoder *pDecoder)
{
    EaLayer3Dec *self = static_cast<EaLayer3Dec *>(pDecoder);

    self->mRemainingSamples = 0;
    self->mpEncodedSample = 0;
    u32 memBlock = reinterpret_cast<u32>(self) + sizeof(EaLayer3Dec);
    LinearAlloc(self->mpHelperDecoder, memBlock, sizeof(HELPER_CEALayer3DecF), 8);
    self->mpHelperDecoder = new (self->mpHelperDecoder) HELPER_CEALayer3DecF;
    return true;
}

// ARTIST 0x82B96830
void EaLayer3Dec::ReleaseEvent(Decoder *pDecoder)
{
    static_cast<HELPER_CEALayer3DecF *>(static_cast<EaLayer3Dec *>(pDecoder)->mpHelperDecoder)->~HELPER_CEALayer3DecF();
}

void EaLayer3Dec::Reset()
{
    mRemainingSamples = 0;
    mpEncodedSample = 0;
    static_cast<HELPER_CEALayer3DecF *>(mpHelperDecoder)->Reset();
}

// ARTIST 0x82B96200
s32 EaLayer3Dec::DecodeEvent(Decoder *pDecoder, DecoderBuffer *pSampleBuffer, s32)
{
    EaLayer3Dec *self = static_cast<EaLayer3Dec *>(pDecoder);

    if (self->mRemainingSamples <= 0)
    {
        DecoderRequest *pRequest = self->GetCurrentRequestDesc();
        if (pRequest->mucContinue == FEEDTYPE_NEW)
            self->Reset();
        self->mpEncodedSample = static_cast<u8 *>(const_cast<void *>(pRequest->mpFedData));
        self->mRemainingSamples = pRequest->miEndSample;
        static_cast<HELPER_CEALayer3DecF *>(self->mpHelperDecoder)->Feed(self->mpEncodedSample, self->mRemainingSamples, self->mucChannelCount);
    }

    HELPER_CEALayer3DecF *pHelperDecoder = static_cast<HELPER_CEALayer3DecF *>(self->mpHelperDecoder);
    s32 samplesDecoded = 0;
    do
    {
        const s32 bytes = pHelperDecoder->Decode(pSampleBuffer, &samplesDecoded);
        for (u32 ch = 0; ch < self->mucChannelCount; ++ch)
            ScaleSamples(pSampleBuffer->mpData + pSampleBuffer->muStride * ch, 1.0f / 32768.0f, samplesDecoded); // 0x820ADBE8
        self->mpEncodedSample += bytes;
    } while (samplesDecoded <= 0);

    self->mRemainingSamples -= samplesDecoded;
    return samplesDecoded;
}

} // namespace core
} // namespace audio
} // namespace rw
