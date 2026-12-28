#pragma once

#include "rw/audio/core/Decoder.h"

namespace rw
{
namespace audio
{
namespace core
{

// The decoder delay in samples of an MPEG audio layer, by layer number (X360 audio PDB; ARTIST 0x821591B4).
static const int MPEG_AUDIO_LAYER_LATENCY[4] = { 0, 481, 481, 1105 };

class EALayer3Core;

// The EALayer3 decoders' shared base (PDB sizeof 0x58), followed by an inline table of core pointers: one core per channel pair,
// a mono one for an odd last channel.
class EaLayer3DecBase : public Decoder
{
public:
    // ARTIST 0x82B92E60
    static u32 GetSize(u32 numChannels, u32 *pAlignment);
    // ARTIST 0x82B953A0
    static bool CreateInstance(Decoder *pDecoder, char version);
    // ARTIST 0x82B8AB50
    static void ReleaseEvent(Decoder *pDecoder);
    // ARTIST 0x82B95800
    static s32 DecodeEvent(Decoder *pDecoder, DecoderBuffer *pSampleBuffer, s32 numSamples);

private:
    void Reset()
    {
        mSkipSamples = 0;
        mNewFeed = true;
        mLatency = MPEG_AUDIO_LAYER_LATENCY[3];
    }

    // ARTIST 0x82B94B70
    void SkipBlocks();
    // ARTIST 0x82B94CC8
    void DecodePcm(f32 **ppDst, void *pSrc, s32 numChannels, s32 numSamples);
    // ARTIST 0x82B94DA8
    s32 DecodeSpecialBlock(u8 *pSrc, f32 **ppOutputSamples, EALayer3Core *pEALayer3CoreDecoder);
    // ARTIST 0x82B954D8
    s32 DecodeGranule(u8 *pSrc, f32 **ppOutputSamples, EALayer3Core *pEALayer3CoreDecoder, s32 *pFramesDecoded,
                      s32 *pLatencyConsumed, s32 *pSkipConsumed, s32 numChannels);

    EALayer3Core *mpLoadedEALayer3Core; // 0x34
    u8 *mpEncodedSample;              // 0x38
    EALayer3Core **mppEaLayer3Core;    // 0x3C
    s32 mRemainingSamples;            // 0x40
    s32 mTotalChannels;               // 0x44
    s32 mNumEaLayer3CoreInstances;    // 0x48
    s32 mLatency;                     // 0x4C
    s32 mSkipSamples;                 // 0x50
    char mVersion;                    // 0x54
    bool mNewFeed;                    // 0x55
};

class EaLayer31Dec : public EaLayer3DecBase
{
public:
    static bool CreateInstanceEvent(Decoder *pDecoder);
};

class EaLayer32PcmDec : public EaLayer3DecBase
{
public:
    static bool CreateInstanceEvent(Decoder *pDecoder);
};

// The older EALayer3 decoder over HELPER_CEALayer3DecF (PDB sizeof 0x40).
class EaLayer3Dec : public Decoder
{
public:
    // ARTIST 0x82B920A8
    static u32 GetSize(u32 numChannels, u32 *pAlignment);
    // ARTIST 0x82B94418
    static bool CreateInstanceEvent(Decoder *pDecoder);
    // ARTIST 0x82B96830
    static void ReleaseEvent(Decoder *pDecoder);
    // ARTIST 0x82B96200
    static s32 DecodeEvent(Decoder *pDecoder, DecoderBuffer *pSampleBuffer, s32 numSamples);

private:
    void Reset();

    void *mpHelperDecoder;            // 0x34
    u8 *mpEncodedSample;              // 0x38
    s32 mRemainingSamples;            // 0x3C
};

} // namespace core
} // namespace audio
} // namespace rw
