// =====================================================================================
// rw::audio::core::Unpack0 -- "format 0" variable-length integer decoders.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   UnpackInt32  @0x82B6B818
//   UnpackUInt32 @0x82B8F460
// The PowerPC asm is authoritative; no LegacySrc reference source and no DWARF exist.
// Bodies are store-for-store equivalents of the IDA pseudocode, which mirrors the
// asm exactly (the asm's `srawi` arithmetic shifts map to signed `>> 1`; `rlwinm`
// rotate-and-mask fields map to the shown shift/mask expressions; `clrlslwi`,
// `clrrwi`, `rotlwi` likewise). See Unpack0.h for the encoding description.
// =====================================================================================

#include "rw/audio/core/Unpack0.h"

namespace rw
{
namespace audio
{
namespace core
{

namespace
{
// PPC rotate-left-word-by-N (the asm's `rotlwi r,r,8` / IDA __ROL4__).
inline unsigned int Rol4(unsigned int v, unsigned int n)
{
    return (v << n) | (v >> (32u - n));
}
} // namespace

// ---------------------------------------------------------------------------
// Unpack0::UnpackInt32 @ 0x82B6B818  (SIGNED, zig-zag low-bit sign)
//
// Faithful to IDA pseudocode: r3=src, r4=pOut. v3 holds the sign bit, v5 the
// (still-positive) magnitude; at LABEL_11 the sign bit flips the value via
// -1 - v5. The arithmetic shifts (srawi) are signed `>> 1`.
// ---------------------------------------------------------------------------
int Unpack0::UnpackInt32(const unsigned char* src, unsigned int* pOut)
{
    // ARTIST 0x82B6B820..0x82B6B8A0 compares the lead byte signed (cmpwi) and shifts the
    // assembled payload arithmetically (srawi); the 3- and 4-byte arms share the sign and
    // the 0x1860 bias (0x82B6B8DC), the 4-byte arm adds 0x60000 first (addis r11,r11,6).
    int sign = 0;
    int value;
    int bytes;
    const int lead = src[0];
    if (lead < 0xC0)
    {
        value = lead >> 1;
        sign = lead & 1;
        bytes = 1;
    }
    else if (lead < 0xF0)
    {
        const int b1 = src[1];
        bytes = 2;
        sign = b1 & 1;
        value = ((((lead << 8) | b1) >> 1) & 0xFFFF9FFF) + 0x60;
    }
    else if (lead < 0xFC)
    {
        const int b2 = src[2];
        bytes = 3;
        value = (((((src[1] | (lead << 8)) << 8) & 0xFF0FFFFF) | b2) >> 1) + 0x1860;
        sign = b2 & 1;
    }
    else if (lead < 0xFF)
    {
        const int b3 = src[3];
        bytes = 4;
        value = ((((((lead << 16) & 0x30000) | (((src[1] << 8) | src[2]) & 0x3FFFF)) << 8) | (b3 & ~1)) >> 1)
              + 0x60000 + 0x1860;
        sign = b3 & 1;
    }
    else
    {
        bytes = 5;
        value = (((((src[1] << 8) | src[2]) << 8) | src[3]) << 8) | src[4];
    }

    if (sign)
        value = -1 - value;
    *pOut = static_cast<unsigned int>(value);
    return bytes;
}

// ---------------------------------------------------------------------------
// Unpack0::UnpackUInt32 @ 0x82B8F460  (UNSIGNED)
//
// Faithful to IDA pseudocode: r3=src, r4=pOut. No sign handling; the decoded
// value (v3) is written straight to *pOut.
// ---------------------------------------------------------------------------
int Unpack0::UnpackUInt32(const unsigned char* a1, unsigned int* a2)
{
    unsigned int v3;   // r10
    int result;        // r3
    int v5;            // r9
    int v6;            // r8

    v3 = *a1;
    if (v3 >= 0xC0)
    {
        if (*a1 >= 0xF0u)
        {
            if (*a1 >= 0xFCu)
            {
                if (*a1 == 255)
                {
                    result = 5;
                    v3 = ((((Rol4(a1[1], 8) | a1[2]) << 8) | a1[3]) << 8) | a1[4];
                }
                else
                {
                    v6 = a1[2];
                    result = 4;
                    v3 = ((((Rol4(a1[1], 8) | v6) << 8) | a1[3]) & 0x3FFFFFF
                          | (v3 << 24) & 0x3000000) + 798912;
                }
            }
            else
            {
                v5 = a1[1];
                result = 3;
                v3 = ((((v5 | (v3 << 8)) << 8) | a1[2]) & 0xFF0FFFFF) + 12480;
            }
        }
        else
        {
            result = 2;
            v3 = ((a1[1] | (v3 << 8)) & 0xFFFF3FFF) + 192;
        }
    }
    else
    {
        result = 1;
    }
    *a2 = v3;
    return result;
}

} // namespace core
} // namespace audio
} // namespace rw
