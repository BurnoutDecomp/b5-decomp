#pragma once

// rw/core/base/endianswap.h -- RenderWare's in-place byte-order swaps for serialised data. The console is big-endian and so
// is the data it loads, so every swap is empty in this build: DecFIGS gives the arithmetic overloads and the array form
// unnamed parameters, and the PS3 bodies of the callers hold no instruction for any of them (StreetData::FixDown 0x80EEC4
// keeps only the bare element walks). The resource FixUp / FixDown bodies still call them, field by field.
//
// DecFIGS DWARF (SDKs/EATech/include/cmn/rw/core/base/endianswap.h): :206 / :211 / :216 / :221 / :226 / :231 / :236 are the
// arithmetic overloads, :257 the pointer form, :263 the array form.

#include "types.hpp"

namespace rw
{
    // endianswap.h:206-236
    inline void EndianSwap(int16_t&) {}
    inline void EndianSwap(uint16_t&) {}
    inline void EndianSwap(int32_t&) {}
    inline void EndianSwap(uint32_t&) {}
    inline void EndianSwap(f32&) {}
    inline void EndianSwap(int64_t&) {}
    inline void EndianSwap(uint64_t&) {}

    // endianswap.h:257 -- a serialised pointer is a 32-bit offset.
    template <typename T>
    inline void EndianSwap(T*& ptr)
    {
        EndianSwap(reinterpret_cast<uint32_t&>(ptr));
    }

    // endianswap.h:263
    template <typename T>
    inline void EndianSwapArray(T*, uint32_t) {}
}
