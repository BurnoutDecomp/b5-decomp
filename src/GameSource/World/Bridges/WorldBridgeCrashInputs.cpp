// =================================================================================================
// GameSource/World/Bridges/WorldBridgeCrashInputs.cpp   (crash exit wave, 2026-08-25)
//
// The input, physics and traffic crash-module bridges. Together with
// WorldBridgeCrashPostScene.cpp (landed c3655e4a) this closes the crash module's wiring: nothing
// reached it before, and nothing left it.
//
//   WorldModule::BridgeInputToCrashModule                    @0x827ADEE8  (25 insns)
//   WorldModule::BridgePhysicsModuleToCrashModule_PostPhysics@0x827AB8B0  (17 insns)
//   WorldModule::BridgeTrafficToCrashModule_PostPhysics      @0x827AD708  (33 insns)
//
// ⚠️ WorldModule::BridgeCrashModuleToOutput STAYS GATED and is deliberately not here. It carries
// CrashIO::OutputBuffer_PostPhysics' mNetworkOutputInterface out to the world output buffer -- the
// NETWORK half, whose every producer is parked. Landing it would move nothing.
//
// DWARF homes are WorldBridgeEntityModulesToCrash.cpp / WorldBridgeCrashToEntityModules.cpp (their
// assert strings name both). The race-car input and crash-to-physics output bridges
// now live only in those original files. Same file-split precedent as WorldBridgeCrashPostScene.cpp and
// WorldBridgePropModule.cpp. DELETE-WHEN either home TU becomes mountable whole.
//
// ⭐ THE ONE THAT MATTERS MOST IS THE SMALLEST: BridgePhysicsModuleToCrashModule_PostPhysics is
// 17 instructions and it is the ONLY route by which a RaceCarCrashEvent -- the thing
// SetRaceCarCrashing has been publishing correctly for weeks -- reaches the crash module.
// =================================================================================================

#include "GameSource/World/BrnWorldModule.h"   // WorldModule: the bridges are its members
#include "GameSource/World/BrnWorldModuleIO.h"
#include "GameSource/Physics/BrnPhysicsModuleIO.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnPlayerVehicleControls.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"    // CgsDev::Log::gpDebugPrint

#include <cstdlib>   // getenv -- the opt-in [crash-exit] dispatch witnesses only
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/Bridges/WorldBridgeEntityModulesToCrash.cpp"

namespace
{
    // [crash-exit] dispatch witnesses -- NOT X360. Opt-in on the BRN_CRASH_RESPONSE_DIAG latch
    // (0/unset == inert); one line per bridge per session, proving the un-parked legs ran.
}

// =================================================================================================
// BridgeInputToCrashModule @ 0x827ADEE8   (25 insns)
//
//   0x827ADF08  bl UpdateInputBuffer::GetPlayerVehicleControls
//   0x827ADF1C  lbz  r11, 0x3B(controls)      \__ the boost/bounce byte, copied straight across
//   0x827ADF20  stbx r11, crashInput, 0xAE80  /
//   0x827ADF24  GetCrashNetworkIn      -> SetNetworkInputInterface
//   0x827ADF38  GetGameActionQueue     -> SetGameActionQueue
//   0x827ADF4C  GetVehicleDriverInput  -> SetVehicleDriverInterface
//   0x827ADF60  GetTimerStatusInterface-> SetTimerStatusInterface     <-- THE SIM TIMESTEP
//
// ⭐ THE TIMER LEG IS WHAT MAKES THE CRASH COUNTDOWN MOVE. CrashModule::TickCrashes reads
// GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep() and subtracts it from every
// RaceCarCrash's mfSecondsBeforeCleanup. Without this bridge the interface stays cleared, the step
// is 0.0f * 1.0f == 0.0f, and the countdown never advances -- a crash would be tracked and then
// linger FOREVER, which looks exactly like the "car freezes at the impact point" symptom this wave
// exists to fix. That would have been a second, subtler version of the same bug.
//
// ⚠️⚠️ NAME DISCREPANCY, RECORDED NOT SILENTLY "FIXED": the byte copied to +0xAE80 is
// `lbz 0x3B(controls)` == offset 59 == PlayerVehicleControls::mbBoostBounce (the SHOWTIME bounce
// button), NOT mbBoost at +0x3A. The crash-side member was named `mbPlayerPressingBoost` by an
// earlier wave from a Hex-Rays local, and the name is kept (nothing else reads it, and the DWARF
// spelling is unverified) -- but the SOURCE is the bounce button and the asm is unambiguous.
// [[diagnostics-that-lie]]: read what a field actually carries, not what its name says.
//
// All five console legs run, in the console's order. The network leg (0x827ADF24/30) and the
// vehicle-driver leg (0x827ADF4C/58) were parked until 2026-09-24 (crash parity FOLLOWUPS 18/19):
// their destinations were console-sized blobs, then real types whose queues were never constructed
// -- InputBuffer_PreScene had no Construct, so CreateIOBuffer<T> bound to the base IOBuffer's. Both
// now pass their real types straight through: SetNetworkInputInterface is the interface's operator=
// (bitset copy + Clear()/Append() per race car's crashing-traffic queue, both ends constructed:
// UpdateInputBuffer::Construct and InputBuffer_PreScene::Construct), SetVehicleDriverInterface the
// console's whole-object copy (0x827A2254 memcpy 0x14B0). Their only readers are the online crash
// paths (ResetCrashedNetworkRaceCars, HandleNetworkCrashingTraffic); offline both carry empty queues.
// =================================================================================================
void WorldModule::BridgeInputToCrashModule(
    BrnWorld::CrashIO::InputBuffer_PreScene* lpCrashInput_PreScene,
    const BrnWorldIO::UpdateInputBuffer* lpWorldInput)
{
    // DWARF (WorldBridgeInputToCrash.cpp) lists the two parameters only. BrnWorldModuleIO.h's
    // PlayerVehicleControls / TimerStatusInterface are the real BrnWorld / CgsSystem types
    // (typedef, h:142 / h:186), so no cast and no local are needed.
    lpCrashInput_PreScene->SetPlayerPressingBoost( lpWorldInput->GetPlayerVehicleControls()->mbBoostBounce );

    // 0x827ADF24 GetCrashNetworkIn -> 0x827ADF30 SetNetworkInputInterface.
    lpCrashInput_PreScene->SetNetworkInputInterface( lpWorldInput->GetCrashNetworkInterface() );

    lpCrashInput_PreScene->SetGameActionQueue(lpWorldInput->GetGameActionQueue());

    // 0x827ADF4C GetVehicleDriverInputInterface -> 0x827ADF58 SetVehicleDriverInterface.
    lpCrashInput_PreScene->SetVehicleDriverInterface( lpWorldInput->GetVehicleDriverInputInterface() );

    lpCrashInput_PreScene->SetTimerStatusInterface( lpWorldInput->GetTimerStatusInterface() );
}

