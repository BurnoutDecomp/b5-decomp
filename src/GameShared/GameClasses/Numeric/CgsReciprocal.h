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
#include "SDKs/EATech/include/rw/math/vpl/detail/xenon/vec_operation_inline.h"   // vpl::VecRecipEst

namespace CgsNumeric
{
    // DWARF CgsReciprocal.h:42.
    inline rw::math::vpu::VectorIntrinsic NewtonRaphsonReciprocalIteratation(rw::math::vpu::VectorIntrinsicInParam lValue,
                                                                             rw::math::vpu::VectorIntrinsicInParam lEstimate)
    {
        rw::math::vpu::VectorIntrinsic lMinusValDotEst = rw::math::vpl::VecNegMultSub(lValue, lEstimate, rw::math::vpl::VecGetOne());
        rw::math::vpu::VectorIntrinsic lResult = rw::math::vpl::VecMultAdd(lEstimate, lMinusValDotEst, lEstimate);
        return lResult;
    }

    // DWARF CgsReciprocal.h:66: one refinement step over the estimate. ARTIST UpdateSuspensionSprings 0x825F7B9C..0x825F7BF0
    // inlines it (vrefp128, vnmsubfp128, vmaddcfp128: one step, not NewtonRaphsonReciprocal3's three).
    inline rw::math::vpu::VectorIntrinsic NewtonRaphsonReciprocal(rw::math::vpu::VectorIntrinsicInParam lValue)
    {
        const rw::math::vpu::VectorIntrinsic lEstimate = rw::math::vpl::VecRecipEst(lValue);
        return NewtonRaphsonReciprocalIteratation(lValue, lEstimate);
    }

    // DWARF CgsReciprocal.h:94 (_compile/BrnPhysicsUnity2.cpp: no locals): the VecFloat form of the step above.
    inline rw::math::vpu::VecFloat NewtonRaphsonReciprocal(rw::math::vpu::VecFloat lValue)
    {
        return rw::math::vpu::VecFloat(NewtonRaphsonReciprocal(lValue.mV));
    }

    // DWARF CgsReciprocal.h: the Vector3 form (ARTIST BehaviourRoadRunner::Update 0x82248A08..0x82248A44).
    inline rw::math::vpu::Vector3 NewtonRaphsonReciprocal(rw::math::vpu::Vector3 lValue)
    {
        return rw::math::vpu::Vector3(NewtonRaphsonReciprocal(lValue.mV));
    }

    // DWARF CgsReciprocal.h:107: two refinement steps (ARTIST IntersectTriangle4SweptSphere 0x8283F14C..0x8283F18C).
    inline rw::math::vpu::VectorIntrinsic NewtonRaphsonReciprocal2(rw::math::vpu::VectorIntrinsicInParam lValue)
    {
        rw::math::vpu::VectorIntrinsic lEstimate = rw::math::vpl::VecRecipEst(lValue);
        lEstimate = NewtonRaphsonReciprocalIteratation(lValue, lEstimate);
        lEstimate = NewtonRaphsonReciprocalIteratation(lValue, lEstimate);
        return lEstimate;
    }

    // DWARF CgsReciprocal.h:140.
    inline rw::math::vpu::VectorIntrinsic NewtonRaphsonReciprocal3(rw::math::vpu::VectorIntrinsicInParam lValue)
    {
        rw::math::vpu::VectorIntrinsic lEstimate = rw::math::vpl::VecRecipEst(lValue);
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
