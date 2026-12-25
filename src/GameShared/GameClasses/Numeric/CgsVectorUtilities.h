#pragma once

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "rw/math/vpu/vector3_operation.h"
#include "SDKs/EATech/include/rw/math/vpl/vec_operation.h"

// GameShared/GameClasses/Numeric/CgsVectorUtilities.h, the file DecFIGS places CgsNumeric::IsRightHanded in.
namespace CgsNumeric
{
    // DWARF CgsVectorUtilities.h:52, locals lXComp / lYComp / lZComp :54..:56 and lResult :62. ARTIST expands it in
    // DeformableObject::DoBodyPartWorldContactGeneration (0x826095E8..0x826095FC: three splats, two vminfp).
    inline VecFloat GetVector3MinComponent(Vector3::InParam lVector)
    {
        rw::math::vpl::VectorIntrinsic lXComp = rw::math::vpl::VecSplat_Word<0>(lVector.mV);
        rw::math::vpl::VectorIntrinsic lYComp = rw::math::vpl::VecSplat_Word<1>(lVector.mV);
        rw::math::vpl::VectorIntrinsic lZComp = rw::math::vpl::VecSplat_Word<2>(lVector.mV);

        VecFloat lResult(rw::math::vpl::VecMin(lXComp, rw::math::vpl::VecMin(lYComp, lZComp)));
        return lResult;
    }

    // DWARF CgsVectorUtilities.h:109, local lRightHandedZ :111. ARTIST expands it in CgsGeometric::Box::IsValid
    // (0x825BEEDC..0x825BEF44: the cross product of the first two rows, its dot product with the third, >= 0).
    inline rw::math::vpu::MaskScalar IsRightHanded(Matrix44Affine::InParam lTransform)
    {
        Vector3 lRightHandedZ = rw::math::vpu::Cross(lTransform.Right(), lTransform.Up());
        return rw::math::vpu::CompGreaterEqual(rw::math::vpu::Dot(lRightHandedZ, lTransform.At()),
                                               rw::math::vpu::GetVecFloat_Zero());
    }
}
