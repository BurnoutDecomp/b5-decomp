#pragma once

// rwmath 1.02.00 rw/math/vpu/vector_intrinsic_operation.h (the DecFIGS DWARF lists the
// header; LegacySrc carries its PS3 bodies in detail/vector_intrinsic_operation_inline.h).
// The register-level predicates shared by the typed operations. The Xenon bodies below
// are read from ARTIST, where every typed caller inlines them.

#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic.h"
#include "SDKs/EATech/include/rw/math/vpu/vector_axis.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/vector_intrinsic_operation_inline.h"

namespace rw
{
namespace math
{
namespace vpu
{
    namespace detail
    {
        // The vperm control of every create below, one object per distinct value: DecFIGS
        // vector_intrinsic_operation_macros.h:20.. lists rw::math::vpu::detail::VectorPermuteConstant<A, B, C, D>
        // instances, and ARTIST holds a single 16-byte control per value that every user loads from the same address
        // (0x82CDA350 = 00010203 14151617 00010203 00010203 is both the <X, Y> create's control and the zw control of the
        // four-lane <X, Y, X, Y> create in SatNavRenderer::UpdateRendererTransform 0x8245F4D8, which keeps the address in
        // one register across both). Each source is a byte-quad index: A lanes 0..3, B lanes 4..7.
        template<int SRC0, int SRC1, int SRC2, int SRC3>
        struct VectorPermuteConstant
        {
            static const CGS_ALIGN(16) uint32_t value[4];
        };

        template<int SRC0, int SRC1, int SRC2, int SRC3>
        const CGS_ALIGN(16) uint32_t VectorPermuteConstant<SRC0, SRC1, SRC2, SRC3>::value[4] =
        {
            0x00010203u + 0x04040404u * SRC0,
            0x00010203u + 0x04040404u * SRC1,
            0x00010203u + 0x04040404u * SRC2,
            0x00010203u + 0x04040404u * SRC3,
        };
    }

    // DecFIGS vector_intrinsic_operation_inline.h:14. Gather XYZ and retain
    // X's first lane in W, as ARTIST SphereVolume::GetBBoxDiag does.
    template<VectorAxis XAXIS, VectorAxis YAXIS, VectorAxis ZAXIS>
    inline VectorIntrinsic _asmCreateVectorAxis(VectorIntrinsicInParam x,
                                               VectorIntrinsicInParam y,
                                               VectorIntrinsicInParam z)
    {
        const VectorIntrinsic packed = __vperm(x, y, __lvx(detail::VectorPermuteConstant<XAXIS, 4 + YAXIS, 0, 0>::value, 0));
        return __vrlimi(packed, z, 2, (ZAXIS + 2) & 3);
    }

    // DecFIGS vector_intrinsic_operation_inline.h:164 (`VectorIntrinsicUnion::VectorIntrinsic ret`), the two-axis
    // create MapTransform::Flatten calls as <VectorAxisX, VectorAxisZ> (BrnGuiUnity CU dump :1497). Xenon form: the
    // vperm control the three-axis create above starts with, {X0 + 4 * XAXIS, X1 + 4 * YAXIS, X0, X0}; for X / Z it is
    // 0x82CDA450 = 00010203 18191A1B 00010203 00010203 (OnlineGameRoomPlayerInfo::Update 0x824B13E8..0x824B13EC loads it
    // and permutes).
    template<VectorAxis XAXIS, VectorAxis YAXIS>
    inline VectorIntrinsic _asmCreateVectorAxis(VectorIntrinsicInParam x,
                                               VectorIntrinsicInParam y)
    {
        return __vperm(x, y, __lvx(detail::VectorPermuteConstant<XAXIS, 4 + YAXIS, 0, 0>::value, 0));
    }

