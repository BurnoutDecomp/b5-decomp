// Snd::CEALayer3DecF: the SND API's EALayer3 sample decoder (names and layout from the X360 audio PDB).

#include "CEALayer3.h"
#include "snd_endian.h"

#include <cstring>

CGS_STATIC_ASSERT(sizeof(Snd::CEALayer3) == 0x1BC, "PDB Snd::CEALayer3");
CGS_STATIC_ASSERT(sizeof(Snd::CEALayer3DecF) == 0x1D8, "PDB Snd::CEALayer3DecF");

namespace Snd
{

// ARTIST 0x82B803E0. A block is a mode byte, the granule and, when the byte after it is 0xEE, uncompressed frames that
// replace the end of the decoded granule.
s32 CEALayer3DecF::Decode(f32 **pDstBuf, s32 numSamples)
{
    if (mMaxSamples >= 0)
    {
        if (mMaxSamples == 0)
            return 0;
        if (numSamples > mMaxSamples)
            numSamples = mMaxSamples;
    }

    s32 samplesDecoded = 0;
    while (numSamples > 0)
    {
        if (mDecodedCount == 0)
        {
            if (mInputSize == 0)
                break;

            if (mReset)
            {
                mDecoder.Open(mInputData + 1, 0);
                mReset = false;
                mLatency = 1105;
            }
            else
            {
                mDecoder.Seek(mInputData + 1);
            }

            if (mDecoder.Decode() < 0)
            {
                if (mDecoder.mpDecodedFrame)
                    std::memset(mDecoder.mpDecodedFrame, 0, mDecoder.miDecodeSize);
            }

            mInputData += mDecoder.miFrameSize + 1;
            mInputSize -= mDecoder.miFrameSize + 1;
            mDecodedStart = 0;
            mDecodedCount = mDecoder.miDecodeSize / (mDecoder.mucChannelCount * sizeof(f32));

            u8 *pInput = mInputData;
            if (*pInput == 0xEE)
            {
                s16 offset;
                s16 rawframes;

                ENDIAN::PutUB(offset, *reinterpret_cast<u16 *>(mInputData + 1));
                mInputData += 2;
                ENDIAN::PutUB(rawframes, *reinterpret_cast<u16 *>(mInputData + 1));
                mInputData += 2;

                f32 *pDecoded = mDecoder.mpDecodedFrame + (mDecodedCount - offset);
                if (mDecoder.mucChannelCount == 2)
                {
                    for (s32 i = 0; i < rawframes; ++i)
                    {
                        s16 temp;
                        ENDIAN::PutUB(temp, *reinterpret_cast<u16 *>(mInputData + 1));
                        pDecoded[0] = temp;
                        ENDIAN::PutUB(temp, *reinterpret_cast<u16 *>(mInputData + 3));
                        pDecoded[576] = temp;
                        mInputData += 4;
                        ++pDecoded;
                    }
                }
                else
                {
                    for (s32 i = 0; i < rawframes; ++i)
                    {
                        s16 temp;
                        ENDIAN::PutUB(temp, *reinterpret_cast<u16 *>(mInputData + 1));
                        mInputData += 2;
                        *pDecoded++ = temp;
                    }
                }

                mInputData = pInput + rawframes * mDecoder.mucChannelCount * 2 + 5;
                mInputSize -= rawframes * mDecoder.mucChannelCount * 2 + 5;
            }
        }

        if (mLatency > 0)
        {
            if (mLatency < mDecodedCount)
            {
                mDecodedStart += mLatency;
                mDecodedCount -= mLatency;
                mLatency = 0;
            }
            else
            {
                mLatency -= mDecodedCount;
                mDecodedCount = 0;
            }
        }

        if (mDecodedCount > 0)
        {
            const s32 count = mDecodedCount > numSamples ? numSamples : mDecodedCount;

            for (s32 ch = 0; ch < mDecoder.mucChannelCount; ++ch)
                Coda::gpMemCpy(pDstBuf[ch] + samplesDecoded, mDecoder.mpDecodedFrame + (ch * 576 + mDecodedStart), count * sizeof(f32));

            mDecodedStart += count;
            mDecodedCount -= count;
            if (mMaxSamples >= 0)
                mMaxSamples -= count;
            samplesDecoded += count;
            numSamples -= count;
        }
    }

    return samplesDecoded;
}

} // namespace Snd
