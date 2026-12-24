#pragma once

// CgsInverseSquareRoot.h (DWARF GameShared/GameClasses/Numeric): the reciprocal square root estimate and its Newton-Raphson step,
// inlined by the SOA triangle tests (ARTIST TestSphereTriangle4SOA 0x8283FDAC..0x8283FDC8).

#include "rw/math/vpu/types.h"
#include "SDKs/EATech/include/rw/math/vpl/detail/xenon/vec_operation_inline.h"

namespace CgsNumeric
{
    // DWARF :42.
    inline rw::math::vpu::VectorIntrinsic NewtonRaphsonInvSqrtIteration(rw::math::vpu::VectorIntrinsicInParam lValue,
                                                                        rw::math::vpu::VectorIntrinsicInParam lEstimate)
    {
        return rw::math::vpl::VecMultAdd(
            rw::math::vpl::VecNegMultSub(lValue, rw::math::vpl::VecMult(lEstimate, lEstimate), rw::math::vpl::VecGetOne()),
            rw::math::vpl::VecMult(lEstimate, rw::math::vpl::VecGetHalf()), lEstimate);
    }

    // DWARF :106 (lEstimate :108).
    inline rw::math::vpu::VectorIntrinsic NewtonRaphsonInvSqrt(rw::math::vpu::VectorIntrinsicInParam lValue)
    {
        rw::math::vpu::VectorIntrinsic lEstimate = rw::math::vpl::VecRecipSqrtEst(lValue);
        return NewtonRaphsonInvSqrtIteration(lValue, lEstimate);
    }
}
