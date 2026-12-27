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

    // vec_operation_inline.h:220 `VecPermuteSingleImm<9011>` (and 531, 4131, 8961 ...): one source word per hexadecimal digit, lane x
    // first (9011 == 0x2333: z, w, w, w). ARTIST 0x8277A73C `vpermwi128 v13,v0,0xBF` (BoundaryLine::GetEndPos).
    template <int PERMUTE>
    __forceinline VectorIntrinsic VecPermuteSingleImm(VectorIntrinsicInParam v0)
    {
        return __vpermwi(v0, (((PERMUTE >> 12) & 3) << 6) | (((PERMUTE >> 8) & 3) << 4) | (((PERMUTE >> 4) & 3) << 2) | (PERMUTE & 3));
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

    // The register-level arithmetic of VehiclePhysics::UpdateSuspensionSprings (DWARF _compile/BrnPhysicsUnity2.cpp:27794 call list:
    // VecGetZero, VecMult, VecAdd, VecSub, VecMax, VecMin, VecMultAdd, VecNegMultSub, VecRecipEst, VecGetNegOne,
    // VecSplat_Word<0..3>, VecRotateLeftWithMaskedInsertionImm<15, 1>). Each is the single VMX instruction ARTIST shows where
    // it inlines the function, taken through the XDK intrinsic of the same mnemonic; parameter names are DWARF's (v0 / v1 as
    // VecMult above; mult0 / mult1 / sub and mult0 / mult1 / add from _compile/BrnPhysicsUnity2.cpp:27863 / :27864).

    // `vaddfp` (ARTIST 0x825F8020 `vaddfp128 v125,v125,v0`).
    __forceinline VectorIntrinsic VecAdd(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        return __vaddfp(v0, v1);
    }

    // `vsubfp` (ARTIST 0x825F9C54 `vsubfp128 v10,v126,v117`).
    __forceinline VectorIntrinsic VecSub(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        return __vsubfp(v0, v1);
    }

    // vec_operation_inline.h:207: lane-wise maximum (`vmaxfp`, ARTIST 0x825F9C5C). DWARF lists the local `result`.
    __forceinline VectorIntrinsic VecMax(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        VectorIntrinsic result = __vmaxfp(v0, v1);
        return result;
    }

    // `vmaddfp`: mult0 * mult1 + add (ARTIST 0x825F8204 `vmaddcfp128`, 0x825F9058 `vmaddfp128 v1,v13,v118`).
    __forceinline VectorIntrinsic VecMultAdd(VectorIntrinsicInParam mult0, VectorIntrinsicInParam mult1, VectorIntrinsicInParam add)
    {
        return __vmaddfp(mult0, mult1, add);
    }

    // `vnmsubfp`: sub - mult0 * mult1 (ARTIST 0x825F7BD8 `vnmsubfp128`; CgsReciprocal.h's lMinusValDotEst).
    __forceinline VectorIntrinsic VecNegMultSub(VectorIntrinsicInParam mult0, VectorIntrinsicInParam mult1, VectorIntrinsicInParam sub)
    {
        return __vnmsubfp(mult0, mult1, sub);
    }

    // `vrefp`, the reciprocal estimate (ARTIST 0x825F7B9C `vrefp128 v0,v117`).
    __forceinline VectorIntrinsic VecRecipEst(VectorIntrinsicInParam v0)
    {
        return __vrefp(v0);
    }

    // `vspltisw 0` (ARTIST 0x825F7B14 `vspltisw128 v119,0`).
    // DecFIGS rw::math::vpl::VecAdd_Int: the word add (ARTIST 0x8271814C `vadduwm`, UpdateParams_PrecalcBehaviourParams).
    __forceinline VectorIntrinsic VecAdd_Int(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        return __vadduwm(v0, v1);
    }

    __forceinline VectorIntrinsic VecGetZero()
    {
        return __vspltisw(0);
    }

    // `vspltisw -1` then `vcfsx` (ARTIST 0x825F8734 / 0x825F8748: -1.0f in every lane).
    __forceinline VectorIntrinsic VecGetNegOne()
    {
        return __vcfsx(__vspltisw(-1), 0);
    }

    // vec_operation_inline.h:361: per bit, if1Result where the mask is set (`vsel`, ARTIST Wheel::ApplyFrictionReaction 0x825D6FF4).
    __forceinline VectorIntrinsic VecSelect(VectorIntrinsicInParam if0Result, VectorIntrinsicInParam if1Result, VectorIntrinsicInParam selectionMask)
    {
        VectorIntrinsic result = __vsel(if0Result, if1Result, selectionMask);
        return result;
    }

    // `vxor` (ARTIST Wheel::ApplyFrictionReaction 0x825D6FF0).
    __forceinline VectorIntrinsic VecXor(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        return __vxor(v0, v1);
    }

    // vec_operation_inline.h:375: splat one word lane (`vspltw`, ARTIST 0x825F8000 `vspltw128 v0,v116,0`).
    template <int WORD>
    __forceinline VectorIntrinsic VecSplat_Word(VectorIntrinsicInParam v0)
    {
        return __vspltw(v0, WORD);
    }

    // vec_operation_inline.h:526: the masked rotate-insert (`vrlimi`, ARTIST 0x825F8034 `vrlimi128 v0,v116,15,1`, the Wheel setters'
    // mask-8 / 4 / 2 / 1 lane inserts at SuspensionSpring::Set*). DWARF lists the local `permConstant` (the PS3 form).
    template <int MASK, int ROTATE>
    __forceinline VectorIntrinsic VecRotateLeftWithMaskedInsertionImm(VectorIntrinsicInParam original, VectorIntrinsicInParam vecToInsert)
    {
        return __vrlimi(original, vecToInsert, MASK, ROTATE);
    }

    // float -> unsigned word with saturation (`vctuxs`, ARTIST Build 0x8290B0D0 `vctuxs v12,v12,0`); the inverse of
    // VecConvertUnsignedFixedPointToFloat above, named by DWARF's BrnEffectsUtils.h call list.
    template <int FRACTIONAL_BITS>
    __forceinline VectorIntrinsic VecConvertFloatToUnsignedFixedPoint(VectorIntrinsicInParam v0)
    {
        return __vctuxs(v0, FRACTIONAL_BITS);
    }

    // The compares, logical operations and constants of DWARF's vec_operation_inline.h call lists (_compile/CgsGeometricUnity.cpp,
    // TestSphereTriangle4SOA and the other SOA tests), each one VMX instruction in ARTIST TestSphereTriangle4SOA 0x8283FD50:
    // vcmpgtfp 0x8283FE48, vand 0x8283FE80, vor 0x8283FE50, vnot (vnor) 0x8283FEBC, vrsqrtefp 0x8283FDAC, the two vcfsx splats of 1.
    __forceinline VectorIntrinsic VecCompGreaterThan(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        return __vcmpgtfp(v0, v1);
    }

    // vcmpgefp in ARTIST IntersectLinePolySoupTriangleSingleSided4 0x8283B73C / 0x8283B740 (less-equal swaps the operands), vcmpeqfp 0x8283B72C.
    __forceinline VectorIntrinsic VecCompGreaterEqual(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        return __vcmpgefp(v0, v1);
    }

    __forceinline VectorIntrinsic VecCompLessEqual(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        return __vcmpgefp(v1, v0);
    }

    // vec_operation_inline.h:32 (locals `result`, and `mask` and `signBitMask` in a block of their own): the sign bits cleared, ARTIST
    // IntersectTriangle4SweptSphere 0x8283F0E0 / 0x8283F0F0 / 0x8283F11C.
    __forceinline VectorIntrinsic VecAbs(VectorIntrinsicInParam v)
    {
        VectorIntrinsic result;
        {
            const VectorIntrinsic mask = __vspltisw(-1);
            const VectorIntrinsic signBitMask = __vslw(mask, mask);
            result = __vandc(v, signBitMask);
        }
        return result;
    }

    // vec_operation_inline.h:119 (local `result`): vcmpgtfp with the operands swapped, ARTIST
    // IntersectTriangle4Sphere_HackyBurnoutVersion 0x8283D698 / 0x8283D6A0 / 0x8283D71C.
    __forceinline VectorIntrinsic VecCompLessThan(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        VectorIntrinsic result = __vcmpgtfp(v1, v0);
        return result;
    }

    __forceinline VectorIntrinsic VecCompEqual(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        return __vcmpeqfp(v0, v1);
    }

    __forceinline VectorIntrinsic VecAnd(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        return __vand(v0, v1);
    }

    __forceinline VectorIntrinsic VecOr(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        return __vor(v0, v1);
    }

    __forceinline VectorIntrinsic VecNor(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        return __vnor(v0, v1);
    }

    __forceinline VectorIntrinsic VecRecipSqrtEst(VectorIntrinsicInParam v0)
    {
        return __vrsqrtefp(v0);
    }

    __forceinline VectorIntrinsic VecGetOne()
    {
        return __vcfsx(__vspltisw(1), 0);
    }

    // `vrfim`: every lane rounded towards minus infinity (ARTIST AISectionsData::BuildAISectionPointMap 0x8267A87C / 0x8267A880).
    __forceinline VectorIntrinsic VecFloor(VectorIntrinsicInParam v0)
    {
        return __vrfim(v0);
    }

    __forceinline VectorIntrinsic VecGetHalf()
    {
        return __vcfsx(__vspltisw(1), 1);
    }

    // vspltisw 2 + vcfsx, ARTIST IntersectLinePolygonSoupNearestSingleSided 0x8283BCB4 / 0x8283BCD4; the choice is vsel (0x8283BE78).
    __forceinline VectorIntrinsic VecGetTwo()
    {
        return __vcfsx(__vspltisw(2), 0);
    }

    // stvlx, ARTIST 0x8283C57C (the surface tag's word).
    __forceinline void VecStoreLeftAligned(VectorIntrinsicInParam v0, void* base, int offset)
    {
        __stvlx(v0, base, offset);
    }
}
}
}
