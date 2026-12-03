#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO.h"                             // SceneManagerIO::OutputBuffer
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleIO.h"       // RaceCarEntityModuleIO::InputBuffer_PrePhysics

// WorldModule scene -> race-car bridge -- owning header
//   b5-decomp/src/GameSource/World/Bridges/WorldBridgeSceneToEntityModules.h
//
// Per-frame: append the scene manager's query results into the race-car module's
// pre-physics scene-result queue.
// Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x827ABAC8; the module-IO buffer slices
// live at their own homes (see the includes). The leading lpWorldModule arg is the
// X360 r3 (the WorldModule context); the bridge never reads through it.
namespace BrnTraffic { namespace BrnTrafficIO { class InputBuffer_PostPhysics; class InputBuffer_PrePhysics; } }
namespace BrnWorld { namespace TriggerEntityModuleIO { class InputBuffer_PrePhysics; }
                     namespace PropEntityIO { class InputBuffer_PrePhysics; }
                     namespace RaceCarEntityModuleIO { class InputBuffer_PrePhysics; } }

namespace WorldModule
{
    // @ 0x827ABAC8
    // ---- ADDITIVE DECLS (attested callers in WorldModule::EntityModulePrePhysicsUpdate
    //      @0x827BD5B8; ledger-'reviewed' PHANTOMS -- no body was ever committed.
    //      Reconstruct from @0x827ABBD0 / @0x827ABCB0 / @0x827ABC50 (each appends the
    //      scene output's contact queues into the module's pre-physics input). ----
    // PHANTOMS (callers in EntityModulePostSceneUpdate @0x827C3C58):
    //   @0x827ABB50 traffic (3-buffer form), @0x827ABD30 trigger.
    //
    // ---- STATUS ---------------------------------------------------------------------------
    //   @0x827ABCB0 prop     BODIED -- WorldBridgePropModule.cpp (the split-out TU that owns
    //                        all five prop bridges).
    //   @0x827ABC50 traffic  BODIED -- WorldBridgeSceneToEntityModules.cpp (this header's TU).
    //   race car             BODIED -- WorldBridgeSceneToEntityModules.cpp. It depends on
    //                        `mPotentialContactQueue.Construct();` in
    //                        RaceCarEntityModuleIO::InputBuffer_PrePhysics::Construct --
    //                        see the body's banner in the .cpp.
    // DWARF _compile/BrnWorldBridgesUnity.cpp:9109: (PrePhysics, PostPhysics, lpSceneModuleOutputBuffer).
    void BridgeSceneQueryResultsToTrafficModule_PrePhysics(
        void* lpWorldModule,
        BrnTraffic::BrnTrafficIO::InputBuffer_PrePhysics* lpTrafficInputBuffer_PrePhysics,
        BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficInputBuffer_PostPhysics,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneModuleOutputBuffer);

    void BridgeSceneQueryResultsToTriggerModule_PrePhysics(
        void* lpWorldModule,
        BrnWorld::TriggerEntityModuleIO::InputBuffer_PrePhysics* lpTriggerInputBuffer_PrePhysics,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneQueryOutput);

    // Source parameter named from the console's own assert string at 0x827ABC24
    // ("lpSceneModuleOutputBuffer != NULL"), not from the traffic twin below (which has no
    // asserts and therefore no attested name).
    void BridgeSceneContactsToRaceCarModule_PrePhysics(
        void* lpWorldModule,
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpRaceCarInputBuffer_PrePhysics,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneModuleOutputBuffer);

    void BridgeSceneContactsToPropModule_PrePhysics(
        void* lpWorldModule,
        BrnWorld::PropEntityIO::InputBuffer_PrePhysics* lpPropInputBuffer_PrePhysics,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneContactsFromWorld);

    void BridgeSceneContactsToTrafficModule_PrePhysics(
        void* lpWorldModule,
        BrnTraffic::BrnTrafficIO::InputBuffer_PrePhysics* lpTrafficInputBuffer_PrePhysics,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneContactsFromWorld);

    void BridgeSceneQueryResultsToRaceCarModule_PrePhysics(
        void* lpWorldModule,
        BrnWorld::RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpRaceCarInputBuffer_PrePhysics,
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneModuleOutputBuffer);
}
