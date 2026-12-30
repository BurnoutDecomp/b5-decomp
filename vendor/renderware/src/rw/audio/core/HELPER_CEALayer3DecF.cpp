// rw::audio::core::HELPER_CEALayer3DecF (helper_ealayer3decf.cpp): the older EALayer3 sample decoder.

#include "rw/audio/core/HELPER_CEALayer3DecF.h"
#include "rw/audio/core/PlugIn.h" // System
#include "rw/audio/core/private/pbase.h" // CPU_CLOCK_MULTIPLIER (0x82156610 in this object)

#include <new>
#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

// The decoder delay in samples of an MPEG audio layer, by layer number (X360 audio PDB; ARTIST 0x82156614).
static const int HELPER_MPEG_AUDIO_LAYER_LATENCY[4] = { 0, 481, 481, 1105 };

CGS_STATIC_ASSERT(sizeof(HELPER_CEALayer3) == 0x1D4, "PDB HELPER_CEALayer3");
CGS_STATIC_ASSERT(sizeof(EaLayer3DecoderInstance) == 0x1F4, "PDB EaLayer3DecoderInstance");
CGS_STATIC_ASSERT(sizeof(HELPER_CEALayer3DecF) == 0x1C, "PDB HELPER_CEALayer3DecF");

// ARTIST 0x82B86048
void HELPER_CEALayer3DecF::Reset()
{
    for (s32 i = 0; i < decoderInstanceCount; ++i)
    {
        pDecoderInstanceArray[i].mLatency = HELPER_MPEG_AUDIO_LAYER_LATENCY[3];
        pDecoderInstanceArray[i].mDecodedCount = 0;
        pDecoderInstanceArray[i].mReset = true;
    }
    mMaxSamples = 0;
}

// ARTIST 0x82B920B8
HELPER_CEALayer3DecF::HELPER_CEALayer3DecF()
{
    XMemSet(this, 0, sizeof(*this));
    Reset();
    mppResidueArrays = 0;
}

// ARTIST 0x82B96308
HELPER_CEALayer3DecF::~HELPER_CEALayer3DecF()
{
    if (mppResidueArrays)
    {
        for (s32 i = 0; i < decoderInstanceCount; ++i)
            pDecoderInstanceArray[i].~EaLayer3DecoderInstance();
        if (mppResidueArrays)
            System::GetInstance()->Free(mppResidueArrays, 0);
    }
}

// ARTIST 0x82B95CF8. The first feed allocates, in one block, the residue pointers, three granules per channel and the decoders.
s32 HELPER_CEALayer3DecF::Feed(void *pSampleData, s32 numSamples, s32 numChannels)
{
    if (mMaxSamples >= 0 && mMaxSamples > 0)
        return -1;

    mInputData = static_cast<u8 *>(pSampleData);
    mMaxSamples = numSamples;

    if (!mppResidueArrays)
    {
        mNumChannels = numChannels;
        if (mNumChannels % 2)   // the member just stored: it decides the operand order at 0x82B95E34..0x82B95E78
            mResidueArrayInstances = numChannels + 1;
        else
            mResidueArrayInstances = numChannels;

        if (numChannels == 1 || numChannels == 2)
            decoderInstanceCount = 1;
        else
            decoderInstanceCount = numChannels % 2 ? numChannels / 2 + 1 : numChannels / 2;

        void *pBlock = System::GetInstance()->Alloc(mResidueArrayInstances * (sizeof(f32 *) + 1728 * sizeof(f32))
                                                        + decoderInstanceCount * sizeof(EaLayer3DecoderInstance),
                                                    "CEALayer3DecF-Arrays", 16, 0);
        if (!pBlock)
            return -1;

        mppResidueArrays = static_cast<f32 **>(pBlock);
        f32 *pResidue = reinterpret_cast<f32 *>(mppResidueArrays + mResidueArrayInstances);
        for (s32 i = 0; i < mResidueArrayInstances; ++i)
        {
            mppResidueArrays[i] = pResidue;
            pResidue += 1728;
        }

        pDecoderInstanceArray = reinterpret_cast<EaLayer3DecoderInstance *>(pResidue);
        for (s32 i = 0; i < decoderInstanceCount; ++i)
        {
            new (pDecoderInstanceArray + i) EaLayer3DecoderInstance;
            pDecoderInstanceArray[i].mLatency = HELPER_MPEG_AUDIO_LAYER_LATENCY[3];
            pDecoderInstanceArray[i].mDecodedCount = 0;
            pDecoderInstanceArray[i].mpRawIntData = 0;
            pDecoderInstanceArray[i].mReset = true;
        }
    }
    return 0;
}

