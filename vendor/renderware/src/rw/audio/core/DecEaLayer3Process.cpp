// rw::audio::core::EaLayer3DecBase's decoding half (decealayer3process.cpp).

#include "rw/audio/core/EaLayer3Dec.h"

#include "SDKs/EATech/include/snd/snd_endian.h"
#include "rw/audio/core/EALayer3Core.h"
#include "rw/audio/core/MixKernels.h" // ScaleSamples
#include "rw/audio/core/decoders/EaLayer32Block.h"

#include <cstring>
#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

// ARTIST 0x82B94B70. Moves the read pointer over the whole granules in front of the start position: ten at a time by the seek
// table's 16-bit byte counts, then block by block; mSkipSamples keeps the rest.
void EaLayer3DecBase::SkipBlocks()
{
    static const s32 BLOCKS_PER_GROUP = 10;

    if (mSkipSamples <= 0)
        return;

    if (mNewFeed && mSkipSamples < 47 && mVersion != 1)
        mLatency -= 576;
    else
        mLatency = 0;

    s32 blocks;
    s32 skipped = 0;
    if (mNewFeed && mVersion != 1)
    {
        blocks = (mSkipSamples + MPEG_AUDIO_LAYER_LATENCY[3]) / 576;
        if (blocks > 1)
            skipped = blocks * 576 - MPEG_AUDIO_LAYER_LATENCY[3];
    }
    else
    {
        blocks = mSkipSamples / 576;
        skipped = blocks * 576;
    }
    mSkipSamples -= skipped;

    s32 groups = (blocks - 1) / BLOCKS_PER_GROUP;
    if (mVersion == 0)
        groups = blocks;
    s32 offset = 0;
    const s16 *pSeekData = reinterpret_cast<const s16 *>(GetDecodingRequestDesc()->mpSeekData);
    for (s32 i = 0; i < groups; ++i)
        offset += *pSeekData++;

    s32 blocksLeft = blocks - groups * BLOCKS_PER_GROUP;
    if (0 < blocksLeft)
    {
        const u8 *pBlock = mpEncodedSample + offset;
        for (s32 i = 0; i < blocksLeft; ++i)
        {
            for (s32 j = 0; j < mNumEaLayer3CoreInstances; ++j)
            {
                const s32 blockSize = ((pBlock[0] << 8) | pBlock[1]) & 0xFFF;
                pBlock += blockSize;
                offset += blockSize;
            }
        }
    }
    mpEncodedSample += offset;
}

// ARTIST 0x82B94CC8. Interleaved big-endian 16-bit samples.
void EaLayer3DecBase::DecodePcm(f32 **ppDst, void *pSrc, s32 numChannels, s32 numSamples)
{
    if (numChannels == 2)
    {
        s16 *pSrc0 = static_cast<s16 *>(pSrc);
        s16 *pSrc1 = pSrc0 + 1;
        f32 *pDst0 = ppDst[0];
        f32 *pDst1 = ppDst[1];
        for (s32 i = 0; i < numSamples; ++i)
        {
            s16 sample0;
            s16 sample1;
            ENDIAN::PutUB(sample0, *pSrc0);
            ENDIAN::PutUB(sample1, *pSrc1);
            *pDst0 = sample0;
            *pDst1 = sample1;
            pSrc0 += 2;
            pSrc1 += 2;
            ++pDst0;
            ++pDst1;
        }
    }
    else
    {
        f32 *pDst = ppDst[0];
        s16 *pPcm = static_cast<s16 *>(pSrc);
        for (s32 i = 0; i < numSamples; ++i)
        {
            s16 sample;
            ENDIAN::PutUB(sample, pPcm[i]);
            pDst[i] = sample;
        }
    }
}

