#pragma once

// rwmath vpl platform layer, Xenon (VMX128) bodies of the functions DecFIGS declares in
// SDKs/EATech/include/rw/math/vpl/detail/ps3/ppu/vec_operation_inline.h (the PS3 dump is the only platform file the dumps
// hold; the line of each declaration is cited at its function). PROVISIONAL PATH: no source names the Xenon platform
// directory; it mirrors the dump's `ps3/ppu/` folder. The body of every function is the single VMX instruction ARTIST shows
// where it inlines the function (the instruction is cited at each), taken through the XDK intrinsic of the same mnemonic.
//
// Requested by the core lane for PackedOobb::ToMatrix 0x827EE300 (DWARF _compile/CgsGraphicsUnity.cpp:1283-1369 lists
// VecPermute, VecShiftRightImm_UInt<1>, VecConvertSignedFixedPointToFloat<31> and VecConvertUnsignedFixedPointToFloat<24>
// among its calls).

#include "SDKs/EATech/include/rw/math/vpl/detail/vplbase.h"

namespace rw
{
namespace math
{
namespace vpl
{
    // vec_operation_inline.h:140; parameter names from _compile/CgsGraphicsUnity.cpp:1283. ARTIST 0x827EE330 `vperm v9,v12,v13,v7`.
    __forceinline VectorIntrinsic VecPermute(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1, VectorIntrinsicInParam permuteConstant)
    {
        return __vperm(v0, v1, permuteConstant);
    }

    // vec_operation_inline.h:150 (`lvlx`) and :169 (the unaligned load, `lvlx` + `lvrx` + `vor`; PackedOobb::LoadIntrinsic
    // DWARF CgsPackedOobb.cpp:223 reads its `uint32_t[4] lauVector` through it).
    inline VectorIntrinsic VecLoadLeftAligned(const void* pAddress, int iOffset)
    {
        return __lvlx(pAddress, iOffset);
    }

    inline VectorIntrinsic VecLoadUnaligned(const void* pAddress, int iOffset)
    {
        return __loadunalignedvector(static_cast<const char*>(pAddress) + iOffset);
    }

    // vec_operation_inline.h:176 / :197 (`vmrghw` / `vmrglw`).
    inline VectorIntrinsic VecMergeHigh_Word(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        return __vmrghw(v0, v1);
    }

    inline VectorIntrinsic VecMergeLow_Word(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        return __vmrglw(v0, v1);
    }

    // vec_operation_inline.h:507: a 5-bit signed immediate splat (`vspltisw`); ARTIST 0x827EE30C `vspltisw v0,1`.
    template <int IMMEDIATE>
    __forceinline VectorIntrinsic VecLoad5BitImm_Int()
    {
        return __vspltisw(IMMEDIATE);
    }

    // vec_operation_inline.h:544 / :547: DWARF lists the local `const VectorIntrinsic shiftVec` (the shift amount splatted from
    // VecLoad5BitImm_Int) and the function returns the word shift `vsrw`. ARTIST 0x827EE30C / 0x827EE36C: `vspltisw v0,1` then
    // `vsrw v0,v7,v0`.
    template <int SHIFT>
    __forceinline VectorIntrinsic VecShiftRightImm_UInt(VectorIntrinsicInParam v0)
    {
        const VectorIntrinsic shiftVec = VecLoad5BitImm_Int<SHIFT>();
        return __vsrw(v0, shiftVec);
    }

    // vec_operation_inline.h:475: signed word -> float with a power-of-two scale (`vcfsx`, scale 2^-FRACTIONAL_BITS).
    // ARTIST 0x827EE338 `vcfsx v9,v9,0x1f`.
    template <int FRACTIONAL_BITS>
    __forceinline VectorIntrinsic VecConvertSignedFixedPointToFloat(VectorIntrinsicInParam v0)
    {
        return __vcfsx(v0, FRACTIONAL_BITS);
    }

    // vec_operation_inline.h:491: unsigned word -> float (`vcfux`). ARTIST 0x827EE358 `vcfux v8,v8,0x18`.
    template <int FRACTIONAL_BITS>
    __forceinline VectorIntrinsic VecConvertUnsignedFixedPointToFloat(VectorIntrinsicInParam v0)
    {
        return __vcuxwfp(v0, FRACTIONAL_BITS);
    }

    // vec_operation_inline.h:235: lane-wise product (`vmulfp128`, ARTIST Build 0x8290B0B0 / 0x8290B0C4). DWARF lists the local `result`.
    __forceinline VectorIntrinsic VecMult(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        VectorIntrinsic result = __vmulfp(v0, v1);
        return result;
    }

    // vec_operation_inline.h:221: lane-wise minimum (`vminfp`, ARTIST Build 0x8290B0CC). DWARF lists the local `result`.
    __forceinline VectorIntrinsic VecMin(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        VectorIntrinsic result = __vminfp(v0, v1);
        return result;
    }

    // float -> unsigned word with saturation (`vctuxs`, ARTIST Build 0x8290B0D0 `vctuxs v12,v12,0`); the inverse of
    // VecConvertUnsignedFixedPointToFloat above, named by DWARF's BrnEffectsUtils.h call list.
    template <int FRACTIONAL_BITS>
    __forceinline VectorIntrinsic VecConvertFloatToUnsignedFixedPoint(VectorIntrinsicInParam v0)
    {
        return __vctuxs(v0, FRACTIONAL_BITS);
    }
}
}
}
