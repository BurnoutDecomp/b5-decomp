#pragma once

// ARTIST SetCullingGroupPair (0x822B1B60) stages two culling groups and a
// byte flag. The queue copies all twelve bytes (0x822AB7D0).
// DecFIGS CgsSceneManagerIO_SceneUpdate.h:226 declares the two groups and bool.

#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"
#include "GameShared/GameClasses/Module/CgsBaseEventQueue.h"   // CgsModule::Event, the record base (DWARF h:46)

namespace CgsSceneManager
{
namespace SceneManagerIO
{
    // Every record here derives from CgsModule::Event, the one event base the DWARF declares
    // (CgsBaseEventQueue.h:46); the dump's `: public Event` names it.

    class InEventSetCullingGroupPair : public CgsModule::Event
    {
    public:
        BrnPhysics::Vehicle::SetRaceCarCullingGroupEvent::CullingGroup mCullingGroupA;
        BrnPhysics::Vehicle::SetRaceCarCullingGroupEvent::CullingGroup mCullingGroupB;
        bool mbCull;
    };
}
}
