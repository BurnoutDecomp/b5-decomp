#pragma once

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "rw/math/vpu/vector3_operation.h"

// GameShared/GameClasses/Numeric/CgsVectorUtilities.h, the file DecFIGS places CgsNumeric::IsRightHanded in.
namespace CgsNumeric
{
    // DWARF CgsVectorUtilities.h:109, local lRightHandedZ :111. ARTIST expands it in CgsGeometric::Box::IsValid
    // (0x825BEEDC..0x825BEF44: the cross product of the first two rows, its dot product with the third, >= 0).
    inline rw::math::vpu::MaskScalar IsRightHanded(Matrix44Affine::InParam lTransform)
    {
        Vector3 lRightHandedZ = rw::math::vpu::Cross(lTransform.Right(), lTransform.Up());
        return rw::math::vpu::CompGreaterEqual(rw::math::vpu::Dot(lRightHandedZ, lTransform.At()),
                                               rw::math::vpu::GetVecFloat_Zero());
    }
}
