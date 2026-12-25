#pragma once

// rw::audio::core::EALayer3Core: one EALayer3 decoding core (a mono or stereo channel pair), sizeof 0x2DC.
// Names, signatures and the inline readers from the X360 audio PDB; the bodies from ARTIST (EALayer3Core.cpp).

#include "rw/audio/core/CMpegLayer3Base.h"

namespace rw
{
namespace audio
{
namespace core
{

// PDB sizeof 0x1B00.
struct EALayer3Temp
{
    f32 granule[3][576];
};

class EALayer3Core : public CMpegLayer3Base
{
public:
    explicit EALayer3Core(s32 channels);
    virtual ~EALayer3Core() {}

    // ARTIST 0x82B936A0
    s32 Open(void *mybuf, s32);
    // ARTIST 0x82B93718
    s32 Decode(f32 **ppOutputSamples);
    // ARTIST 0x82B8BF28
    s32 ProcessEALayer3Header(u32 hdr);

protected:
    // Inlined everywhere in ARTIST: a zero length reads nothing.
    s16 GetBitsSafely(s32 n)
    {
        if (n == 0)
            return 0;
        else
            return static_cast<s16>(GetBits(n));
    }

    // The stream position in bits, and the way back over n bits (PDB; inlined everywhere in ARTIST).
    u32 GetBitPos()
    {
        return (mpBitPointer - mpDataStart) * 8 - miBitsAvailable;
    }

    void RewindBits(s32 n)
    {
        miBitsAvailable += n;
        mpBitPointer -= static_cast<u32>(miBitsAvailable) >> 3;
        miBitsAvailable &= 7;
        if (miBitsAvailable)
            muBitBuffer = static_cast<u32>(mpBitPointer[-1]) << (32 - miBitsAvailable);
    }

    // ARTIST 0x82B92E80
    void DecodeHuffman(s32 ch, s32 gr, f32 *output, s32 part2_start);
    // ARTIST 0x82B8AC30
    bool GetSideInfo(u32 gr);
    // ARTIST 0x82B8B128
    void GetScaleFactors(s32 ch, s32 gr);
    // ARTIST 0x82B8BB00
    void GetLsfScaleData(s32 ch, s32 gr, u8 *scaleFacBuf);
    // ARTIST 0x82B8BDA8
    void GetLsfScaleFactors(s32 ch, s32 gr);
};

} // namespace core
} // namespace audio
} // namespace rw
