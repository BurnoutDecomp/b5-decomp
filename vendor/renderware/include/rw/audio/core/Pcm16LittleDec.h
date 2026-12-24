#pragma once

// rw::audio::core::Pcm16LittleDec: the 16-bit little-endian PCM decoder (X360 audio PDB class, sizeof 0x3C; ARTIST descriptor
// 0x82F8A50C, GUID 'P6L0').

#include "rw/audio/core/Decoder.h"

namespace rw
{
namespace audio
{
namespace core
{

struct DecoderDesc;

class Pcm16LittleDec : public Decoder
{
public:
    static DecoderDesc *GetDecoderDesc();
    // ARTIST 0x82B95BE0
    static s32 DecodeEvent(Decoder *pDecoder, DecoderBuffer *pSampleBuffer, s32 numSamples);

private:
    static u32 GetSize(u32 numChannels, u32 *pAlignment);
    static bool CreateInstanceEvent(Decoder *pDecoder);

    void Reset()
    {
        mpSrc = 0;
        mRemainingSamples = 0;
    }

    static DecoderDesc sDecoderDesc; // ARTIST 0x82F8A50C

    u32 mpSrc;                       // 0x34
    s32 mRemainingSamples;           // 0x38
};

} // namespace core
} // namespace audio
} // namespace rw
