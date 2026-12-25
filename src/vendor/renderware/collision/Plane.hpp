#pragma once

#include "types.hpp"
#include "SDKs/EATech/include/rw/math/vpu/vector3plus.h"
#include "SDKs/EATech/include/rw/math/vpu/vector4.h"

namespace rw
{
namespace collision
{
    // DecFIGS plane.h:33..49 and ARTIST 0x82839550. A plane occupies
    // one aligned Vector3Plus containing its normal and signed offset.
    struct Plane
    {
        Plane() {}

        Plane(math::vpu::Vector3 lNormal, f32 lfDistance)
            : m_data(lNormal.X().GetFloat(), lNormal.Y().GetFloat(), lNormal.Z().GetFloat(), lfDistance)
        {
        }

        explicit Plane(const math::vpu::Vector4& lrPacked)
            : m_data(lrPacked.mV)
        {
        }

        math::vpu::Vector3 GetNormal() const { return m_data.GetVector3(); }
        f32 GetDistance() const { return m_data.GetPlus().GetFloat(); }
        // plane.h:40 / :41. ARTIST Camera::GetFrustumPerspective 0x827F113C..0x827F1180: the negated distance as a VecFloat
        // inserted in the fourth lane, then the negated normal with that lane kept.
        void SetDistance(f32 lfDistance)
        {
            // Lane X of the scalar vector into the fourth lane: mask 1, rotation 1 (0x827F116C).
            m_data.mV = __vrlimi(m_data.mV, math::vpu::RW_MATH_VPU_CreateVectorFromScalar_R(lfDistance), 1, 1);
        }
        void SetNormal(math::vpu::Vector3 lNormal) { m_data.SetVector3(lNormal); }

    private:
        math::vpu::Vector3Plus m_data;
    };

    CGS_STATIC_ASSERT((sizeof(Plane) == 16), "A RenderWare plane occupies one VMX vector");
    CGS_STATIC_ASSERT((__alignof(Plane) == 16), "RenderWare planes use aligned VMX access");
}
}
