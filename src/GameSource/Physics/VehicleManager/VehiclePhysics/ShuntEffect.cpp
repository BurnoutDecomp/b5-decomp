// BrnPhysics::Vehicle::VehiclePhysics::ShuntEffect ledger TU.
//
// Home of the one ledger function for ShuntEffect: IsActive @0x8236AFC0. The nested
// ShuntEffect struct (and its sibling SlamEffect) are reconstructed in VehiclePhysics.h;
// this TU only provides the out-of-line body for IsActive. The other ShuntEffect accessors
// (Clear / GetDesiredSpeed / ForceSlip / GetLife / GetSpeedIncreaseToQuit / SetLife /
// SetSpeedIncreaseToQuit) are declared-only in the header and owned elsewhere -- they carry
// no X360 address in this TU's ledger, so they are deliberately NOT bodied here.
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // rw::math::vpu::GetVecFloat_Zero

namespace BrnPhysics
{
namespace Vehicle
{
    // @0x8236AFC0  BrnPhysics::Vehicle::VehiclePhysics::ShuntEffect::IsActive (DWARF VehiclePhysics.h:152)
    //
    // The shunt is active while its desired speed (the w lane of mDirectionPlusDesiredSpeed, DWARF
    // GetDesiredSpeed) and its remaining life (the x lane of mv4_Life_SpeedIncreaseToQuit, GetLife) are both
    // positive. ARTIST compares each against one vspltisw-0 register with the record-form vcmpgtfp
    // (lane 3 of the row at +0x00, then lane 0 of the row at +0x10), as the SDK's VecFloat operator>.
    bool VehiclePhysics::ShuntEffect::IsActive() const
    {
        return rw::math::vpu::VecFloat(mDirectionPlusDesiredSpeed.GetPlus()) > rw::math::vpu::GetVecFloat_Zero()
            && rw::math::vpu::VecFloat(mv4_Life_SpeedIncreaseToQuit.GetX()) > rw::math::vpu::GetVecFloat_Zero();
    }
}
}
