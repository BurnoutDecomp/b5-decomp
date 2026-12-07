#include "GameSource/World/BrnWorldModule.h"   // WorldModule: the bridges are its members
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"  // gpDebugPrint / gxMessageFilterFlags (the DIAG witness only)
#include "GameSource/World/EntityModules/TriggerEntityModule/SharedIO/BrnTriggerEntityModuleInputInterface.h" // TriggerManagementInputInterface (real aggregate)

#include <cstdlib>   // getenv (the BRN_TRAFFIC_DIAG witness below)
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\" "../World/Bridges/WorldBridgeEntityModulesToEntityModules.cpp"

// WorldModule entity-module -> entity-module bridges -- reconstructed from
// BURNOUT_X360_ARTIST.XEX @ 0x827A52B0 / 0x827A51F0 / 0x827AD788 (this TU's DWARF home is
// WorldBridgeEntityModulesToEntityModules.cpp; signatures/locals/callee names verbatim from
// the PS3 DecFIGS BrnWorldBridgesUnity.cpp dump). Modelled as namespace functions whose
// leading lpWorldModule arg is the X360 r3 (the WorldModule `this`), per the committed bridge
// precedent (WorldBridgeInputToEntityModules.cpp / WorldBridgeToEntityModules.cpp).

namespace
{

    const s32 KI_TRIGGER_MERGE_WITNESS_BUDGET = 24;
    s32       giTriggerMergeWitnessLinesLeft  = KI_TRIGGER_MERGE_WITNESS_BUDGET;
}

// ⛔ BridgeRaceCarModuleToWorldModule_PreScene lives in its own TU,
// GameSource/World/Bridges/WorldBridgeRaceCarToWorldModule.cpp. Folding it back here is
// possible -- but do it as the WorldModule METHOD it now is, NOT as a namespace function, and
// only together with the build-list change that drops the other TU.
//
// ⛔ ITS X360-OFFSET CONSTANTS ARE DELETED WITH IT (2026-08-11). They read
//   KU_WORLD_MODULE_PLAYER_ACTIVE_RACE_CAR_INDEX_OFFSET = 6167272 / ..._TYPE_ARRAY = 6167280,
// which are the X360 offsets of meLocalPlayerActiveRaceCarIndex / maeCarControls. On the x64
// PC layout those members sit at 6234776 / 6234784 (compile-time offsetof probe), so the
// constants were a live corruption, not a stopgap. Do not reintroduce them here.

// @ 0x827A51F0 -- WorldBridgeEntityModulesToEntityModules.cpp:69. Latch the traffic
// module's post-scene traffic->race-car interface into the race-car module's pre-physics
// input buffer. Both null tripwires are NON-gating (the X360 falls through after firing);
// the X360 tail returns the forwarded call's result as a register artifact -- the logical
// return type is void.
//
// FLAG cross-home cast: the race-car buffer's TrafficToRaceCarInterface_PostScene resolves to
// the class-level BrnTrafficIO::TrafficToRaceCarInterface_PostScene (BrnRaceCarEntityModuleIO.h
// :301), while the traffic getter returns the OutputBuffer_PostScene-nested struct of the same
// name; both model the SAME X360 payload (the setter block-copies it), so the getter result is
// reinterpret_cast to the setter's pointer type -- the documented cross-home adapter used by the
// sibling bridges.
void WorldModule::BridgeTrafficToRaceCar_PrePhysics(
    BrnWorld::RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpRaceCarInputBuffer_PrePhysics,
    const BrnTraffic::BrnTrafficIO::OutputBuffer_PostScene* lpTrafficOutputBuffer_PostScene)
{
    CGS_ASSERT_AT(lpRaceCarInputBuffer_PrePhysics != 0, "lpRaceCarInputBuffer_PrePhysics", CGS_ARTIST_FILE, 72);   // :72
    CGS_ASSERT_AT(lpTrafficOutputBuffer_PostScene != 0, "lpTrafficOutputBuffer_PostScene", CGS_ARTIST_FILE, 73);   // :73

    lpRaceCarInputBuffer_PrePhysics->SetTrafficToRaceCarInterface_PostScene(
        reinterpret_cast<const BrnWorld::RaceCarEntityModuleIO::InputBuffer_PrePhysics::TrafficToRaceCarInterface_PostScene*>(
            lpTrafficOutputBuffer_PostScene->GetTrafficToRaceCarInterface_PostScene()));
}

