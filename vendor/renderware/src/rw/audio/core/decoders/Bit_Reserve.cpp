// =====================================================================================
// rw::audio::core::Bit_Reserve -- MSB-first bit reader for the Layer-3 Huffman decoder.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   hget1bit    @0x82B90408
//   rewindNbits @0x82B90460
// The PowerPC asm is authoritative; no DWARF layout and no prior source exist.
// Bodies are store-for-store equivalents of the asm (the `clrlwi r,r,21` masks map to
// & 0x7FF, `rotrwi r,r,8` of a byte to `<< 24`, `clrlwi. r,r,29` to & 7, `srwi r,r,3`
// to >> 3, `subfic r,r,0x20` to 32 - n). See Bit_Reserve.h for the layout description.
// =====================================================================================

#include "rw/audio/core/decoders/Bit_Reserve.h"

namespace rw
{
namespace audio
{
namespace core
{

// ---------------------------------------------------------------------------
// Bit_Reserve::hgetbits @ 0x82B90360
// ---------------------------------------------------------------------------
u32 Bit_Reserve::hgetbits(u32 N)
{
    u32 val = 0;

    while (N)
    {
        if (mCached == 0)
        {
            const u32 luRefill = static_cast<u32>(mBuffer[mOutPtr++ & (KU_BUFFER_BYTES - 1u)]) << 24;
            mCached = 8;
            mCacheData = luRefill;
        }

        if (N < mCached)
        {
            const u32 cacheData = mCacheData;
            mCached -= N;
            mCacheData <<= N;
            return (val << N) | (cacheData >> (32 - N));
        }

        val = (val << mCached) | (mCacheData >> (32 - mCached));
        N -= mCached;
        mCached = 0;
    }
    return val;
}

// ---------------------------------------------------------------------------
// Bit_Reserve::hget1bit @ 0x82B90408
//
// r3/r11=this. When mCached is 0, refill: load the byte at mBuffer[mOutPtr &
// 0x7FF], post-increment mOutPtr, set mCached = 8, and seat the byte in the high
// 8 bits of mCacheData (rotrwi r,r,8 on a 0..255 value == << 24). Then return the top bit
// (mCacheData >> 31), shift mCacheData left by one, and decrement mCached.
// FLAG (rwaudio PDB reconcile): member names per the X360 audio PDB.
// ---------------------------------------------------------------------------
u32 Bit_Reserve::hget1bit()
{
    if (mCached == 0)
    {
        const u32 luRefill = static_cast<u32>(mBuffer[mOutPtr++ & (KU_BUFFER_BYTES - 1u)]) << 24;
        mCached = 8;
        mCacheData = luRefill;
    }

    const u32 luResult = mCacheData >> 31;
    mCached -= 1;
    mCacheData <<= 1;
    return luResult;
}

// ---------------------------------------------------------------------------
// Bit_Reserve::rewindNbits @ 0x82B90460
//
// r3=this, r4=nBits. total = nBits + mCached; new mCached = total & 7;
// mOutPtr -= total >> 3. If the rewind did not land on a byte boundary (total & 7 !=
// 0), reload mCacheData from the byte just before the (masked) cursor, left-shifted so the
// remaining unconsumed bits sit at the top: mBuffer[(mOutPtr - 1) & 0x7FF] <<
// (32 - (total & 7)).
// ---------------------------------------------------------------------------
void Bit_Reserve::rewindNbits(s32 nBits)
{
    mCached += nBits;
    mOutPtr -= mCached >> 3;
    mCached &= 7;

    if (mCached)
    {
        mCacheData = static_cast<u32>(mBuffer[(mOutPtr - 1u) & 0x7FFu]) << (32u - mCached);
    }
}

} // namespace core
} // namespace audio
} // namespace rw