// ARTIST 0x82B94DA8. A count, an offset and that many 16-bit samples per channel. Returns the block's size.
s32 EaLayer3DecBase::DecodeSpecialBlock(u8 *pSrc, f32 **ppOutputSamples, EALayer3Core *pEALayer3CoreDecoder)
{
    s32 rawSamples;
    s32 rawOffset;

    s32 *pHeader = reinterpret_cast<s32 *>(pSrc);
    ENDIAN::PutUB(rawSamples, *pHeader++);
    ENDIAN::PutUB(rawOffset, *pHeader++);
    pSrc = reinterpret_cast<u8 *>(pHeader);

    for (s32 ch = 0; ch < pEALayer3CoreDecoder->mucChannelCount; ++ch)
    {
        for (s32 i = 0; i < rawSamples; ++i)
        {
            s16 rawValue;
            ENDIAN::PutUB(rawValue, *reinterpret_cast<s16 *>(pSrc));
            pSrc += 2;
            ppOutputSamples[ch][rawOffset + i] = rawValue;
        }
    }

    return (pEALayer3CoreDecoder->mucChannelCount * rawSamples + 4) * 2;
}

// ARTIST 0x82B954D8. Decodes one block of one core; returns its size.
s32 EaLayer3DecBase::DecodeGranule(u8 *pSrc, f32 **ppOutputSamples, EALayer3Core *pEALayer3CoreDecoder, s32 *pFramesDecoded,
                                   s32 *pLatencyConsumed, s32 *pSkipConsumed, s32 numChannels)
{
    EaLayer32Block block;
    s32 hasSpecialBlock = 0;
    s32 blockSize;
    u8 *pGranule;

    if (mVersion == 0)
    {
        if (*pSrc == 0xEE)
            hasSpecialBlock = 1;
        blockSize = 1;
        pGranule = pSrc + 1;
    }
    else
    {
        blockSize = block.Read(reinterpret_cast<const s16 *>(pSrc));
        pGranule = block.mGranuleOffset != 0 ? pSrc + block.mGranuleOffset : 0;
    }

    if (pGranule)
    {
        if (mNewFeed)
            pEALayer3CoreDecoder->Open(pGranule, 0);
        else
            pEALayer3CoreDecoder->Seek(pGranule);

        if (pEALayer3CoreDecoder->Decode(ppOutputSamples) < 0)
        {
            for (s32 ch = 0; ch < numChannels; ++ch)
                XMemSet(ppOutputSamples[ch], 0, pEALayer3CoreDecoder->muFrameSamples * sizeof(f32));
        }
    }

    const s32 offsetSamples = block.mOffsetSamples;
    s32 framesSkipped = 0;
    s32 silentFrames = 0;

    if (mVersion == 0)
    {
        *pFramesDecoded = 576;
        *pLatencyConsumed = 0;
        if (mLatency > 0)
        {
            if (mLatency < *pFramesDecoded)
            {
                *pLatencyConsumed = mLatency;
                *pFramesDecoded -= mLatency;
                framesSkipped = mLatency;
            }
            else
            {
                *pLatencyConsumed = *pFramesDecoded;
                *pFramesDecoded = 0;
            }
        }
    }
    else
    {
        *pFramesDecoded = block.GetUsableSamples();
        switch (block.mBlockOffsetMode)
        {
        case 0:
            framesSkipped = offsetSamples;
            break;
        case 2:
            silentFrames = offsetSamples;
            break;
        }
    }

    if (mSkipSamples > 0)
    {
        if (mSkipSamples < *pFramesDecoded)
        {
            *pSkipConsumed = mSkipSamples;
            *pFramesDecoded -= mSkipSamples;
            framesSkipped += mSkipSamples;
        }
        else
        {
            *pSkipConsumed = *pFramesDecoded;
            *pFramesDecoded = 0;
        }
    }

    if (mVersion == 0)
    {
        blockSize += pEALayer3CoreDecoder->miFrameSize;
        if (hasSpecialBlock)
        {
            f32 *pSpecialSamples[2];
            for (s32 ch = 0; ch < numChannels; ++ch)
                pSpecialSamples[ch] = ppOutputSamples[ch] + *pLatencyConsumed;
            blockSize += DecodeSpecialBlock(pSrc + blockSize, pSpecialSamples, pEALayer3CoreDecoder);
        }
    }
    else if (block.mPcmSamples > 0)
    {
        f32 *pPcmSamples[2];
        u8 *pPcm = pSrc + block.mPcmDataOffset;
        for (s32 ch = 0; ch < numChannels; ++ch)
            pPcmSamples[ch] = ppOutputSamples[ch] + offsetSamples;
        DecodePcm(pPcmSamples, pPcm, numChannels, block.mPcmSamples);
    }

    if (*pFramesDecoded > 0 && framesSkipped > 0)
    {
        for (s32 ch = 0; ch < numChannels; ++ch)
            std::memmove(ppOutputSamples[ch], ppOutputSamples[ch] + framesSkipped, *pFramesDecoded * sizeof(f32));
    }

    silentFrames -= framesSkipped;
    if (silentFrames > 0)
    {
        for (s32 ch = 0; ch < numChannels; ++ch)
            std::memset(ppOutputSamples[ch], 0, silentFrames * sizeof(f32));
    }

    return blockSize;
}

