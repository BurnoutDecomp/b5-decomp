#include "vendor/renderware/collision/AALineClipper.hpp"
#include "vendor/renderware/collision/LineSegKernelMath.hpp"

namespace rw { namespace collision {

// ARTIST 0x828AED60. Locals follow the PS3 DWARF names of aalineclipper.h:92 (hdelta, absHDelta, signHDelta, extentTol,
// extentTolPad, offset). The half and the epsilon are VecFloat constants (ARTIST loads 0.5 from 0x820F2708 and 1e-6 from
// 0x820AD47C); the sign vector is a Vector3 of three fsel results (0x828AEE08..0x828AEE24, w stored as integer zero).
// The reciprocal is spelled with the two fused refinements because vpu's Vector3NativeReciprocal helper compiles to a
// counted loop under this folder's flags where ARTIST's code is straight-line (0x828AEE54..0x828AEE70).
void AALineClipper::Init(rw::math::vpu::Vector3 start, rw::math::vpu::Vector3 end, rw::math::vpu::Vector3 padding, const AABBox& box)
{
    using math::vpu::Abs;
    using math::vpu::Add;
    using math::vpu::Max;
    using math::vpu::Mult;
    using math::vpu::Subtract;
    using math::vpu::VecFloat;
    using math::vpu::Vector3;
    const VecFloat half(0.5f);
    const VecFloat epsilon(1.0e-6f);
    const Vector3 hdelta = Mult(Subtract(end, start), half);
    const Vector3 extent = Max(Max(Abs(box.mMin), Abs(box.mMax)), Abs(start));
    const Vector3 extentTol = Mult(extent, epsilon);
    const Vector3 absHDelta = Abs(hdelta);
    const Vector3 signHDelta(linemath::Fsel(hdelta.mV.x, 1.0f, -1.0f), linemath::Fsel(hdelta.mV.y, 1.0f, -1.0f), linemath::Fsel(hdelta.mV.z, 1.0f, -1.0f));
    const Vector3 extentTolPad = Subtract(Max(absHDelta, extentTol), absHDelta);
    const Vector3 offset = Mult(signHDelta, extentTolPad);
    m_origin = Subtract(start, offset);
    m_delta = Subtract(Add(end, offset), m_origin);
    const __vector4 one = __vcfsx(__vspltisw(1), 0);
    __vector4 estimate = __vrefp(m_delta.mV);
    __vector4 correction = __vnmsubfp(estimate, m_delta.mV, one);
    estimate = __vmaddfp(estimate, correction, estimate);
    correction = __vnmsubfp(estimate, m_delta.mV, one);
    m_recip.mV = __vmaddfp(estimate, correction, estimate);
    m_padding = Add(padding, extentTolPad);
}

} }
