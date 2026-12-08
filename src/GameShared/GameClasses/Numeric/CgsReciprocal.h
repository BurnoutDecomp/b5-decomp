#pragma once

// CgsNumeric reciprocal helpers. Home per the DecFIGS DWARF
// (references/DecFIGS/dwarfdump/GameShared/GameClasses/Numeric/CgsReciprocal.h):
//     NewtonRaphsonReciprocalIteratation(VectorIntrinsicInParam, VectorIntrinsicInParam)   :42
//         locals lMinusValDotEst :48, lResult :51 (dwarfdump _compile/CgsCollisionUnity.cpp:1470);
//         calls vpl::VecNegMultSub, vpl::VecGetOne
//     NewtonRaphsonReciprocal3(VectorIntrinsicInParam)                                     :140
//         local lEstimate :143; calls vpl::VecRecipEst
//     NewtonRaphsonReciprocal3(Vector3)                                                    :152
// The tree has no rw::math::vpl layer: the vpl calls are written as the VMX builtins they are on
// Xenon (VecRecipEst = vrefp, VecNegMultSub(a, b, c) = vnmsubfp = c - a*b, VecGetOne = vcfsx(vspltisw 1),
// VecMultAdd = vmaddfp), as the rwmath vpu headers of this tree do.
//
// No out-of-line body exists in ARTIST: header inlines. The instance read is the one
// CgsGeometric::TestLineStartEndAxisAlignedBox inlines at 0x828124FC..0x82812538: vrefp128, then three
// steps of `vnmsubfp128 e = one - value*estimate` and `vmaddfp estimate = estimate*e + estimate`.

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "rw/math/vpu/types.h"

namespace CgsNumeric
{
    // DWARF CgsReciprocal.h:42.
    inline rw::math::vpu::VectorIntrinsic NewtonRaphsonReciprocalIteratation(rw::math::vpu::VectorIntrinsicInParam lValue,
                                                                             rw::math::vpu::VectorIntrinsicInParam lEstimate)
    {
        rw::math::vpu::VectorIntrinsic lMinusValDotEst = __vnmsubfp(lValue, lEstimate, __vcfsx(__vspltisw(1), 0));
        rw::math::vpu::VectorIntrinsic lResult = __vmaddfp(lEstimate, lMinusValDotEst, lEstimate);
        return lResult;
    }

    // DWARF CgsReciprocal.h:140.
    inline rw::math::vpu::VectorIntrinsic NewtonRaphsonReciprocal3(rw::math::vpu::VectorIntrinsicInParam lValue)
    {
        rw::math::vpu::VectorIntrinsic lEstimate = __vrefp(lValue);
        lEstimate = NewtonRaphsonReciprocalIteratation(lValue, lEstimate);
        lEstimate = NewtonRaphsonReciprocalIteratation(lValue, lEstimate);
        lEstimate = NewtonRaphsonReciprocalIteratation(lValue, lEstimate);
        return lEstimate;
    }

    // DWARF CgsReciprocal.h:152.
    inline rw::math::vpu::Vector3 NewtonRaphsonReciprocal3(rw::math::vpu::Vector3 lValue)
    {
        return rw::math::vpu::Vector3(NewtonRaphsonReciprocal3(lValue.mV));
    }
}
