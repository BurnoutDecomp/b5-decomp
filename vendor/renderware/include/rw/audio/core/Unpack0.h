#pragma once

// =====================================================================================
// rw::audio::core::Unpack0 -- the "format 0" variable-length integer decoder used by the
// EARenderWare "rwaudio" packed-stream readers (PackedColumnReader, EaXmaDec).
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm of
//   Unpack0::UnpackInt32  @0x82B6B818   (zig-zag SIGNED decode)
//   Unpack0::UnpackUInt32 @0x82B8F460   (UNSIGNED decode)
// is authoritative. No LegacySrc reference source and no DecFIGS DWARF exist for this TU.
// Sibling to the committed rw::audio::core homes (PlugIn, Iir2, ...).
//
// ENCODING. A prefix-length varint keyed off the first byte src[0]:
//   src[0] < 0xC0 : 1 byte  -- 7-bit  payload, base 0
//   src[0] < 0xF0 : 2 bytes -- 13-bit payload, base 0xC0   (unsigned) / 96 (signed)
//   src[0] < 0xFC : 3 bytes -- 20-bit payload, base 0x30C0 (unsigned) / 6240 (signed)
//   src[0] < 0xFF : 4 bytes -- 26-bit payload, base 0xC30C0(unsigned)/393216(signed)
//   src[0] ==0xFF : 5 bytes -- full 32-bit payload (bytes 1..4), no base
// Each returns the number of bytes consumed (1..5) and writes the decoded value to
// *pOut. The SIGNED form (UnpackInt32) carries the sign in the payload's low bit
// (a zig-zag-style mapping): the payload is arithmetic-shifted right by 1, and if the
// low bit was set the result is bit-inverted (value = -1 - value).
// =====================================================================================

#include "types.hpp" // u8, u32, s32 / u32

namespace rw
{
namespace audio
{
namespace core
{

// FLAG (rwaudio PDB reconcile): PDB confirms `class rw::audio::core::Unpack0 [sizeof = 1] {}`
// -- empty (static-only) class, zero data members. Type name + stateless shape match; nothing to rename.
class Unpack0
{
public:
    // @ 0x82B6B818 -- decode a SIGNED 32-bit value from `pSrcBuffer`, write it to `*pSymbol`,
    // return the number of bytes consumed (1..5). Sign lives in the payload low bit.
    static int UnpackInt32(void *pSrcBuffer, int *pSymbol);

    // @ 0x82B8F460 -- decode an UNSIGNED 32-bit value from `pSrcBuffer`, write it to `*pSymbol`,
    // return the number of bytes consumed (1..5).
    static int UnpackUInt32(void *pSrcBuffer, u32 *pSymbol);

private:
    // Named in the audio PDB. ARTIST clears the prefix bits with them (0x82B8F490, 0x82B8F4C0, 0x82B8F4F8).
    static const int MASK_2 = ~0xC000;
    static const int MASK_3 = ~0xF00000;
    static const int MASK_4 = ~0xFC000000;
};

// Audio PDB unpackint.h:58.
inline int Unpack0::UnpackInt32(void *pSrcBuffer, int *pSymbol)
{
    u8 *source = static_cast<u8 *>(pSrcBuffer);
    int sign = 0;
    int symbol;
    int bytes;
    const int lead = source[0];
    if (lead < 0xC0)
    {
        symbol = source[0] >> 1;
        sign = source[0] & 1;
        bytes = 1;
    }
    else if (lead < 0xF0)
    {
        const int byte1 = source[1];
        symbol = ((lead << 8) | byte1) & MASK_2;
        symbol = (symbol >> 1) + 0x60;
        sign = byte1 & 1;
        bytes = 2;
    }
    else if (lead < 0xFC)
    {
        const int byte1 = source[1];
        const int byte2 = source[2];
        symbol = ((((lead << 8) | byte1) << 8) | byte2) & MASK_3;
        symbol = (symbol >> 1) + 0x1860;
        sign = byte2 & 1;
        bytes = 3;
    }
    else if (lead < 0xFF)
    {
        const int byte1 = source[1];
        const int byte2 = source[2];
        const int byte3 = source[3];
        symbol = ((((((lead << 8) | byte1) << 8) | byte2) << 8) | byte3) & MASK_4;
        symbol = (symbol >> 1) + 0x61860;
        sign = byte3 & 1;
        bytes = 4;
    }
    else
    {
        symbol = (((((source[1] << 8) | source[2]) << 8) | source[3]) << 8) | source[4];
        bytes = 5;
    }

    if (sign)
        symbol = -1 - symbol;
    *pSymbol = symbol;
    return bytes;
}

// Audio PDB unpackint.h:139.
inline int Unpack0::UnpackUInt32(void *pSrcBuffer, u32 *pSymbol)
{
    u8 *source = static_cast<u8 *>(pSrcBuffer);
    u32 symbol;
    int bytes;
    const int lead = source[0];
    if (lead < 0xC0)
    {
        symbol = source[0];
        bytes = 1;
    }
    else if (lead < 0xF0)
    {
        symbol = (((source[0] << 8) | source[1]) & MASK_2) + 0xC0;
        bytes = 2;
    }
    else if (lead < 0xFC)
    {
        symbol = (((((source[0] << 8) | source[1]) << 8) | source[2]) & MASK_3) + 0x30C0;
        bytes = 3;
    }
    else if (lead < 0xFF)
    {
        symbol = (((((((source[0] << 8) | source[1]) << 8) | source[2]) << 8) | source[3]) & MASK_4) + 0xC30C0;
        bytes = 4;
    }
    else
    {
        symbol = (((((source[1] << 8) | source[2]) << 8) | source[3]) << 8) | source[4];
        bytes = 5;
    }

    *pSymbol = symbol;
    return bytes;
}

} // namespace core
} // namespace audio
} // namespace rw