// =================================================================================================
// BridgePhysicsModuleToCrashModule_PostPhysics @ 0x827AB8B0   (17 insns)
//
//   PhysicsModuleIO::OutputBuffer::GetVehicleOutputInterface        -> SetVehicleOutputInterface
//   PhysicsModuleIO::OutputBuffer::GetVehicleManagerOutputInterface -> SetVehicleManagerOutputInterface
//
// ⭐⭐ THE CRASH ENTRY. The second leg carries VehicleManagerOutputInterface, whose
// mRaceCarCrashEventQueue (@+0x3A0) is what VehicleManager::SetRaceCarCrashing has been filling
// since the crash-entry wave landed. Seventeen instructions stood between "the game knows the
// player crashed" and "the crash module knows the player crashed".
// ⚠️ NO null asserts -- unlike its traffic sibling, this console body has none. Do not add them.
// =================================================================================================
void WorldModule::BridgePhysicsModuleToCrashModule_PostPhysics(
    BrnWorld::CrashIO::InputBuffer_PostPhysics* lpCrashInputBuffer_PostPhysics,
    const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer)
{
    lpCrashInputBuffer_PostPhysics->SetVehicleOutputInterface(
        lpPhysicsModuleOutputBuffer->GetVehicleOutputInterface() );
    lpCrashInputBuffer_PostPhysics->SetVehicleManagerOutputInterface(
        lpPhysicsModuleOutputBuffer->GetVehicleManagerOutputInterface() );
}

// =================================================================================================
// BridgeTrafficToCrashModule_PostPhysics @ 0x827AD708   (33 insns)
//
//   two null asserts (WorldBridgeEntityModulesToCrash.cpp:55 / :56), then
//   BrnTrafficIO::OutputBuffer_PostPhysics::GetCrashTrafficInputInterface
//   -> CrashIO::InputBuffer_PostPhysics::SetTrafficInputInterface.
//
// Not on the race-car exit path (it feeds the parked traffic ledger), but it is a 33-instruction
// straight-line copy into a member this tree already models with the real type, so it lands with
// the rest rather than staying a gate for no reason.
// =================================================================================================
void WorldModule::BridgeTrafficToCrashModule_PostPhysics(
    BrnWorld::CrashIO::InputBuffer_PostPhysics* lpCrashInputBuffer_PostPhysics,
    const BrnTraffic::BrnTrafficIO::OutputBuffer_PostPhysics* lpTrafficOutputBuffer_PostPhysics)
{
    CGS_ASSERT_AT(lpCrashInputBuffer_PostPhysics != 0, "lpCrashInputBuffer_PostPhysics", CGS_ARTIST_FILE, 55);          // :55
    CGS_ASSERT_AT(lpTrafficOutputBuffer_PostPhysics != 0, "lpTrafficOutputBuffer_PostPhysics", CGS_ARTIST_FILE, 56);    // :56

    lpCrashInputBuffer_PostPhysics->SetTrafficInputInterface(
        lpTrafficOutputBuffer_PostPhysics->GetCrashTrafficInputInterface() );
}

#undef CGS_ARTIST_FILE
