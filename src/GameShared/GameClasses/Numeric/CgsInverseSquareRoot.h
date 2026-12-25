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

    // DWARF :71: three refinement steps side by side.
    inline void NewtonRaphsonInvSqrtIteration3(rw::math::vpu::VectorIntrinsicInParam lValue0, rw::math::vpu::VectorIntrinsicInParam lEstimate0, rw::math::vpu::VectorIntrinsic& lOut0,
                                               rw::math::vpu::VectorIntrinsicInParam lValue1, rw::math::vpu::VectorIntrinsicInParam lEstimate1, rw::math::vpu::VectorIntrinsic& lOut1,
                                               rw::math::vpu::VectorIntrinsicInParam lValue2, rw::math::vpu::VectorIntrinsicInParam lEstimate2, rw::math::vpu::VectorIntrinsic& lOut2)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lEstimateSq0 = VecMult(lEstimate0, lEstimate0);
        VectorIntrinsic lEstimateSq1 = VecMult(lEstimate1, lEstimate1);
        VectorIntrinsic lEstimateSq2 = VecMult(lEstimate2, lEstimate2);

        VectorIntrinsic lHalfEstimate0 = VecMult(lEstimate0, VecGetHalf());
        VectorIntrinsic lHalfEstimate1 = VecMult(lEstimate1, VecGetHalf());
        VectorIntrinsic lHalfEstimate2 = VecMult(lEstimate2, VecGetHalf());

        VectorIntrinsic lLeftSide0 = VecNegMultSub(lValue0, lEstimateSq0, VecGetOne());
        VectorIntrinsic lLeftSide1 = VecNegMultSub(lValue1, lEstimateSq1, VecGetOne());
        VectorIntrinsic lLeftSide2 = VecNegMultSub(lValue2, lEstimateSq2, VecGetOne());

        lOut0 = VecMultAdd(lLeftSide0, lHalfEstimate0, lEstimate0);
        lOut1 = VecMultAdd(lLeftSide1, lHalfEstimate1, lEstimate1);
        lOut2 = VecMultAdd(lLeftSide2, lHalfEstimate2, lEstimate2);
    }

    // DWARF :120.
    inline void NewtonRaphsonInvSqrt3(rw::math::vpu::VectorIntrinsicInParam lValue0, rw::math::vpu::VectorIntrinsic& lOut0,
                                      rw::math::vpu::VectorIntrinsicInParam lValue1, rw::math::vpu::VectorIntrinsic& lOut1,
                                      rw::math::vpu::VectorIntrinsicInParam lValue2, rw::math::vpu::VectorIntrinsic& lOut2)
    {
        rw::math::vpu::VectorIntrinsic lEstimate0 = rw::math::vpl::VecRecipSqrtEst(lValue0);
        rw::math::vpu::VectorIntrinsic lEstimate1 = rw::math::vpl::VecRecipSqrtEst(lValue1);
        rw::math::vpu::VectorIntrinsic lEstimate2 = rw::math::vpl::VecRecipSqrtEst(lValue2);
        NewtonRaphsonInvSqrtIteration3(lValue0, lEstimate0, lOut0, lValue1, lEstimate1, lOut1, lValue2, lEstimate2, lOut2);
    }
}
