#include "vendor/renderware/collision/AABBox.hpp"
#include "rw/math/vpu/matrix44affine_operation.h"

namespace rw
{
namespace collision
{

const f32 AABBox::KF_HALF = 0.5f;

// DWARF aabbox.h:74; ARTIST 0x82BAC980 (see AABBox.hpp). The arguments are unused: nothing in a box needs rebasing.
u32 AABBoxMemoryDumpPolicy::Fixup(void* /*lpPtr*/, core::arena::ArenaIterator* /*lpIterator*/)
{
    return 1;
}

// ARTIST 0x828B6788 and the SDK AABBoxTemplate::Transform (rwccore.h:174).
// The two half-scale VecFloat conversions both read 0x820F2708.
AABBox AABBox::Transform(const math::vpu::Matrix44Affine* lpTransform) const
{
    using namespace math::vpu;
    if (!lpTransform)
        return *this;

    Vector3 center = (mMax + mMin) * VecFloat(0.5f);
    center = TransformPoint(center, *lpTransform);
    Vector3 diagonal = (mMax - mMin) * VecFloat(0.5f);
    diagonal = Abs(lpTransform->xAxis) * diagonal.X()
             + Abs(lpTransform->yAxis) * diagonal.Y()
             + Abs(lpTransform->zAxis) * diagonal.Z();
    AABBox result;
    result.mMin = center - diagonal;
    result.mMax = center + diagonal;
    return result;
}

} // namespace collision
} // namespace rw
