#pragma once

// rw::audio::core::HELPER_CEALayer3: the older EALayer3 decoder's core over one mono or stereo stream (sizeof 0x1D4; layout,
// names and signatures from the X360 audio PDB).

#include "rw/audio/core/HELPER_CMpegLayer3Base.h"

namespace rw
{
namespace audio
{
namespace core
{

class HELPER_CEALayer3 : public HELPER_CMpegLayer3Base
{
public:
    HELPER_CEALayer3()
    {
        mpDecodedFrame = 0;
    }
    // ARTIST 0x82B94AC8
    virtual ~HELPER_CEALayer3();

    // ARTIST 0x82B88650
    virtual s32 ProcessHeader(u32 hdr);
    // ARTIST 0x82B88718
    virtual s32 Open(void *mybuf, s32 filesize);
    // ARTIST 0x82B92D30
    virtual s32 Decode();

protected:
    // Inlined everywhere in ARTIST: a zero length reads nothing.
    s16 GetBitsSafely(s32 n)
    {
        if (n == 0)
            return 0;
        else
            return static_cast<s16>(GetBits(n));
    }

    // ARTIST 0x82B87358
    bool GetSideInfo(u32 gr);
    // ARTIST 0x82B87850
    void GetScaleFactors(s32 ch, s32 gr);
    // ARTIST 0x82B88228
    void GetLsfScaleData(s32 ch, s32 gr, u8 *scaleFacBuf);
    // ARTIST 0x82B884D0
    void GetLsfScaleFactors(s32 ch, s32 gr);
    // ARTIST 0x82B92218
    void DecodeHuffman(s32 ch, s32 gr, f32 *output, s32 part2_start);
    // ARTIST 0x82B92940
    s32 DecodeMono(f32 *pOutputSamples);
    // ARTIST 0x82B92AF0
    s32 DecodeStereo(f32 *pOutputSamples);

public:
    f32 *mpDecodedFrame;                             // 0x1D0
};

} // namespace core
} // namespace audio
} // namespace rw