// @ 0x827AD788 -- WorldBridgeEntityModulesToEntityModules.cpp:46. Merge the traffic
// module's pre-scene trigger-management output (add + remove trigger queues) into the
// trigger module's pre-scene input buffer. The X360 inlines the aggregate merge as a
// VariableEventQueue<131072,16>::Append (the add queue) followed by an
// InRemoveTriggerEvent-queue Append at +131088 (0x20010); both are reproduced by the
// committed TriggerManagementInputInterface::Append. The X360 tail returns the remove-queue
// Append result in r3; the logical return type is void.
void WorldModule::BridgeTrafficToTrigger_PreScene(
    BrnWorld::TriggerEntityModuleIO::InputBuffer_PreScene* lpTriggerInputBuffer_PreScene,
    const BrnTraffic::BrnTrafficIO::OutputBuffer_PreScene* lpTrafficOutputBuffer_PreScene)
{
    CGS_ASSERT_AT(lpTriggerInputBuffer_PreScene != 0, "lpTriggerInputBuffer_PreScene", CGS_ARTIST_FILE, 50);       // :50
    CGS_ASSERT_AT(lpTrafficOutputBuffer_PreScene != 0, "lpTrafficOutputBuffer_PreScene", CGS_ARTIST_FILE, 51);     // :51

    // FLAG cross-home casts: both IO buffers expose their trigger-management member as opaque
    // storage; both ARE the trigger module's TriggerManagementInputInterface (whose Append
    // performs the X360's inlined add-queue + remove-queue whole-interface merge).
    // One expression: ARTIST fetches the traffic source interface (bl 0x8279FE00) before the
    // trigger destination (bl 0x827A3120), the argument-first order of `dst->Append(src)`.
    reinterpret_cast<BrnWorld::TriggerEntityModuleIO::TriggerManagementInputInterface*>(
        lpTriggerInputBuffer_PreScene->GetInputInterface())->Append(
            *reinterpret_cast<const BrnWorld::TriggerEntityModuleIO::TriggerManagementInputInterface*>(
                lpTrafficOutputBuffer_PreScene->GetTriggerManagementInputInterface()));
}

// The unity path ARTIST bakes into WorldBridgeEntityModulesToEntityModules.cpp's asserts.
// ARTIST's baked __FILE__ is a string literal; the `static const char[]` array form changes the order in which
// the XDK hoists the assert literals.

// ---------------------------------------------------------------------------
// WorldModule::BridgeRaceCarModuleToTrafficModule_PrePhysics
//
// One latch: read the race car's pre-physics player-reset interface out of its own
// output buffer (read-lock getter) and hand it to the traffic module's pre-physics
// input buffer (write-lock setter, which copies it into its member seat).
// No null tripwires: the console body has no compare and no assert, unlike its
// three siblings.
// ---------------------------------------------------------------------------
void WorldModule::BridgeRaceCarModuleToTrafficModule_PrePhysics(
    BrnTraffic::BrnTrafficIO::InputBuffer_PrePhysics* lpTrafficInputBuffer_PrePhysics,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpRaceCarOutputBuffer_PrePhysics)
{
    // Source getter (read-lock), then destination setter (write-lock) -- the console's order.
    lpTrafficInputBuffer_PrePhysics->SetPlayerResetInterface(
        lpRaceCarOutputBuffer_PrePhysics->GetPlayerResetInterface());
}

// ---------------------------------------------------------------------------
// WorldModule::BridgeRaceCarModuleToTrafficModule_PostScene
//
// One publish: read the race car's post-scene race-car-to-traffic interface out of its
// own output buffer (read-lock getter) and hand it to the traffic module's post-scene
// input buffer (write-lock setter, which Clear+Appends the two rival queues onto its
// member seat and copies the flag word and the showtime density scale).
//
// Both null tripwires are the console's and both are NON-gating; the strings are
// verbatim (neither carries a "!= NULL" tail).
// ---------------------------------------------------------------------------
void WorldModule::BridgeRaceCarModuleToTrafficModule_PostScene(
    BrnTraffic::BrnTrafficIO::InputBuffer_PostScene* lpTrafficInputBuffer_PostScene,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostScene* lpRaceCarOutputBuffer_PostScene)
{
    CGS_ASSERT_AT(lpTrafficInputBuffer_PostScene != 0,
        "lpTrafficInputBuffer_PostScene",
            CGS_ARTIST_FILE, 61 /* ARTIST 0x827AD854 */);   // :61

    CGS_ASSERT_AT(lpRaceCarOutputBuffer_PostScene != 0,
        "lpRaceCarOutputBuffer_PostScene",
            CGS_ARTIST_FILE, 62 /* ARTIST 0x827AD878 */); // :62


    // Source getter (read-lock) first, destination setter (write-lock) second -- the
    // console's order, and both are lock tripwires.
    lpTrafficInputBuffer_PostScene->SetRaceCarToTrafficInterface(
        lpRaceCarOutputBuffer_PostScene->GetRaceCarToTrafficInterface());
}

#undef CGS_ARTIST_FILE
