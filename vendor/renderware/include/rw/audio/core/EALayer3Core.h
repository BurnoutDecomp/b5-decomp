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

class EALayer3Core : public CMpegLayer3Base
{
public:
    explicit EALayer3Core(s32 channels);
    virtual ~EALayer3Core() {}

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
