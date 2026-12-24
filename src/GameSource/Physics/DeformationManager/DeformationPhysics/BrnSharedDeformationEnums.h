#pragma once

#include "BrnCommonTypes.h"                       // Vector3
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT
#include "rw/math/vpu/vector3_operation.h"        // GetVector3_XAxis / YAxis / ZAxis

// BrnPhysics::Deformation shared enums, homed at their mirrored DWARF path
// (references/DecFIGS/dwarfdump/.../DeformationPhysics/BrnSharedDeformationEnums.h:32).
//
// This pass reconstructs ONLY ENextSensorDirection -- the six signed-axis directions a
// deformation impulse can be steered along. It is the type of ImpulseParams::meImpulseDirection
// (BrnCollidableBody.h) and CollidableBody::GetDirectionVector / DeformationSensor::GetNextSensor.
// Values are DWARF-authoritative. GROW this header with the remaining shared deformation enums
// as their consuming TUs land -- do not fork.

namespace BrnPhysics
{
namespace Deformation
{
    // DWARF BrnSharedDeformationEnums.h:32. The signed body axis a sensor impulse / next-sensor
    // walk is directed along (positive then negative X/Y/Z), terminated by the count sentinel.
    enum ENextSensorDirection
    {
        E_NSD_POS_XAXIS = 0,
        E_NSD_NEG_XAXIS = 1,
        E_NSD_POS_YAXIS = 2,
        E_NSD_NEG_YAXIS = 3,
        E_NSD_POS_ZAXIS = 4,
        E_NSD_NEG_ZAXIS = 5,
        E_NSD_NUM       = 6
    };

    // __forceinline on the terms of Wheel::GetPosition (D19 amendment): DWARF homes it in this header (assert :64); PS3 expands it in
    // ApplySensorImpulse (:49 the switch, :64 the assert); ARTIST keeps no copy and expands it at its one caller (0x82607B90..0x82607C2C,
    // jump table 0x82607BB0); under plain `inline` the XDK keeps a call (ApplySensorImpulse 61.6 against 82.4 forced).
    __forceinline Vector3 GetLocalAxisDirection(ENextSensorDirection lDir)
    {
        switch ( lDir )
        {
            case E_NSD_POS_XAXIS: return rw::math::vpu::GetVector3_XAxis();
            case E_NSD_NEG_XAXIS: return -rw::math::vpu::GetVector3_XAxis();
            case E_NSD_POS_YAXIS: return rw::math::vpu::GetVector3_YAxis();
            case E_NSD_NEG_YAXIS: return -rw::math::vpu::GetVector3_YAxis();
            case E_NSD_POS_ZAXIS: return rw::math::vpu::GetVector3_ZAxis();
            case E_NSD_NEG_ZAXIS: return -rw::math::vpu::GetVector3_ZAxis();
            default:
                CGS_ASSERT_AT(false, "Unrecognised direction value\n",
                              "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\deformationmanager\\deformationphysics\\BrnSharedDeformationEnums.h", 64);
        }
        return rw::math::vpu::GetVector3_XAxis();
    }
}
}
