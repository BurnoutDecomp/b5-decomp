#include "GameSource/Physics/PhysicsUtilities/Spring1D.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_inline.h"

#define CGS_ARTIST_SUSPENSION_FILE "..\\..\\..\\GameSource\\Physics/PhysicsUtilities/Spring1D.h"

namespace BrnPhysics
{
    void SuspensionSpring::SetStiffness(VecFloat lvStiffness)
    {
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvStiffness),
            "Setting invalid stiffness: " << lvStiffness.GetFloat() << ", please tell Graham D",
            CGS_ARTIST_SUSPENSION_FILE, 91);
        mvStiffness_Damping_Mass_Position = __vrlimi(mvStiffness_Damping_Mass_Position, lvStiffness.mV, 8, 0);
    }

    void SuspensionSpring::SetDamping(VecFloat lvDamping)
    {
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvDamping),
            "Setting invalid damping: " << lvDamping.GetFloat() << ", please tell Graham D",
            CGS_ARTIST_SUSPENSION_FILE, 99);
        mvStiffness_Damping_Mass_Position = __vrlimi(mvStiffness_Damping_Mass_Position, lvDamping.mV, 4, 0);
    }

    void SuspensionSpring::SetMass(VecFloat lvMass)
    {
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvMass),
            "Setting invalid mass: " << lvMass.GetFloat() << ", please tell Graham D",
            CGS_ARTIST_SUSPENSION_FILE, 107);
        mvStiffness_Damping_Mass_Position = __vrlimi(mvStiffness_Damping_Mass_Position, lvMass.mV, 2, 0);
    }

    void SuspensionSpring::SetPosition(VecFloat lvPosition)
    {
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvPosition),
            "Setting invalid position: " << lvPosition.GetFloat() << ", please tell Graham D",
            CGS_ARTIST_SUSPENSION_FILE, 115);
        mvStiffness_Damping_Mass_Position = __vrlimi(mvStiffness_Damping_Mass_Position, lvPosition.mV, 1, 0);
    }

    void SuspensionSpring::SetVelocity(VecFloat lvVelocity)
    {
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvVelocity),
            "Setting invalid velocity: " << lvVelocity.GetFloat() << ", please tell Graham D",
            CGS_ARTIST_SUSPENSION_FILE, 123);
        mvVelocity_Acceleration_DampingForce_SpringForce = __vrlimi(mvVelocity_Acceleration_DampingForce_SpringForce, lvVelocity.mV, 8, 0);
    }

    void SuspensionSpring::SetAcceleration(VecFloat lvAcceleration)
    {
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvAcceleration),
            "Setting invalid acceleration: " << lvAcceleration.GetFloat() << ", please tell Graham D",
            CGS_ARTIST_SUSPENSION_FILE, 169);
        mvVelocity_Acceleration_DampingForce_SpringForce = __vrlimi(mvVelocity_Acceleration_DampingForce_SpringForce, lvAcceleration.mV, 4, 0);
    }

    void SuspensionSpring::SetDampingForce(VecFloat lvDampingForce)
    {
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvDampingForce),
            "Setting invalid damping force: " << lvDampingForce.GetFloat() << ", please tell Graham D",
            CGS_ARTIST_SUSPENSION_FILE, 177);
        mvVelocity_Acceleration_DampingForce_SpringForce = __vrlimi(mvVelocity_Acceleration_DampingForce_SpringForce, lvDampingForce.mV, 2, 0);
    }

    void SuspensionSpring::SetSpringForce(VecFloat lvSpringForce)
    {
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvSpringForce),
            "Setting invalid force: " << lvSpringForce.GetFloat() << ", please tell Graham D",
            CGS_ARTIST_SUSPENSION_FILE, 185);
        mvVelocity_Acceleration_DampingForce_SpringForce = __vrlimi(mvVelocity_Acceleration_DampingForce_SpringForce, lvSpringForce.mV, 1, 0);
    }

    void SuspensionSpring::SetExternalForce(VecFloat lvExternalForce)
    {
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvExternalForce),
            "Setting invalid external force: " << lvExternalForce.GetFloat() << ", please tell Graham D",
            CGS_ARTIST_SUSPENSION_FILE, 193);
        mvExternalForce = __vrlimi(mvExternalForce, lvExternalForce.mV, 8, 0);
    }

    // ARTIST 0x825A7A28 forwards the three VecFloat parameters in v1/v2/v3
    // before setting position and clearing the trailing registers.
    void SuspensionSpring::Prepare(VecFloat lvStiffness, VecFloat lvDamping, VecFloat lvMass)
    {
        SetStiffness(lvStiffness);                       // 0x825A7A54
        SetDamping(lvDamping);                         // 0x825A7A60  (v1 <- v127 == v2)
        SetMass(lvMass);                            // 0x825A7A6C  (v1 <- v126 == v3)
        SetPosition(rw::math::vpu::GetVecFloat_Zero());                                      // 0x825A7A7C  (vspltisw128 v127,0)
        mvVelocity_Acceleration_DampingForce_SpringForce = __vspltisw(0);   // 0x825A7A88  stvx128 base+0x10
        mvExternalForce = __vspltisw(0);                                    // 0x825A7A8C  stvx128 base+0x20
    }

    // @0x825A2E30 (21 instrs) -- the same tail as Prepare without the three seeds: zero the
    // position lane through the setter, then clear the two trailing registers wholesale.
    // Its ONLY caller in the image is VehiclePhysics::Reset @0x825FDD78 (four times, once per
    // driven wheel, stepping the 0x30 stride of VehiclePhysics::maSprings).
    void SuspensionSpring::Reset()
    {
        SetPosition(rw::math::vpu::GetVecFloat_Zero());                                      // 0x825A2E54  (vspltisw128 v127,0)
        mvVelocity_Acceleration_DampingForce_SpringForce = __vspltisw(0);   // 0x825A2E60  stvx128 base+0x10
        mvExternalForce = __vspltisw(0);                                    // 0x825A2E64  stvx128 base+0x20
    }
}

#undef CGS_ARTIST_SUSPENSION_FILE
