#include "GameSource/World/BrnWorldModule.h"   // WorldModule: the bridges are its members

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/Bridges/WorldBridgeEntityModulesToAI.cpp"


// @ 0x827A4FA0 -- latch the race-car module's pre-scene AI view (read-locked getter
// @0x8279D6F8) into the AI module's input buffer.
// Both null tripwires are NON-gating (the X360 falls through after firing); the
// X360 tail returns the forwarded call's result as a register artifact -- the
// logical return type is void.

// @ 0x827A4FA0
void WorldModule::BridgeRaceCarModuleToAIModule_PreScene(
    BrnAI::AIModuleIO::InputBuffer* lpAIInputBuffer,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutputBuffer_PreScene)
{
    CGS_ASSERT_AT(lpAIInputBuffer != 0, "lpAIInputBuffer", CGS_ARTIST_FILE, 40);                                   // :40
    CGS_ASSERT_AT(lpRaceCarOutputBuffer_PreScene != 0, "lpRaceCarOutputBuffer_PreScene", CGS_ARTIST_FILE, 41);     // :41

    lpAIInputBuffer->SetRaceCarAIInterface(
        lpRaceCarOutputBuffer_PreScene->GetRaceCarAIInterface());
}

// =================================================================================================
// @ 0x827AD688 -- WorldModule::BridgeRaceCarModuleToAIModule_PostScene   (resetpump wave)
//
// The console body is four instructions of work behind two non-gating null tripwires:
//   0x827AD6EC  v5 = lpRaceCarOutputBuffer_PostScene->GetAIModuleRequestInterface()  (sub_8279DA48,
//                    the READ-locked const twin of the write accessor @0x822B5608)
//   0x827AD6FC  lpAIInputBuffer->AppendAIModuleRequestInterface(v5)                  (@0x827AC960)
// and AppendAIModuleRequestInterface is `Clear(); Append(src);` on the 128-deep
// ResetOnTrackRequest queue at the AI input buffer's +0xFBB0.
//
// ⭐ THIS IS THE HOP THAT CARRIES A CRASHED CAR'S RESET REQUEST OUT OF THE RACE-CAR MODULE.
// RCEM::SendResetOnTrackRequests fills the source queue in the post-scene pass three call
// sites earlier in WorldModule::Update (BrnWorldModule.cpp:2665 vs :2697), so the whole
// request/answer round trip closes inside ONE frame.
//
// ⚠️ The X360 assert strings are baked with WorldBridgeEntityModulesToAI.cpp:60/61, which is
// this file -- that is what identifies 0x827AD688 as belonging here rather than to the
// prop/AI bridge TU that carries its PrePhysics sibling.
// =================================================================================================
void WorldModule::BridgeRaceCarModuleToAIModule_PostScene(
    BrnAI::AIModuleIO::InputBuffer* lpAIInputBuffer,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostScene* lpRaceCarOutputBuffer_PostScene)
{
    CGS_ASSERT_AT(lpAIInputBuffer != 0, "lpAIInputBuffer", CGS_ARTIST_FILE, 60);                                    // :60
    CGS_ASSERT_AT(lpRaceCarOutputBuffer_PostScene != 0, "lpRaceCarOutputBuffer_PostScene", CGS_ARTIST_FILE, 61);    // :61

    lpAIInputBuffer->AppendAIModuleRequestInterface(
        lpRaceCarOutputBuffer_PostScene->GetAIModuleRequestInterface());
}

#undef CGS_ARTIST_FILE
