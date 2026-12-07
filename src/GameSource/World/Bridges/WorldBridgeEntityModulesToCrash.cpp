#include "GameSource/World/BrnWorldModule.h"   // WorldModule: the bridges are its members

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/Bridges/WorldBridgeEntityModulesToCrash.cpp"


// @ 0x827A5060 -- latch the race-car module's pre-scene active-car view (read-locked
// getter @0x8279D500) into the crash module's input buffer.
// Both null tripwires are NON-gating (the X360 falls through after firing); the
// X360 tail returns the forwarded call's result as a register artifact -- the
// logical return type is void.

// @ 0x827A5060
void WorldModule::BridgeEntityModulesToCrashModule_PreScene(
    BrnWorld::CrashIO::InputBuffer_PreScene* lpCrashInputBuffer_PreScene,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutputBuffer_PreScene)
{
    CGS_ASSERT_AT(lpCrashInputBuffer_PreScene != 0, "lpCrashInputBuffer_PreScene", CGS_ARTIST_FILE, 37);           // :37
    CGS_ASSERT_AT(lpRaceCarOutputBuffer_PreScene != 0, "lpRaceCarOutputBuffer_PreScene", CGS_ARTIST_FILE, 38);     // :38

    lpCrashInputBuffer_PreScene->SetActiveRaceCarInterface(
        lpRaceCarOutputBuffer_PreScene->GetActiveRaceCarOutputInterface());
}

#undef CGS_ARTIST_FILE
