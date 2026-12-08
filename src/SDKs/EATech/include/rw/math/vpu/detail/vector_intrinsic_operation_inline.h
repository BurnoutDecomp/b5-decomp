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
}
}
}
