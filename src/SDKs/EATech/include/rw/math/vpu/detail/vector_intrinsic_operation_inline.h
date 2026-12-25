#pragma once

// rwmath detail/vector_intrinsic_operation_inline.h (DecFIGS names the file for the register-level helpers; the tree keeps
// most of them in vpu/vector_intrinsic_operation.h, which includes this header).
// This header carries the helper the DWARF _compile units record under :108 / :109 and nothing else.

#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic.h"

namespace rw
{
namespace math
{
namespace vpu
{
    // DecFIGS vector_intrinsic_operation_inline.h:108 (`ret`) and :109 (`secondEstimate`, `vOne`, and in the inner block
    // `estimate`, `vOne`): the reciprocal of every lane, one vrefp estimate refined by two Newton steps, straight-line.
    // The Vector3 / Vector4 operator/ expansions of the tree (detail/vector3_operation_inline.h) are this same text with the
    // result multiplied in. ARTIST AALineClipper::Init 0x828AED60 inlines it at 0x828AEE54..0x828AEE6C (vrefp128, two
    // vnmsubfp128 / vmaddfp128 pairs); the shared Vector3 helper `Vector3NativeReciprocalRoot` is a counted loop under this
    // tree's flags and so is not the form ARTIST's callers show.
    __forceinline VectorIntrinsic _asmReciprocal(VectorIntrinsicInParam v)
    {
        VectorIntrinsic ret;
        { VectorIntrinsic secondEstimate; { VectorIntrinsic estimate, vOne; estimate = __vrefp(v); vOne = __vcfsx(__vspltisw(1), 0); secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (v), (vOne))), (estimate)); }; VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); ret = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (v), (vOne))), (secondEstimate)); }
        return ret;
    }

    // |a - b| <= tolerance in x, y and z of four rows at once, the nine-argument form of _asmIsSimilarV3 that IsSimilar(Matrix44Affine)
    // calls: the four differences first, each with its own sign mask (vspltisw -1, vslw, vandc), lane X rotated into W (vrlimi mask 1,
    // rotate 1), then one vcmpgtfp. per row and the four "none greater" bits joined (locals: DWARF _compile/BrnDirectorUnity.cpp, :447 / :448). ARTIST TrafficEntitySerialiser::WritePhysicsInfo
    // 0x8265B3A4..0x8265B45C (vsubfp x4, vandc x4, vcmpgtfp. x4, srwi 5, nand / orc / andc).
    __forceinline bool _asmIsSimilarV3(VectorIntrinsicInParam x0, VectorIntrinsicInParam y0, VectorIntrinsicInParam z0, VectorIntrinsicInParam w0,
                                       VectorIntrinsicInParam x1, VectorIntrinsicInParam y1, VectorIntrinsicInParam z1, VectorIntrinsicInParam w1,
                                       VectorIntrinsicInParam tolerance)
    {
        bool ret;
        {
            const VectorIntrinsic difference0 = __vsubfp(x0, x1);
            const VectorIntrinsic difference1 = __vsubfp(y0, y1);
            const VectorIntrinsic difference2 = __vsubfp(z0, z1);
            const VectorIntrinsic difference3 = __vsubfp(w0, w1);
            VectorIntrinsic comparisonValue0, comparisonValue1, comparisonValue2, comparisonValue3;
            { const VectorIntrinsic mask = __vspltisw(-1); const VectorIntrinsic signBitMask = __vslw(mask, mask); comparisonValue0 = __vandc(difference0, signBitMask); }
            { const VectorIntrinsic mask = __vspltisw(-1); const VectorIntrinsic signBitMask = __vslw(mask, mask); comparisonValue1 = __vandc(difference1, signBitMask); }
            { const VectorIntrinsic mask = __vspltisw(-1); const VectorIntrinsic signBitMask = __vslw(mask, mask); comparisonValue2 = __vandc(difference2, signBitMask); }
            { const VectorIntrinsic mask = __vspltisw(-1); const VectorIntrinsic signBitMask = __vslw(mask, mask); comparisonValue3 = __vandc(difference3, signBitMask); }
            comparisonValue0 = __vrlimi(comparisonValue0, comparisonValue0, 1, 1);
            comparisonValue1 = __vrlimi(comparisonValue1, comparisonValue1, 1, 1);
            comparisonValue2 = __vrlimi(comparisonValue2, comparisonValue2, 1, 1);
            comparisonValue3 = __vrlimi(comparisonValue3, comparisonValue3, 1, 1);
            unsigned int cr0 = 0;
            __vcmpgtfpR(comparisonValue0, tolerance, &cr0);
            unsigned int cr1 = 0;
            __vcmpgtfpR(comparisonValue1, tolerance, &cr1);
            unsigned int cr2 = 0;
            __vcmpgtfpR(comparisonValue2, tolerance, &cr2);
            unsigned int cr3 = 0;
            __vcmpgtfpR(comparisonValue3, tolerance, &cr3);
            // No lane greater in any row: `nand` / `orc` / `andc` at 0x8265B454 and 0x8224A2C8.
            ret = !(((cr0 & 0x20) != 0x20) | ((cr1 & 0x20) != 0x20) | ((cr2 & 0x20) != 0x20) | ((cr3 & 0x20) != 0x20));
        }
        return ret;
    }
}
}
}
