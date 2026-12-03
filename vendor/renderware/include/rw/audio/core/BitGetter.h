#pragma once

// =====================================================================================
// rw::audio::core::BitGetter -- a big-endian (MSB-first) bit cursor over a byte buffer,
// used by the EARenderWare "rwaudio" packed-stream header readers (it feeds
// SndPlayer1::UnpackHeader / SndPlayer1::GetFileInfo and the CgsStreamMod header path).
//
// ARTIST GetBits at 0x82680460 establishes cursor behavior. The Xbox 360
// audio PDB and MAP identify the class layout and its three member methods.
//
// LAYOUT (grounded in the asm: r8=this, `lwz r6,0(r8)` / `lwz r10,4(r8)`):
//   +0x00  mpBitBuffer   -- base byte pointer of the bit stream (loaded as a byte via lbzx)
//   +0x04  mBitPosition  -- absolute bit cursor; byte index = mBitPosition >> 3,
//                       in-byte bit offset (from the MSB) = mBitPosition & 7
//
// GetBits(n) returns the next `n` bits as an unsigned integer, MSB-first, advancing the
// cursor by `n`. It coalesces across byte boundaries one byte-fragment at a time:
// each step takes min(n_remaining, 8 - (bitPos&7)) bits from the current byte, shifts
// them into the low end of the accumulator, and repeats. n==0 returns 0 and consumes
// nothing.
// =====================================================================================

#include "types.hpp" // u8, u32

namespace rw
{
namespace audio
{
namespace core
{

class BitGetter
{
public:
    // @ 0x82680460 -- read `numBits` bits (MSB-first) starting at the current cursor,
    // advance the cursor by `numBits`, and return them right-justified. numBits==0 -> 0.
    // Header-inline like its neighbours: the X360 audio MAP lists it as an inline COMDAT,
    // DecFIGS emits its body (four unsigned locals) in the BrnSoundUnity compile unit, and
    // ARTIST's only copy, 0x82680460, sits in the game's sound code; the reference header
    // (bitgetter.h:46) defines it in the class.
    u32 GetBits(u32 numBits)
    {
        u32 val = 0;
        while (numBits)
        {
            const u32 index = mBitPosition >> 3;
            const u32 bitpos = mBitPosition & 7;
            u32 nbits = 8u - bitpos;
            if (nbits > numBits)
                nbits = numBits;
            // ARTIST narrows this right shift to a byte at 0x826804AC.
            val = (val << nbits) |
                  ((mpBitBuffer[index] >> static_cast<u8>(8u - nbits - bitpos)) & ((1u << nbits) - 1u));
            numBits -= nbits;
            mBitPosition += nbits;
        }
        return val;
    }

    void SetBitBuffer(void *apBuffer)
    {
        mpBitBuffer = static_cast<u8 *>(apBuffer);
        mBitPosition = 0;
    }

    u32 GetBitPosition()
    {
        return mBitPosition;
    }

private:

    u8 *mpBitBuffer; // +0x00 -- base of the bit stream
    u32 mBitPosition;      // +0x04 -- absolute bit cursor (bit index from mpBitBuffer)
};

} // namespace core
} // namespace audio
} // namespace rw