    // LegacySrc vector_intrinsic_operation_inline.h:183 (DecFIGS DWARF :186), the four-lane create:
    // temp0 = vperm(x, y, {X0, X0, X, Y+4}), temp1 = vperm(z, w, {Z, W+4, X0, X0}), vsldoi(temp0, temp1, 8).
    // Xenon form: ARTIST Frustum::GetPlaneByIndex 0x8274EFE8 (controls 0x82CDA3C0 = 00010203 00010203
    // 00010203 14151617 and 0x82CDA400 = 08090A0B 1C1D1E1F 00010203 00010203, vsldoi 8 at 0x8274F09C).
    template<VectorAxis XAXIS, VectorAxis YAXIS, VectorAxis ZAXIS, VectorAxis WAXIS>
    inline VectorIntrinsic _asmCreateVectorAxis(VectorIntrinsicInParam x,
                                               VectorIntrinsicInParam y,
                                               VectorIntrinsicInParam z,
                                               VectorIntrinsicInParam w)
    {
        const VectorIntrinsic temp0 = __vperm(x, y, __lvx(detail::VectorPermuteConstant<0, 0, XAXIS, 4 + YAXIS>::value, 0));
        const VectorIntrinsic temp1 = __vperm(z, w, __lvx(detail::VectorPermuteConstant<ZAXIS, 4 + WAXIS, 0, 0>::value, 0));
        return __vsldoi(temp0, temp1, 8);
    }

    // rwmath vpu/detail/<platform>/vector_intrinsic_operation_macros.h (DecFIGS ps3/ppu :11, LegacySrc
    // ps3/ppu/vector_intrinsic_operation_macros.h): the scalar broadcast the Vector3 operators call. The PPU
    // body is a union fill; the Xenon one stores { f } with three zero words, loads it and splats lane 0
    // (BrnTraffic::ParamTransform::Initialise 0x82712DBC..0x82712DDC; the same expansion as the VecFloat
    // operator set's const float& operand, detail/vec_float_operation_inline.h).
    __forceinline VectorIntrinsic RW_MATH_VPU_CreateVectorFromScalar_R(float f0)
    {
        VectorIntrinsic ret;
        { VectorIntrinsic u = { f0 }; ret = __vspltw(u, 0); }
        return ret;
    }

    // rwmath vector_intrinsic_operation.h:61..66 (bodies LegacySrc detail/vector_intrinsic_operation_inline.h
    // :453..:490, DecFIGS lists the <X,X> <Y,Y> <Z,Z> <W,W> instances and the runtime form :284): copy lane
    // INDEX_SRC of src into lane INDEX_DEST of dest. The PS3 builds a VectorPermuteConstant for the
    // constant-lane form; the Xenon body is the vrlimi128 lane insert, mask 8 >> DEST, rotate (SRC - DEST) & 3
    // (VecFloatRef<Z>::operator*= in BehaviourGameplayExternal::ModifyTargetAngles 0x82225624: vrlimi 2, 0;
    // VecFloatRef<Y> = float in Serialise<1> 0x82213CA0: 4, 3). A runtime lane indexes gSwizzleStoreConstants
    // and permutes, as on the PS3 (VecFloatRefIndex::operator*= in MainMapComponent::SetZoom 0x82469BC8).
    template<VectorAxis INDEX_DEST, VectorAxis INDEX_SRC>
    __forceinline VectorIntrinsic _asmSwizzleStore(VectorIntrinsicInParam dest, VectorIntrinsicInParam src)
    {
        VectorIntrinsic ret;
        { ret = __vrlimi(dest, src, (0x8 >> (INDEX_DEST)), (((int)(INDEX_SRC)) - (INDEX_DEST)) & 3); };
        return ret;
    }

    template<VectorAxis INDEX_DEST>
    __forceinline VectorIntrinsic _asmSwizzleStore(VectorIntrinsicInParam dest, VectorIntrinsicInParam src, VectorAxis srcIndex)
    {
        VectorIntrinsic ret;
        { ret = __vperm(dest, src, ::rw::math::vpu::detail::gSwizzleStoreConstants[(((INDEX_DEST) * 4 ) + (srcIndex))]); };
        return ret;
    }

    template<VectorAxis INDEX_SRC>
    __forceinline VectorIntrinsic _asmSwizzleStore(VectorIntrinsicInParam dest, VectorAxis destIndex, VectorIntrinsicInParam src)
    {
        VectorIntrinsic ret;
        { ret = __vperm(dest, src, ::rw::math::vpu::detail::gSwizzleStoreConstants[(((destIndex) * 4 ) + (INDEX_SRC))]); };
        return ret;
    }

