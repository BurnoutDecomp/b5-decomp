#include "types.hpp"
#include "GameShared/GameClasses/Numeric/CgsVPUConstantInitializers.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNumeric::CreateFloatVector   @ 0x8289CE20 (DWARF CgsVPUConstantInitializers.cpp:94)
//   CgsNumeric::CreateIntegerVector @ 0x8289CDE0 (DWARF CgsVPUConstantInitializers.cpp:39)
//
// Two helpers that assemble a 128-bit VMX register from scalar arguments by storing the scalars
// to a 16-byte stack slot and reloading it with lvx128 into v1, the return register: DWARF
// declares both as returning `VectorIntrinsicUnion::VectorIntrinsic`.
//
//   CreateFloatVector:   stfs f1 to all four lanes, then lvx128 v1  -> splat(f1)
//   CreateIntegerVector: stw  r3,r4,r5,r6 to the four lanes         -> pack(r3..r6)

namespace CgsNumeric
{
    VectorIntrinsic CreateIntegerVector(u32 luX, u32 luY, u32 luZ, u32 luW)
    {
        rw::math::vpu::detail::VectorIntrinsicUnion result;
        result.scalarUInt[0] = luX;
        result.scalarUInt[1] = luY;
        result.scalarUInt[2] = luZ;
        result.scalarUInt[3] = luW;
        return result.vector;
    }

    // DWARF :59 (declared by the header; ARTIST keeps no copy). Same body as the integer form.
    VectorIntrinsic CreateFloatVector(f32 lfX, f32 lfY, f32 lfZ, f32 lfW)
    {
        rw::math::vpu::detail::VectorIntrinsicUnion result;
        result.scalarFloat[0] = lfX;
        result.scalarFloat[1] = lfY;
        result.scalarFloat[2] = lfZ;
        result.scalarFloat[3] = lfW;
        return result.vector;
    }

    // @ 0x8289CE00 (DWARF :79, no local).
    VectorIntrinsic CreateIntegerVector(u32 luValue)
    {
        return CreateIntegerVector(luValue, luValue, luValue, luValue);
    }

    // @ 0x8289CE20 (DWARF :94, no local).
    VectorIntrinsic CreateFloatVector(f32 lfValue)
    {
        return CreateFloatVector(lfValue, lfValue, lfValue, lfValue);
    }

    // DWARF :119. One lvx / vperm select byte per argument, five bits each (PS3 0xC2E964). ARTIST expands it in
    // CreateSwizzlePermuteVector.
    VectorIntrinsic CreatePermuteVector(u32 lu0, u32 lu1, u32 lu2, u32 lu3, u32 lu4, u32 lu5, u32 lu6, u32 lu7,
                                        u32 lu8, u32 lu9, u32 lu10, u32 lu11, u32 lu12, u32 lu13, u32 lu14, u32 lu15)
    {
        return CreateIntegerVector(
            ((lu0 & 0x1F) << 24) | ((lu1 & 0x1F) << 16) | ((lu2 & 0x1F) << 8) | (lu3 & 0x1F),
            ((lu4 & 0x1F) << 24) | ((lu5 & 0x1F) << 16) | ((lu6 & 0x1F) << 8) | (lu7 & 0x1F),
            ((lu8 & 0x1F) << 24) | ((lu9 & 0x1F) << 16) | ((lu10 & 0x1F) << 8) | (lu11 & 0x1F),
            ((lu12 & 0x1F) << 24) | ((lu13 & 0x1F) << 16) | ((lu14 & 0x1F) << 8) | (lu15 & 0x1F));
    }

    // @ 0x8289CE40 (DWARF :145, locals :147 .. :150): the four bytes of each selected word.
    VectorIntrinsic CreateSwizzlePermuteVector(u32 luXSrc, u32 luYSrc, u32 luZSrc, u32 luWSrc)
    {
        u32 lu4X = luXSrc * 4;
        u32 lu4Y = luYSrc * 4;
        u32 lu4Z = luZSrc * 4;
        u32 lu4W = luWSrc * 4;

        return CreatePermuteVector(lu4X, lu4X + 1, lu4X + 2, lu4X + 3,
                                   lu4Y, lu4Y + 1, lu4Y + 2, lu4Y + 3,
                                   lu4Z, lu4Z + 1, lu4Z + 2, lu4Z + 3,
                                   lu4W, lu4W + 1, lu4W + 2, lu4W + 3);
    }

    // DWARF :119. ARTIST has no copy of its own: 0x8289CE40 holds it inline. One byte index per argument, packed big-endian.
    VectorIntrinsic CreatePermuteVector(u32 lu0, u32 lu1, u32 lu2, u32 lu3, u32 lu4, u32 lu5, u32 lu6, u32 lu7,
                                        u32 lu8, u32 lu9, u32 lu10, u32 lu11, u32 lu12, u32 lu13, u32 lu14, u32 lu15)
    {
        return CreateIntegerVector(((lu0 & 0x1F) << 24) | ((lu1 & 0x1F) << 16) | ((lu2 & 0x1F) << 8) | (lu3 & 0x1F),
                                   ((lu4 & 0x1F) << 24) | ((lu5 & 0x1F) << 16) | ((lu6 & 0x1F) << 8) | (lu7 & 0x1F),
                                   ((lu8 & 0x1F) << 24) | ((lu9 & 0x1F) << 16) | ((lu10 & 0x1F) << 8) | (lu11 & 0x1F),
                                   ((lu12 & 0x1F) << 24) | ((lu13 & 0x1F) << 16) | ((lu14 & 0x1F) << 8) | (lu15 & 0x1F));
    }

    // DWARF :145, ARTIST 0x8289CE40: the vperm control that picks one word of the two source vectors per lane.
    VectorIntrinsic CreateSwizzlePermuteVector(u32 luXSrc, u32 luYSrc, u32 luZSrc, u32 luWSrc)
    {
        const u32 lu4X = luXSrc * 4;
        const u32 lu4Y = luYSrc * 4;
        const u32 lu4Z = luZSrc * 4;
        const u32 lu4W = luWSrc * 4;

        return CreatePermuteVector(lu4X, lu4X + 1, lu4X + 2, lu4X + 3,
                                   lu4Y, lu4Y + 1, lu4Y + 2, lu4Y + 3,
                                   lu4Z, lu4Z + 1, lu4Z + 2, lu4Z + 3,
                                   lu4W, lu4W + 1, lu4W + 2, lu4W + 3);
    }
}
