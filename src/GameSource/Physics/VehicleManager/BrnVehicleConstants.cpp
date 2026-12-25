// This unit's asserts name containers\./CgsBitArray.h (see CgsBitArray.h); its first member is the first to parse that header.
#ifndef CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#endif
// In the order ARTIST's second physics unity holds the headers' constants (0x8208F5D0..0x8208F840).
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/eathread/eathread.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"
#include "GameShared/GameClasses/System/Resource/CgsSmallResourcePS3.h"
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"
#include "rw/physics/rigidbody.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/Wheel.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverControls.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/Engine.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.h"   // 0x8208F884

namespace BrnPhysics
{
namespace Vehicle
{
    // Breaker image/static initialisers:
    //   byte_82FB7DF0 = 0; dword_82F2A10C = 20;
    //   sub_82C5A4C0/sub_82C5A7D8/sub_82C5AAF0 splat flt_82001CC0 (0.0f)
    //   through all 32 roughness/grip/linear-drag entries.
    bool gbReadSurfaceProperties = false;
    s32  KI_NUM_USED_SURFACES = 20;

    VecFloat KAVF_SURFACE_ROUGHNESS[KI_MAX_NUM_SURFACES] =   // DWARF :37, 32 x 0x82001CC0
    {
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    };
    VecFloat KAVF_SURFACE_GRIP[KI_MAX_NUM_SURFACES] =   // DWARF :74, 32 x 0x82001CC0
    {
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    };
    VecFloat KAVF_SURFACE_LINEAR_DRAG[KI_MAX_NUM_SURFACES] =   // DWARF :111, 32 x 0x82001CC0
    {
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    };
    bool KAB_SURFACE_IS_WATER[KI_MAX_NUM_SURFACES] = {};
}
}