// ARTIST 0x82B94478. Each granule is a flag byte, the compressed granule and, when the flag is set, a count, an offset and that
// many uncompressed samples per channel that replace the granule's from the offset on.
s32 HELPER_CEALayer3DecF::DecodeGranules(f32 *dstArray1, f32 *dstArray2, s32 decoderIndex, s32 granuleCount, s32 *framesDecoded)
{
    f32 *dstArrays[2];
    s32 bytesConsumed = 0;
    *framesDecoded = 0;

    dstArrays[0] = dstArray1;
    dstArrays[1] = dstArray2;

    s32 framesCopied = 0;

    for (; granuleCount != 0; --granuleCount)
    {
        s32 hasRawSamples = 0;
        if (*mInputData++)
            hasRawSamples = 1;
        ++bytesConsumed;

        if (pDecoderInstanceArray[decoderIndex].mReset)
        {
            const s32 result = pDecoderInstanceArray[decoderIndex].mDecoder.Open(mInputData, 0);
            if (result < 0)
            {
                --mInputData;
                return -1;
            }
            pDecoderInstanceArray[decoderIndex].mReset = false;
        }
        else
        {
            pDecoderInstanceArray[decoderIndex].mDecoder.Seek(mInputData);
        }

        const s32 result = pDecoderInstanceArray[decoderIndex].mDecoder.Decode();
        if (result < 0)
        {
            if (pDecoderInstanceArray[decoderIndex].mDecoder.mpDecodedFrame)
            {
                XMemSet(pDecoderInstanceArray[decoderIndex].mDecoder.mpDecodedFrame, 0,
                        pDecoderInstanceArray[decoderIndex].mDecoder.muFrameSamples
                            * pDecoderInstanceArray[decoderIndex].mDecoder.mucChannelCount * sizeof(f32));
            }
        }

        bytesConsumed += pDecoderInstanceArray[decoderIndex].mDecoder.miFrameSize;
        mInputData += pDecoderInstanceArray[decoderIndex].mDecoder.miFrameSize;
        pDecoderInstanceArray[decoderIndex].mDecodedCount = 576;
        pDecoderInstanceArray[decoderIndex].mDecodedStart = 0;

        if (hasRawSamples)
        {
            const s32 *pHeader = reinterpret_cast<const s32 *>(mInputData);
            pDecoderInstanceArray[decoderIndex].mRawSamples = *pHeader++;
            pDecoderInstanceArray[decoderIndex].mRawOffset = *pHeader++;
            pDecoderInstanceArray[decoderIndex].mpRawIntData = static_cast<f32 *>(System::GetInstance()->Alloc(
                pDecoderInstanceArray[decoderIndex].mRawSamples * pDecoderInstanceArray[decoderIndex].mDecoder.mucChannelCount * sizeof(f32),
                "CEALayer3DecF-rawSamples", 16, 0));
            if (!pDecoderInstanceArray[decoderIndex].mpRawIntData)
                return -1;
            pDecoderInstanceArray[decoderIndex].mRawSamplesConsumed = 0;

            const s16 *pSrc = reinterpret_cast<const s16 *>(pHeader);
            f32 *pDst = pDecoderInstanceArray[decoderIndex].mpRawIntData;
            for (s32 i = 0; i < pDecoderInstanceArray[decoderIndex].mRawSamples; ++i)
            {
                const s16 sample = *pSrc++;
                *pDst++ = sample;
            }
            if (pDecoderInstanceArray[decoderIndex].mDecoder.mucChannelCount > 1)
            {
                for (s32 i = 0; i < pDecoderInstanceArray[decoderIndex].mRawSamples; ++i)
                {
                    const s16 sample = *pSrc++;
                    *pDst++ = sample;
                }
            }

            const s32 rawBytes = pDecoderInstanceArray[decoderIndex].mDecoder.mucChannelCount
                    * pDecoderInstanceArray[decoderIndex].mRawSamples * sizeof(s16) + 2 * sizeof(s32);
            mInputData += rawBytes;
            bytesConsumed += rawBytes;
        }

        if (pDecoderInstanceArray[decoderIndex].mLatency > 0)
        {
            if (pDecoderInstanceArray[decoderIndex].mLatency < pDecoderInstanceArray[decoderIndex].mDecodedCount)
            {
                pDecoderInstanceArray[decoderIndex].mDecodedStart += pDecoderInstanceArray[decoderIndex].mLatency;
                pDecoderInstanceArray[decoderIndex].mDecodedCount -= pDecoderInstanceArray[decoderIndex].mLatency;
                pDecoderInstanceArray[decoderIndex].mLatency = 0;
                *framesDecoded += pDecoderInstanceArray[decoderIndex].mDecodedCount;
            }
            else
            {
                pDecoderInstanceArray[decoderIndex].mLatency -= pDecoderInstanceArray[decoderIndex].mDecodedCount;
                pDecoderInstanceArray[decoderIndex].mDecodedCount = 0;
            }
        }
        else
        {
            *framesDecoded += pDecoderInstanceArray[decoderIndex].mDecodedCount;
        }

        if (pDecoderInstanceArray[decoderIndex].mDecodedCount > 0)
        {
            s32 frames; // if / else and the results of Open and Decode: the line table of the X360 audio debug data
            if (pDecoderInstanceArray[decoderIndex].mDecodedCount > 576)
                frames = 576;
            else
                frames = pDecoderInstanceArray[decoderIndex].mDecodedCount;

            for (s32 ch = 0; ch < pDecoderInstanceArray[decoderIndex].mDecoder.mucChannelCount; ++ch)
            {
                XMemCpy(dstArrays[ch] + framesCopied,
                        pDecoderInstanceArray[decoderIndex].mDecoder.mpDecodedFrame
                            + (pDecoderInstanceArray[decoderIndex].mDecodedStart + ch * 576),
                        frames * sizeof(f32));
            }

            if (pDecoderInstanceArray[decoderIndex].mpRawIntData)
            {
                const s32 rawLeft = pDecoderInstanceArray[decoderIndex].mRawSamples - pDecoderInstanceArray[decoderIndex].mRawSamplesConsumed;
                const s32 rawFrames = frames < rawLeft ? frames : rawLeft;
                const f32 *pRaw = pDecoderInstanceArray[decoderIndex].mpRawIntData;

                for (s32 ch = 0; ch < pDecoderInstanceArray[decoderIndex].mDecoder.mucChannelCount; ++ch)
                {
                    XMemCpy(dstArrays[ch] + (pDecoderInstanceArray[decoderIndex].mRawOffset + framesCopied),
                            pRaw + pDecoderInstanceArray[decoderIndex].mRawSamplesConsumed, rawFrames * sizeof(f32));
                    pRaw += pDecoderInstanceArray[decoderIndex].mRawSamples;
                }

                pDecoderInstanceArray[decoderIndex].mRawSamplesConsumed += rawFrames;
                if (pDecoderInstanceArray[decoderIndex].mRawSamplesConsumed == pDecoderInstanceArray[decoderIndex].mRawSamples)
                {
                    if (pDecoderInstanceArray[decoderIndex].mpRawIntData)
                    {
                        System::GetInstance()->Free(pDecoderInstanceArray[decoderIndex].mpRawIntData, 0);
                        pDecoderInstanceArray[decoderIndex].mpRawIntData = 0;
                    }
                }
            }

            framesCopied += frames;
            pDecoderInstanceArray[decoderIndex].mDecodedStart += frames;
            pDecoderInstanceArray[decoderIndex].mDecodedCount -= frames;
        }
    }
    return bytesConsumed;
}

