#pragma once

// rw::audio::core::HELPER_CEALayer3DecF: the older EALayer3 sample decoder, one HELPER_CEALayer3 per channel pair (layouts, names
// and signatures from the X360 audio PDB).

#include "rw/audio/core/HELPER_CEALayer3.h"
#include "rw/audio/core/Decoder.h" // DecoderBuffer

namespace rw
{
namespace audio
{
namespace core
{

// One channel pair's decoder, what is left of its last granule and the uncompressed samples that replace part of it.
class EaLayer3DecoderInstance
{
public:
    EaLayer3DecoderInstance() {}

    HELPER_CEALayer3 mDecoder;                       // 0x000
    s32 mDecodedCount;                               // 0x1D4
    s32 mDecodedStart;                               // 0x1D8
    s32 mLatency;                                    // 0x1DC
    bool mReset;                                     // 0x1E0
    f32 *mpRawIntData;                               // 0x1E4
    s32 mRawSamples;                                 // 0x1E8
    s32 mRawOffset;                                  // 0x1EC
    s32 mRawSamplesConsumed;                         // 0x1F0
};

class HELPER_CEALayer3DecF
{
public:
    // ARTIST 0x82B920B8
    HELPER_CEALayer3DecF();
    // ARTIST 0x82B96308
    ~HELPER_CEALayer3DecF();

    // ARTIST 0x82B95CF8
    s32 Feed(void *pSampleData, s32 numSamples, s32 numChannels);
    // ARTIST 0x82B94960
    s32 Decode(DecoderBuffer *pSampleBuffer, s32 *pSamplesDecoded);
    // ARTIST 0x82B86048
    void Reset();

private:
    // ARTIST 0x82B94478
    s32 DecodeGranules(f32 *dstArray1, f32 *dstArray2, s32 decoderIndex, s32 granuleCount, s32 *framesDecoded);

    u8 *mInputData;                                  // 0x00
    s32 mMaxSamples;                                 // 0x04
    s32 mNumChannels;                                // 0x08
    f32 **mppResidueArrays;                          // 0x0C
    s32 mResidueArrayInstances;                      // 0x10
    EaLayer3DecoderInstance *pDecoderInstanceArray;  // 0x14
    s32 decoderInstanceCount;                        // 0x18
};

} // namespace core
} // namespace audio
} // namespace rw
