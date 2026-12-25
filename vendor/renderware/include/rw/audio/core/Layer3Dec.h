#pragma once

// rw::audio::core::Layer3Dec: the MPEG Layer III sample decoder (PDB sizeof 0x2F30; layout, names and signatures from the X360
// audio PDB).

#include "rw/audio/core/CMpegLayer3Base.h"
#include "rw/audio/core/Decoder.h"
#include "rw/audio/core/decoders/Bit_Reserve.h"

namespace rw
{
namespace audio
{
namespace core
{

class Layer3Dec : public Decoder, private CMpegLayer3Base
{
public:
    // ARTIST 0x82B93F18
    explicit Layer3Dec(s32 numChannels);
    // ARTIST 0x82B93F88
    virtual ~Layer3Dec();

    // ARTIST 0x82B90350
    static u32 GetSize(u32 numChannels, u32 *pAlignment);
    // ARTIST 0x82B94030
    static bool CreateInstanceEvent(Decoder *pDecoder);
    // ARTIST 0x82B95070
    static s32 DecodeEvent(Decoder *pDecoder, DecoderBuffer *pSampleBuffer, s32 numSamples);

private:
    // ARTIST 0x82B94068
    s32 Open(void *mybuf, s32);
    // ARTIST 0x82B91DE0
    s32 OpenLayer();
    // ARTIST 0x82B919C0
    s32 Decode(f32 *pOutputSamples);
    // ARTIST 0x82B904A8
    bool GetSideInfo();
    // ARTIST 0x82B909C0
    void GetScaleFactors(u32 ch, u32 gr);
    // ARTIST 0x82B91018
    void GetLsfScaleData(s32 ch, s32 gr, u8 *scaleFacBuf);
    // ARTIST 0x82B912B8
    void GetLsfScaleFactors(s32 ch, s32 gr);
    // ARTIST 0x82B91440
    void DecodeHuffman(s32 ch, s32 gr, f32 *output, s32 part2_start);

    __declspec(align(16)) f32 mFrameBuf[2304];             // 0x0310
    Bit_Reserve br;                   // 0x2710
    u8 *mpEncodedSample;              // 0x2F20
    s32 mRemainingSamples;            // 0x2F24
    u8 mReset;                        // 0x2F28
};

} // namespace core
} // namespace audio
} // namespace rw