// ARTIST 0x82B94960
s32 HELPER_CEALayer3DecF::Decode(DecoderBuffer *pSampleBuffer, s32 *pSamplesDecoded)
{
    s32 bytesConsumed = 0;
    s32 headerRead = 0;
    s32 decoderIndex = 0;
    *pSamplesDecoded = 0;
    u8 granuleCount = 0;
    u8 *pStart = mInputData;

    for (s32 channel = 0; channel < mResidueArrayInstances; channel += 2)
    {
        if (headerRead == 0)
        {
            granuleCount = *mInputData++;
            headerRead = 1;
        }
        else
        {
            ++mInputData;
        }
        ++bytesConsumed;

        const s32 bytes = DecodeGranules(mppResidueArrays[channel], mppResidueArrays[channel + 1], decoderIndex, granuleCount, pSamplesDecoded);

        s32 channels = 2;
        if (channel == mNumChannels - 1)
            channels = 1;
        for (s32 i = channel; i < channel + channels; ++i)
            XMemCpy(pSampleBuffer->mpData + pSampleBuffer->muStride * i, mppResidueArrays[i], *pSamplesDecoded * sizeof(f32));

        if (bytes < 0)
        {
            mInputData = pStart;
            return -1;
        }
        bytesConsumed += bytes;
        ++decoderIndex;
    }

    if (mMaxSamples < *pSamplesDecoded)
        *pSamplesDecoded = mMaxSamples;
    if (mMaxSamples >= 0)
        mMaxSamples -= *pSamplesDecoded;
    return bytesConsumed;
}

} // namespace core
} // namespace audio
} // namespace rw
