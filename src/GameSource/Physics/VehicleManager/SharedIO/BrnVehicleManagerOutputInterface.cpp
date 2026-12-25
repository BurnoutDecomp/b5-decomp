#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h" // VehicleManagerOutputInterface + TrafficCrashedEvent (via BrnVehicleEvents.h)
#include "GameShared/GameClasses/Core/CgsAssert.h"                                // CgsDev::Assert Begin/Fire/End + KI_MESSAGEBUFFERSIZE
#include "GameShared/GameClasses/Development/CgsStrStream.h"                       // CgsDev::StrStream (dynamic assert message)
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\SharedIO/BrnVehicleOutputInterface.h"
namespace BrnPhysics
{
namespace Vehicle
{

// ==============================================================================================
// AddRemappedEntityIdEvent -- the type-2 (traffic-owned id) sub-event SetRaceCarCrashing's
// remap path fires: push the remapped entity index onto mTrafficTypeRequestQueue @+0x750
// (the asm: EventQueue<u16,32>::AddEvent(sink+1872, &packed)). IN BOUNDS AND ON THIS CLASS
// (the header's 2026-08-03 audit). Bodied 2026-08-24 (physics mount wave B3b).
// ==============================================================================================
void VehicleManagerOutputInterface::AddRemappedEntityIdEvent(u32 luRemappedActiveRaceCarIndex)
{
    const u16 lu16Packed = static_cast<u16>(luRemappedActiveRaceCarIndex);
    mTrafficTypeRequestQueue.AddEvent(lu16Packed);
}

// ==============================================================================================
// AddRaceCarCrashEvent @0x825E6F60 -- DWARF BrnVehicleOutputInterface.h:115 (`int32_t AddRaceCarCrashEvent(VolumeInstanceId,
// EntityId, Vector3, Vector3, float32_t, bool, bool, bool, bool, ETakedownType)`), locals lEvent / leActiveRaceCarIndex
// (h:511 / :512) and lStrStream (:517). It range-checks the victim's entity index with two streamed asserts
// (h:516 / :517, "Invalid race car index in AddRaceCarCrashEvent, volume inst. ID = " << HEXONCE id << ", race car
// index = " << index), builds one RaceCarCrashEvent, appends it to mRaceCarCrashEventQueue at +0x3A0 and returns
// the slot (miLength - 1, `lwz 0x3A8 ; addi -1`). The 64-bit VolumeInstanceId arrives in r4, the float takes r6's slot,
// the four bools r7..r10 and the takedown type the stack (0x1EC).
}
}

#undef CGS_ARTIST_FILE
