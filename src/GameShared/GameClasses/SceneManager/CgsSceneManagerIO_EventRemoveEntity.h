#pragma once

// ARTIST RemoveEntity (0x822B12D0) writes a byte at +0x04, which the
// scene consumer reads at 0x828D2784. The queue copies two words (0x822AB180).
// DecFIGS CgsSceneManagerIO_SceneUpdate.h:80 declares EntityId and bool.

#include "types.hpp"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId (u32 handle)
#include "GameShared/GameClasses/Module/CgsBaseEventQueue.h"   // CgsModule::Event, the record base (DWARF h:46)

namespace CgsSceneManager
{
namespace SceneManagerIO
{
    // Every record here derives from CgsModule::Event, the one event base the DWARF declares
    // (CgsBaseEventQueue.h:46); the dump's `: public Event` names it.

    // Four-byte alignment gives the queue an eight-byte stride.
    class InEventRemoveEntity : public CgsModule::Event
    {
    public:
        EntityId mEntityId; // +0x00 -- the scene-entity handle to remove
        bool     mbRemoveVolumeInstances; // +0x04
    };
}
}