// ARTIST 0x82B95800
s32 EaLayer3DecBase::DecodeEvent(Decoder *pDecoder, DecoderBuffer *pSampleBuffer, s32)
{
    EaLayer3DecBase *self = static_cast<EaLayer3DecBase *>(pDecoder);

    if (self->mRemainingSamples <= 0)
    {
        DecoderRequest *pRequest = self->GetCurrentRequestDesc();
        if (pRequest->mucContinue == FEEDTYPE_NEW)
            self->Reset();
        self->mpEncodedSample = static_cast<u8 *>(const_cast<void *>(pRequest->mpFedData));
        self->mSkipSamples = pRequest->miStartSample;
        self->mRemainingSamples = pRequest->miEndSample - self->mSkipSamples;
        if (self->mSkipSamples > 0)
            self->SkipBlocks();
    }

    s32 samplesDecoded = 0;
    s32 latencyConsumed = 0;
    s32 skipConsumed = 0;
    do
    {
        u8 *pStart = self->mpEncodedSample;
        for (s32 i = 0; i < self->mNumEaLayer3CoreInstances; ++i)
        {
            f32 *ppOutputSamples[2];

            u8 *pSrc = self->mpEncodedSample;
            self->mpLoadedEALayer3Core = self->mppEaLayer3Core[i];
            // ARTIST starts the channel behind the loop guard (0x82B958A8): it is derived from the instance index.
            const s32 channel = i * 2;
            const s32 numChannels = i == self->mTotalChannels / 2 ? 1 : 2;
            for (s32 ch = channel; ch < channel + numChannels; ++ch)
                ppOutputSamples[ch - channel] = pSampleBuffer->mpData + ch * pSampleBuffer->muStride;

            const s32 bytes = self->DecodeGranule(pSrc, ppOutputSamples, self->mpLoadedEALayer3Core, &samplesDecoded,
                                                  &latencyConsumed, &skipConsumed, numChannels);
            if (bytes < 0)
            {
                for (u32 ch = 0; ch < self->mucChannelCount; ++ch)
                    XMemSet(pSampleBuffer->mpData + pSampleBuffer->muStride * ch, 0, 576 * sizeof(f32));
                self->mpEncodedSample = pStart;
                return -1;
            }
            self->mpEncodedSample += bytes;
        }

        if (self->mNewFeed)
            self->mNewFeed = false;
        if (self->mLatency > 0)
            self->mLatency -= latencyConsumed;
        if (self->mSkipSamples > 0)
            self->mSkipSamples -= skipConsumed;

        for (u32 ch = 0; ch < self->mucChannelCount; ++ch)
            ScaleSamples(pSampleBuffer->mpData + pSampleBuffer->muStride * ch, 1.0f / 32768.0f, samplesDecoded); // 0x820ADBE8
    } while (samplesDecoded <= 0);

    if (self->mRemainingSamples < samplesDecoded)
        samplesDecoded = self->mRemainingSamples;
    if (self->mRemainingSamples >= 0)
        self->mRemainingSamples -= samplesDecoded;
    return samplesDecoded;
}

} // namespace core
} // namespace audio
} // namespace rw
