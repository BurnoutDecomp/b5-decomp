// =====================================================================================
// rw::audio::core::EaLayer32Block -- EA-Layer-3 v2 block-header parse + usable-sample
// query.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   GetUsableSamples @0x82B8ABD0
//   Read             @0x82B94E88
// The PowerPC asm is authoritative; no DWARF layout and no prior source exist.
// Bodies are store-for-store equivalents of the asm. Read() assembles its header from
// individual byte loads (lbz) into big-endian 16- and 32-bit words on a big-endian
// target; that byte assembly is reproduced explicitly here so the parse is correct
// independent of host endianness (the X360 `lhz`/`lwz` after the byte stores read the
// bytes back most-significant-first). See EaLayer32Block.h for the layout description.
// =====================================================================================

#include "rw/audio/core/decoders/EaLayer32Block.h"

namespace rw
{
namespace audio
{
namespace core
{

// ---------------------------------------------------------------------------
// EaLayer32Block::GetUsableSamples @ 0x82B8ABD0
//
// r3/r11=this. Branch on mBlockOffsetMode (0x1C). The default yield is 576 (one granule).
//   mBlockOffsetMode == 0 : 576 - mOffsetSamples, but if mGranuleOffset == 0 the block is empty -> mPcmSamples
//   mBlockOffsetMode == 1 : 576,                but if mGranuleOffset == 0                       -> mPcmSamples
//   mBlockOffsetMode == 2 : if mGranuleOffset == 0 -> 2 * mPcmSamples, else 576
//   mBlockOffsetMode >= 3 : 576
// ---------------------------------------------------------------------------
s32 EaLayer32Block::GetUsableSamples()
{
    s32 result = 576;

    switch (mBlockOffsetMode)
    {
    case 0:
        result = 576 - mOffsetSamples;
        if (mGranuleOffset == 0)
            result = mPcmSamples;
        break;
    case 1:
        if (mGranuleOffset == 0)
            result = mPcmSamples;
        break;
    case 2:
        if (mGranuleOffset == 0)
            result = 2 * mPcmSamples;
        break;
    }
    return result;
}

// ---------------------------------------------------------------------------
// EaLayer32Block::Read @ 0x82B94E88
//
// r3/r11=this, r4=pData (byte-addressed). The first two bytes form a big-endian 16-bit
// header `hdr16`:
//   mNumChannels = ((hdr16 >> 14) & 1) + 1
//   result     = hdr16 & 0xFFF
// Bit 15 (the sign bit of the signed short) selects the form:
//   set   -> long form: bytes 2..5 form a big-endian 32-bit `hdr32`:
//              mBlockOffsetMode      = (hdr32 >> 30) & 3
//              mOffsetSamples= (hdr32 >> 20) & 0x3FF
//              mGranuleSize= hdr32        & 0x3FF
//              mPcmSamples = (hdr32 >> 10) & 0x3FF
//              mGranuleOffset     = (mGranuleSize > 0) ? 6 : 0
//              mPcmDataOffset= mGranuleSize + 6
//   clear -> short form:
//              mPcmSamples = mOffsetSamples = mBlockOffsetMode = 0
//              mGranuleSize= result - 2
//              mGranuleOffset     = 2
//              mPcmDataOffset= result - 2
// ---------------------------------------------------------------------------
s32 EaLayer32Block::Read(const s16* pData)
{
    const u8* p = reinterpret_cast<const u8*>(pData);

    u16 lsHeader;
    u8* pHeader = reinterpret_cast<u8*>(&lsHeader);
    pHeader[0] = p[0];
    pHeader[1] = p[1];

    const s32 liHeaderValue = static_cast<s16>(lsHeader);
    s32 result = liHeaderValue & 0xFFF;
    mNumChannels = ((liHeaderValue >> 14) & 1) + 1;

    s32 nextOffset = 0;

    // Bit 15 set == negative signed short == long form.
    if (lsHeader & 0x8000)
    {
        s32 liHeader;
        u8* pLong = reinterpret_cast<u8*>(&liHeader);
        pLong[0] = p[2];
        pLong[1] = p[3];
        pLong[2] = p[4];
        pLong[3] = p[5];
        mGranuleOffset = 0;

        mBlockOffsetMode = (liHeader >> 30) & 3;
        mOffsetSamples = (liHeader >> 20) & 0x3FF;
        s32 granuleLen = liHeader & 0x3FF;
        mGranuleSize = granuleLen;
        mPcmSamples = (liHeader >> 10) & 0x3FF;

        if (granuleLen > 0)
            mGranuleOffset = 6;
        nextOffset = granuleLen + 6;
    }
    else
    {
        mPcmSamples = 0;
        mOffsetSamples = 0;
        mBlockOffsetMode = 0;
        mGranuleSize = static_cast<u32>(result - 2);
        mGranuleOffset = 2;
    }

    mPcmDataOffset = static_cast<u32>(nextOffset);
    return result;
}

} // namespace core
} // namespace audio
} // namespace rw
