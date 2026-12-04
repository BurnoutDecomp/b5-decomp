#pragma once

// Minimal owning home for the queue element CgsSceneManager::SceneManagerIO::
// InEventClearCullingTable -- the per-event payload stored in the
// EventQueue<InEventClearCullingTable, 64> clear-culling-table input queue
// (InSceneUpdateInterface::mClearCullingTableQueue, DWARF home
// CgsSceneManagerIO_SceneUpdate.h:332). This header exists so the explicit-
// instantiation TU for that queue's Construct (EventQueue_InEventClearCullingTable_64.cpp)
// can see a COMPLETE element type (the queue embeds InEventClearCullingTable maEvents[64]
// inline). The full InSceneUpdateInterface aggregate keeps its own placeholder slice and
// its own ledger TU -- this header only adds the leaf element it queues, by name.
//
// LAYOUT (DecFIGS DWARF CgsSceneManagerIO_SceneUpdate.h:234) -- derives from the empty
// CgsModule::Event base:
//     bool  mbCullAll  (:236)  single byte
// A single byte, 1-aligned: the element places no alignment requirement on the queue, so
// the 12-byte BaseEventQueue header needs no padding and maEvents lives at +0x0C (the
// Construct asm at 0x822E2250 does `addi r30, this, 0xC`). Construct does not read the
// element interior, so only the size/alignment is load-bearing for this TU.
#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsBaseEventQueue.h"   // CgsModule::Event, the record base (DWARF h:46)

namespace CgsSceneManager
{
namespace SceneManagerIO
{
    // Every record here derives from CgsModule::Event, the one event base the DWARF declares
    // (CgsBaseEventQueue.h:46); the dump's `: public Event` names it.

    // mClearCullingTableQueue element. 1-byte aligned (single bool flag).
    class InEventClearCullingTable : public CgsModule::Event
    {
    public:
        bool mbCullAll; // +0x00 (:236)
    };
}
}