    __forceinline VectorIntrinsic _asmSwizzleStore(VectorIntrinsicInParam dest, VectorAxis destIndex, VectorIntrinsicInParam src, VectorAxis srcIndex)
    {
        VectorIntrinsic ret;
        { ret = __vperm(dest, src, ::rw::math::vpu::detail::gSwizzleStoreConstants[(((destIndex) * 4 ) + (srcIndex))]); };
        return ret;
    }

    // All four lanes equal: the vcmpeqfp. record form, CR6's "all true" bit returned as a
    // bool. ARTIST 0x8270DFB8..0x8270DFC8 (IsValid(VecFloat) in Vehicle::SetWheelRot):
    // li/stw of the zeroed CR word, vcmpeqfp128., mfocrf, rlwinm 25,31,31.
    // The same text as _asmIsEqualV3 below: with the named result a caller's `bool` local folds into its branch, as in
    // IntervalList::SweepIntervals 0x828C13EC..0x828C13F8.
    __forceinline bool _asmIsEqualV4(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        bool ret;
        { unsigned int cr = 0; __vcmpeqfpR(v0, v1, &cr); ret = ((cr & 0x80) == 0x80); };
        return ret;
    }

    // x, y and z only: LegacySrc vector_intrinsic_operation_inline.h:251 permutes each operand (X, Y, Z, X) before
    // the four-lane predicate; the Xenon permute is vrlimi mask 1, rotate 1 (lane X into W). ARTIST
    // ResetPlayerCarAction::HasToChangeLocation 0x822A0258..0x822A0278 (Vector3 operator==).
    __forceinline bool _asmIsEqualV3(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        bool ret;
        ::rw::math::vpu::VectorIntrinsic v0comp = __vrlimi(v0, v0, 1, 1); ::rw::math::vpu::VectorIntrinsic v1comp = __vrlimi(v1, v1, 1, 1); { unsigned int cr = 0; __vcmpeqfpR(v0comp, v1comp, &cr); ret = ((cr & 0x80) == 0x80); };
        return ret;
    }

    // |v0 - v1| <= tolerance in x, y and z: LegacySrc vector_intrinsic_operation_inline.h:394 (DecFIGS declares the same
    // three-argument form). The difference's sign bit is cleared with the all-ones << all-ones mask (vspltisw -1, vslw,
    // vandc), lane X is permuted into W (X0,Y0,Z0,X0; Xenon vrlimi mask 1, rotate 1, as _asmIsEqualV3), and the
    // "any greater" predicate is inverted: vcmpgtfp. with CR6's "all false" bit read back. ARTIST
    // EmitterState::IsAttachedToThis 0x826BAE28..0x826BAE60 (vsubfp, vandc, vrlimi128 1,1, vcmpgtfp128., extrwi 1,26).
    __forceinline bool _asmIsSimilarV3(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1, VectorIntrinsicInParam tolerance)
    {
        bool ret;
        { ::rw::math::vpu::VectorIntrinsic difference = __vsubfp(v0, v1); { ::rw::math::vpu::VectorIntrinsic comparisonValue; { const ::rw::math::vpu::VectorIntrinsic mask = __vspltisw(-1); const ::rw::math::vpu::VectorIntrinsic signBitMask = __vslw(mask, mask); comparisonValue = __vandc(difference, signBitMask); }; comparisonValue = __vrlimi(comparisonValue, comparisonValue, 1, 1); { unsigned int cr = 0; __vcmpgtfpR(comparisonValue, tolerance, &cr); ret = ((cr & 0x20) == 0x20); }; }; };
        return ret;
    }

    // The x / y form: the pair is duplicated into z / w first (Xenon vrlimi mask 3, rotate 2). ARTIST RacingLineGenerator::
    // GenerateInOutVectors 0x82780698..0x827806B0 (vsubfp, vandc, vmr, vrlimi128 3,2, vcmpgtfp., extrwi 1,26).
    __forceinline bool _asmIsSimilarV2(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1, VectorIntrinsicInParam tolerance)
    {
        bool ret;
        { ::rw::math::vpu::VectorIntrinsic difference = __vsubfp(v0, v1); { ::rw::math::vpu::VectorIntrinsic comparisonValue; { const ::rw::math::vpu::VectorIntrinsic mask = __vspltisw(-1); const ::rw::math::vpu::VectorIntrinsic signBitMask = __vslw(mask, mask); comparisonValue = __vandc(difference, signBitMask); }; comparisonValue = __vrlimi(comparisonValue, comparisonValue, 3, 2); { unsigned int cr = 0; __vcmpgtfpR(comparisonValue, tolerance, &cr); ret = ((cr & 0x20) == 0x20); }; }; };
        return ret;
    }

