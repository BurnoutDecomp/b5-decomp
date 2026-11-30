// XDK size optimization: ARTIST's RenderWare collision objects use the compact native code form.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
#include "vendor/renderware/collision/AABBox.hpp"
#include "rw/math/vpu/matrix44affine_operation.h"

namespace rw
{
namespace collision
{

const f32 AABBox::KF_HALF = 0.5f;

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
