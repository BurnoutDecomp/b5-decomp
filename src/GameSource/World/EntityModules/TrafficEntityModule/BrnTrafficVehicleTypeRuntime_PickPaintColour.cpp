#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.h"

#include <cstddef>   // offsetof, for the never-called _AssertLayout pin below

namespace BrnTraffic
{

// Layout pins. NEVER CALLED -- a static member function so offsetof() reaches the private
// members. Only the four leading lane members take absolute offsets; they are pointer-free
// and 16-byte aligned, so console and host agree. Each is attested:
//   +0x00 mBBoxOffset / +0x10 mBBoxHalfSize   Prepare @0x82761B10 `stvx128 v0, r0, r16` and
//                                             `stvx128 v0, r16, r27` (r27 == 0x10)
//   +0x20 mCabPivot_TrailerPivot_BackAxle_FwdAxle   VehicleAxles::SetFromVehicleTransform
//                                             @0x82756738 splats lanes 3 and 2 from r5+0x20
//   +0x30 mMass_WheelRadius_Z_W               Prepare's `vrlimi128` into r16+0x30
// The trailing three sit at X360 +0x40/+0x48/+0x5C but are pinned by ORDER only, because the
// console's 8-byte attrib key does not match this tree's 4-byte Attribute::Key alias.
void VehicleTypeRuntime::_AssertLayout()
{
    CGS_STATIC_ASSERT((offsetof(VehicleTypeRuntime, mBBoxOffset) == 0x00), "mBBoxOffset");
    CGS_STATIC_ASSERT((offsetof(VehicleTypeRuntime, mBBoxHalfSize) == 0x10), "mBBoxHalfSize");
    CGS_STATIC_ASSERT((offsetof(VehicleTypeRuntime, mCabPivot_TrailerPivot_BackAxle_FwdAxle) == 0x20),
                  "mCabPivot_TrailerPivot_BackAxle_FwdAxle");
    CGS_STATIC_ASSERT((offsetof(VehicleTypeRuntime, mMass_WheelRadius_Z_W) == 0x30),
                  "mMass_WheelRadius_Z_W");

    CGS_STATIC_ASSERT((offsetof(VehicleTypeRuntime, mAttribKey)
                      > offsetof(VehicleTypeRuntime, mMass_WheelRadius_Z_W)),
                  "mAttribKey follows mMass_WheelRadius_Z_W");
    CGS_STATIC_ASSERT((offsetof(VehicleTypeRuntime, maiPaintColours)
                      > offsetof(VehicleTypeRuntime, mAttribKey)),
                  "maiPaintColours follows mAttribKey");
    CGS_STATIC_ASSERT((offsetof(VehicleTypeRuntime, miNumPaintColours)
                      > offsetof(VehicleTypeRuntime, maiPaintColours)),
                  "miNumPaintColours follows maiPaintColours");
}

}
