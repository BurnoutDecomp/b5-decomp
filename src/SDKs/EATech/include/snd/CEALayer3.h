#pragma once

// Snd::CEALayer3: the SND API's EALayer3 decoder core over one mono or stereo stream (sizeof 0x1BC; layout, names and
// signatures from the X360 audio PDB). Its bit readers are the twins of rw::audio::core::EALayer3Core's.

#include "CMpegLayer3Base.h"

namespace Snd
{

// The frame's side information a decoder keeps on its stack while decoding (PDB sizeof 0x0C, both).
struct Layer3SideInfo
{
    u32 mainDataBegin;         // +0x00
    struct
    {
        u8 scfsi[4];
    } ch[2];                   // +0x04
};

struct Layer3Temp
{
    Layer3SideInfo sideInfo;   // +0x00
};

class CEALayer3 : public CMpegLayer3Base
{
protected:
    // PDB: LoadBitRegister and sNumSfbBlock are CMpegBase's, slen is CMpegLayer3Base's; they stay here until those headers
    // take them.
    static const char slen[2][16];           // ARTIST 0x8214D698
    static const u8 sNumSfbBlock[6][3][4];   // ARTIST 0x8214D6B8

    // Refill the accumulator to at least 24 bits (inlined in GetSideInfo 0x82B74D40).
    void LoadBitRegister()
    {
        while (miBitsAvailable < 24)
        {
            muBitBuffer |= static_cast<u32>(*mpBitPointer++) << (24 - miBitsAvailable);
            miBitsAvailable += 8;
        }
    }

    // Inlined everywhere in ARTIST: a zero length reads nothing. Returns int here (PDB; no 16-bit truncation at 0x82B752CC).
    s32 GetBitsSafely(s32 n)
    {
        if (n == 0)
            return 0;
        else
            return GetBits(n);
    }

    // ARTIST 0x82B74D40
    bool GetSideInfo(u32 gr);
    // ARTIST 0x82B75230
    void GetScaleFactors(s32 ch, s32 gr);
    // ARTIST 0x82B75B18
    void GetLsfScaleData(s32 ch, s32 gr, u8 *scaleFacBuf);
    // ARTIST 0x82B75DA8
    void GetLsfScaleFactors(s32 ch, s32 gr);

    f32 *mpDecodedFrame;                     // +0x1B8
};

} // namespace Snd
