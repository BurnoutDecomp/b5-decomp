#include "GameSource/Physics/PhysicsUtilities/Spring1D.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_inline.h"

#define CGS_ARTIST_SUSPENSION_FILE "..\\..\\..\\GameSource\\Physics/PhysicsUtilities/Spring1D.h"

namespace BrnPhysics
{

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
