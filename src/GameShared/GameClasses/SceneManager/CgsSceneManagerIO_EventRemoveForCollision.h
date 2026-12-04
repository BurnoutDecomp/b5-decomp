#pragma once

#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"
#include "GameShared/GameClasses/Module/CgsBaseEventQueue.h"   // CgsModule::Event, the record base (DWARF h:46)

namespace CgsSceneManager
{
namespace SceneManagerIO
{
    // Every record here derives from CgsModule::Event, the one event base the DWARF declares
    // (CgsBaseEventQueue.h:46); the dump's `: public Event` names it.

    // DecFIGS CgsSceneManagerIO_SceneUpdate.h:213. The ARTIST queue constructor
    // (0x822E2020) aligns the event array to eight bytes, and AddEvent
    // (0x822AB2C8) copies each full VolumeInstanceId as one eight-byte value.
    class CGS_ALIGN(8) InEventRemoveForCollision : public CgsModule::Event
    {
    public:
        VolumeInstanceId mVolumeInstanceId;
    };
}
}