    // |v0 - v1| <= tolerance in all four lanes: LegacySrc vector_intrinsic_operation_inline.h:346 (the three-argument
    // _asmIsSimilarV4; DecFIGS declares the Vector4 and Quaternion IsSimilar that call it). The same sequence as
    // _asmIsSimilarV3 without the rotate: no lane is rotated away, so w takes part (vsubfp, the all-ones << all-ones
    // sign mask, vandc, and vcmpgtfp. with CR6's "all false" bit read back). ARTIST
    // BrnReplays::BrnReplayArray<Quaternion,254>::Write 0x82654CC0 (vspltisw -1 / vslw128 at 0x82654EA4 / 0x82654EB4,
    // vsubfp 0x82654EDC, vandc128 0x82654EE0, vcmpgtfp. 0x82654EE4, mfocrf / rlwinm 27,31,31 0x82654EE8 / 0x82654EEC).
    __forceinline bool _asmIsSimilarV4(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1, VectorIntrinsicInParam tolerance)
    {
        bool ret;
        { ::rw::math::vpu::VectorIntrinsic difference = __vsubfp(v0, v1); { ::rw::math::vpu::VectorIntrinsic comparisonValue; { const ::rw::math::vpu::VectorIntrinsic mask = __vspltisw(-1); const ::rw::math::vpu::VectorIntrinsic signBitMask = __vslw(mask, mask); comparisonValue = __vandc(difference, signBitMask); }; { unsigned int cr = 0; __vcmpgtfpR(comparisonValue, tolerance, &cr); ret = ((cr & 0x20) == 0x20); }; }; };
        return ret;
    }

    // |v| <= tolerance in x, y and z: LegacySrc vector_intrinsic_operation_inline.h:305 (DecFIGS declares IsZero(Vector3, VecFloat),
    // vector3_operation_inline.h:356). The sign bit is cleared with the all-ones << all-ones mask (vspltisw -1, vslw, vandc),
    // lane X is permuted into W (X0,Y0,Z0,X0; Xenon vrlimi mask 1, rotate 1, as _asmIsEqualV3), and the "any greater" predicate
    // is inverted: vcmpgtfp. with CR6's "all false" bit read back, so a NaN lane counts as zero. ARTIST
    // BehaviourAftertouchCrash::Update 0x822284E8..0x82228520 (vspltisw -1, vslw, vspltw 0, vandc, vmr + vrlimi128 1,1,
    // vcmpgtfp., mfocrf, rlwinm 27,31,31) and the same sequence at 0x822288B8, 0x82228940 and 0x82228AC4.
    __forceinline bool _asmIsZeroV3(VectorIntrinsicInParam v, VectorIntrinsicInParam tolerance)
    {
        bool ret;
        { ::rw::math::vpu::VectorIntrinsic comparisonValue; { const ::rw::math::vpu::VectorIntrinsic mask = __vspltisw(-1); const ::rw::math::vpu::VectorIntrinsic signBitMask = __vslw(mask, mask); comparisonValue = __vandc(v, signBitMask); }; comparisonValue = __vrlimi(comparisonValue, comparisonValue, 1, 1); { unsigned int cr = 0; __vcmpgtfpR(comparisonValue, tolerance, &cr); ret = ((cr & 0x20) == 0x20); }; };
        return ret;
    }

    // x and y only: each operand's x,y lanes are replicated into z,w (vrlimi mask 3,
    // rotate 2; PS3 permutes X0,Y0,X0,Y0) before the four-lane predicate.
    // ARTIST 0x827DD570..0x827DD594 (CrashNavMapIcon::SetPosition's Vector2 compare).
    inline bool _asmIsEqualV2(VectorIntrinsicInParam v0, VectorIntrinsicInParam v1)
    {
        unsigned int cr = 0;
        __vcmpeqfpR(__vrlimi(v0, v0, 3, 2), __vrlimi(v1, v1, 3, 2), &cr);
        return (cr & 0x80) == 0x80;
    }
}
}
}
