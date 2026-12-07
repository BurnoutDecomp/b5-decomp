#include "GameSource/World/BrnWorldModule.h"   // WorldModule: the bridges are its members
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleIO.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/Bridges/WorldBridgeEntityModulesToEntityModules.cpp"

// WorldModule::BridgeRaceCarModuleToTrafficModule_PreScene -- reconstructed from
// BURNOUT_X360_ARTIST.XEX @0x827A50E0. DWARF home is
// WorldBridgeEntityModulesToEntityModules.cpp, which cannot be mounted yet because three of
// the OTHER bridges' accessors are still declaration-only, so this bridge lands in its own
// mountable TU per the committed WorldBridgeRaceCarToWorldModule.cpp precedent. Fold it back
// when the sibling TU mounts.
//
// Sole caller: WorldModule::EntityModulePreSceneUpdate @0x827BD1F0, which already holds the
// three-buffer write lock. The four null tripwires are NON-gating (the X360 falls through
// after firing); the X360 tail returns the last setter's r3 as a register artifact, so the
// logical return type is void.

void WorldModule::BridgeRaceCarModuleToTrafficModule_PreScene(
    BrnTraffic::BrnTrafficIO::InputBuffer_PreScene* lpTrafficInputBuffer_PreScene,
    BrnTraffic::BrnTrafficIO::InputBuffer_PostScene* lpTrafficInputBuffer_PostScene,
    BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficInputBuffer_PostPhysics,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutputBuffer_PreScene)
{
    CGS_ASSERT_AT(lpTrafficInputBuffer_PreScene != 0, "lpTrafficInputBuffer_PreScene", CGS_ARTIST_FILE, 33);       // :33
    CGS_ASSERT_AT(lpTrafficInputBuffer_PostScene != 0, "lpTrafficInputBuffer_PostScene", CGS_ARTIST_FILE, 34);     // :34
    CGS_ASSERT_AT(lpTrafficInputBuffer_PostPhysics != 0, "lpTrafficInputBuffer_PostPhysics", CGS_ARTIST_FILE, 35); // :35
    CGS_ASSERT_AT(lpRaceCarOutputBuffer_PreScene != 0, "lpRaceCarOutputBuffer_PreScene", CGS_ARTIST_FILE, 36);     // :36

    // 0x827A5194..0x827A51CC: the same const getter (@0x8279D500) feeds all three setters.
    lpTrafficInputBuffer_PreScene->SetActiveRaceCarOutputInterface(
        lpRaceCarOutputBuffer_PreScene->GetActiveRaceCarOutputInterface());
    lpTrafficInputBuffer_PostScene->SetActiveRaceCarOutputInterface(
        lpRaceCarOutputBuffer_PreScene->GetActiveRaceCarOutputInterface());
    lpTrafficInputBuffer_PostPhysics->SetActiveRaceCarOutputInterface(
        lpRaceCarOutputBuffer_PreScene->GetActiveRaceCarOutputInterface());

    // 0x827A51D0..0x827A51E0: the global interface rides only on the pre-scene buffer
    // (getter @0x8279D5A8, setter @0x8279FCA0).
    lpTrafficInputBuffer_PreScene->SetGlobalRaceCarOutputInterface(
        lpRaceCarOutputBuffer_PreScene->GetGlobalRaceCarOutputInterface());
}

#undef CGS_ARTIST_FILE
