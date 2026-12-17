// =================================================================================================
// BrnRaceCarEntityModule_ResetPump.cpp -- the RACE-CAR MODULE's half of the reset-on-track round
// trip (resetpump wave, 2026-08-26).
//
//   RaceCarEntityModule::WriteUpdatedAIData             @0x822D1FC8  (172)   PreScene
//   RaceCarEntityModule::SendResetOnTrackRequests       @0x822CE178  (57)    PostScene
//   RaceCarEntityModule::ProcessResetOnTrackResultQueue @0x822F4580  (192)   PrePhysics
//
// ⭐⭐⭐ WHY THESE THREE, AND WHY THEY CLOSE A CAMPAIGN
// The crash exit has run end to end since 2026-08-25: a heavy crash opens a RaceCarCrash, ticks
// its cleanup timer, posts RaceCarCrashCompleteEvent and delivers it to
// ProcessRaceCarCrashCompleteEvents -- which, because the event arrives with mbCrashing == 1,
// takes RaceCar::RequestResetOnTrack and sets mbToBeResetOnTrack. NOTHING IN THIS TREE HAS EVER
// READ THAT FLAG. SendResetOnTrackRequests below is the only function in the whole image that
// does, and the two siblings are the rest of the loop it closes:
//
//   [PreScene ] WriteUpdatedAIData        -> OutputBuffer_PreScene::mRaceCarAIInterface
//               ...also sets mbPlayerDataSet, and AIModule::Update @0x8279B478 wraps its ENTIRE
//               body in that one flag, so without this function the AI module is a no-op.
//   [bridge   ] BridgeRaceCarModuleToAIModule_PreScene   (SetRaceCarAIInterface)
//   [PostScene] SendResetOnTrackRequests  -> OutputBuffer_PostScene::mAIModuleRequestInterface
//   [bridge   ] BridgeRaceCarModuleToAIModule_PostScene  (AppendAIModuleRequestInterface)
//   [AI       ] AIModule::ProcessRequestInterface -> ResetOnTrackManager::PushResetOnTrackRequest
//               AIModule::UpdateResetOnTrackManager -> ResetOnTrackManager::Update
//                 -> ProcessResetOnTrackRequest -> a ResetOnTrackResult on the AI result ring
//   [bridge   ] BridgeAIToEntityModules_PrePhysics       (SetAIModuleResultInterface)
//   [PrePhys  ] ProcessResetOnTrackResultQueue -> ActiveRaceCar::RequestPlaceOnTrack
//               -> PlaceOnTrackManager::PrePhysicsUpdate -> RCEM::ResetActiveRaceCar (all REAL)
//
// Every hop happens inside ONE WorldModule::Update: the post-scene spine runs at
// BrnWorldModule.cpp:2665, the AI input bridges at :2694..:2700, AIModule::Update at :2715, the
// AI -> entity-module bridge at :2755 and RCEM::PrePhysicsUpdate at :2769.
//
// ⭐⭐ AND THE RECOVERY DOES **NOT** DEPEND ON THE AI ROAD NETWORK.
// ResetOnTrackManager::ProcessResetOnTrackRequest resolves every request on this build to
// ResetOnTrackResult::E_STATE_FAILURE (its ComputeInitialCoordinatesStandard refuses at the
// console's own `if (!IsActive()) return false`, because nothing on this build activates an
// AICar). THE FAILURE ARM IS THE CONSOLE'S DESIGNED FALLBACK, not a hole: the consumer below
// answers a FAILURE by calling ActiveRaceCar::GetResetCoords, whose empty-ring arm (asm
// 0x822BF37C) hands back the car's LIVE transform. So the pump recovers the car with the AI
// placement still parked; what the AI would add is a BETTER pose, not the only pose.
//
// CheckForResetOnTrackConditions @0x822CE9E0 is also recovered below as the other
// mbToBeResetOnTrack producer. The console's `if (!(lUpdateSet & 1))` guard around the PostScene
// call site remains documented in PostSceneUpdate's own slice banner.
// =================================================================================================

#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleIO.h"
#include "GameSource/World/AI/SharedIO/BrnRaceCarAIInterfaces.h"      // RaceCarAIInterface
#include "GameSource/World/AI/SharedIO/BrnAIModuleRequestInterface.h" // ResetOnTrackRequest
#include "GameSource/World/AI/SharedIO/BrnAIModuleResultInterface.h"  // ResetOnTrackResult / PlaceOnTrackRequest
#include "SharedClasses/World/BrnCollisionTag.h"                      // BrnWorld::KI_INVALID_SECTION_INDEX (witness)
#include "GameSource/World/AI/BrnAISharedConstants.h"                 // BrnAI::EResetType
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h" // Vehicle::RaceCarState

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"        // gbReadSurfaceProperties, KAB_SURFACE_IS_WATER, KI_MAX_NUM_SURFACES
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.h" // AboveGroundTestResult
#include "GameSource/Physics/PhysicsUtilities/ExternallySimulatedBody.h" // shared Sound hold-spinning debug cell
#include "GameSource/AttribSys/Generated/classes/surface.h"                        // Attrib::Gen::surface (the surface-list tripwire)
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"              // Attrib::FindCollectionWithDefault
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"    // Attrib::StringToKey (the surface-list collection key)
#include "SharedClasses/World/BrnCollisionTag.h"                        // the KU_COLLISION_* masks
#include <cstdlib>                                                      // getenv (the [showtime-ai] witness)
#define CGS_ARTIST_FILE_BRNRACECARENTITYMODULE_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.cpp"
#define CGS_ARTIST_FILE_BRNRACECAR_H "..\\..\\..\\GameSource\\World/EntityModules/RaceCarEntityModule/BrnRaceCar.h"

namespace BrnWorld
{

namespace
{
    // flt_82F31928, READ OUT OF THE IMAGE (0x3EE4E26D). The console scales the physics
    // snapshot's mfSpeedMPH by it before publishing the AI's per-car speed: 0.44704 is
    // exactly miles-per-hour -> metres-per-second, so the AI's mafSpeeds[] is in m/s.
    const f32 KF_MPH_TO_METRES_PER_SECOND_RESETPUMP = 0.44704f;

    // flt_82FAD610. ProcessResetOnTrackResultQueue's FAILURE arm clamps the requested reset
    // speed to this: `fsubs f12, speed, K ; fsel f1, f12, K, speed` == min(speed, K)
    // (0x822F46C4..0x822F46DC).
    //
    // ⛔ IT IS NOT 0.0 (corrected 2026-09-22, crash-parity FX-RCEM). The word is BSS and reads
    // 0.0 out of the image, and the export-set scan found only this reader -- but its writer is a
    // CRT dynamic initialiser, which no export covers (tools/re/findinit.py: two sites, the
    // reader and `stfs` @0x82C4BB28): the thunk 0x82C4BB10..0x82C4BB2C stores
    // flt_82F31928 (0.44704) * flt_820149B0 (10.0) == 10 mph in m/s. The DWARF name is
    // KF_RESET_ON_TRACK_SPEED_FAILURE (BrnRaceCarEntityModule.cpp:231), first of the four
    // reset speeds that bank initialises in declaration order (then 50, 75 and 120 mph). The 0.0
    // placed every FAILURE-recovered car at rest; the console rolls it back in at up to 10 mph.
    const f32 KF_FAILURE_RESET_SPEED_CAP = 0.44704f * 10.0f;

    // The console's `li r5, 0x25 ; li r6, 1` game event: type 37, payload size 1 -- i.e. an
    // EMPTY CgsModule::Event derivative (sizeof(empty struct) == 1), raised on the frame the
    // PLAYER's car is placed on track. ⚠️ The symbolic name is NOT recovered: no enum in the
    // DecFIGS dump or in this tree gives 37 a name in the race-car module's game-event space.
    // Quoted as the console's literal, with the console's size.
    const s32 KI_GAME_EVENT_PLAYER_PLACED_ON_TRACK = 37;
}

// =================================================================================================
// WriteUpdatedAIData @0x822D1FC8
//
// Console order (r28 == this, r19 == the interface, r22 == the loop index):
//   0x822D1FEC  ai = lpOutput->GetRaceCarAIInterface()          (write-locked accessor)
//   0x822D1FFC  if (mePlayerActiveRaceCarIndex == -1) return    (the whole body is inside this)
//   0x822D2020  assert(mePlayerActiveRaceCarIndex >= 0)                  (:5533)
//   0x822D2044  car = GetActiveRaceCar(mePlayerActiveRaceCarIndex)
//   0x822D2080  ai->SetPlayerActiveRaceCarData(car->GetPosition(), car->GetDirection(), index)
//   0x822D20C0  for (i = 0; i < 8; ++i)                                  (BurnoutConstants.h:39)
//   0x822D20D0    if (!GetActiveRaceCar(i)->IsActive()) continue
//   0x822D20E4    assert(IsAttached())                          (BrnActiveRaceCar.h:1096)
//   0x822D2110    assert(&mPhysicsState != NULL)                         (:5553)
//   0x822D2130    showtime = (i == mePlayerActiveRaceCarIndex) && mCrashPlayManager.IsInShowtime()
//   0x822D2158    inAir    = mPhysicsState.mfTimeInAir > 0.0f            (phys+0x404)
//   0x822D216C    drifting = mPhysicsState.mfTimeDrifting > 0.0f         (car +0x4E0)
//   0x822D2170    touchPlayer / touchCar / frontRayOccluded              (+0x773/+0x772/+0x530)
//   0x822D21B8    onStartLine = (meRaceStartState == 0)                  (+0x77C)
//   0x822D2230    ai->UpdateActiveRaceCarData(...)
//
// ⚠️ THE ARGUMENT ORDER OF THE EIGHT BOOLS IS THE ONE THING HERE THAT NOTHING BUT THE ASM
// PINS -- see the banner on the declaration in BrnRaceCarAIInterfaces.h. The caller's five
// stack slots are at r1+0x6F/0x77/0x7F/0x87/0x8F and IDA prints them as var_101/var_F9/var_F1/
// var_E9/var_E1, i.e. IN DESCENDING NAME ORDER. Read that list top-to-bottom as ascending and
// "touching player" lands in the on-start-line slot, silently.
// =================================================================================================
void RaceCarEntityModule::WriteUpdatedAIData( RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput )
{
    CGS_ASSERT( lpOutput != 0, "lpOutput != NULL" );
    if( lpOutput == 0 )
    {
        return;
    }

    BrnAI::AIModuleIO::RaceCarAIInterface* lpAI = lpOutput->GetRaceCarAIInterface();

    if( mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID )
    {
        return;
    }
    CGS_ASSERT_AT( mePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "mePlayerActiveRaceCarIndex >= 0", CGS_ARTIST_FILE_BRNRACECARENTITYMODULE_CPP, 5533);   // X360 :5533

    {
        const ActiveRaceCar* lpPlayerCar = GetActiveRaceCar( mePlayerActiveRaceCarIndex );

        lpAI->SetPlayerActiveRaceCarData( lpPlayerCar->GetPosition(),
                                          lpPlayerCar->GetDirection(),
                                          mePlayerActiveRaceCarIndex );
    }

    for( s32 liCar = 0; liCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liCar )
    {
        const EActiveRaceCarIndex leCar = static_cast<EActiveRaceCarIndex>( liCar );
        const ActiveRaceCar* lpCar = GetActiveRaceCar( leCar );

        if( !lpCar->IsActive() )
        {
            continue;
        }

        CGS_ASSERT( lpCar->IsAttached(), "IsAttached()" );   // BrnActiveRaceCar.h:1096
        if( !lpCar->IsAttached() )
        {
            continue;
        }

        const BrnPhysics::Vehicle::RaceCarState* lpPhysicsState = lpCar->GetPhysicsState();
        CGS_ASSERT_AT(lpPhysicsState != 0, "lpPhysicsState", CGS_ARTIST_FILE_BRNRACECARENTITYMODULE_CPP, 5553);   // X360 :5553

        // 0x822D2130..0x822D2154: `cmpw r22, player ; bne -> 0` then `lbzx r11, r28, 0x1823D`
        // with r28 == this -- module +0x1823D is mCrashPlayManager (+0x180F0) . mbIsInShowtime
        // (+0x14D), the byte HandlePrepareForModeAction's showtime arm sets (@0x823099C8) and
        // HandleStopModeAction clears (@0x82307BE4).
        const bool lbIsInShowtime =
            ( leCar == mePlayerActiveRaceCarIndex ) && mCrashPlayManager.IsInShowtime();

        lpAI->UpdateActiveRaceCarData(
            leCar,
            lpPhysicsState->mTransform,                                  // phys +0x1F0
            lpPhysicsState->mLinearVelocity,                             // phys +0x330 (v1)
            lpPhysicsState->mfSpeedMPH * KF_MPH_TO_METRES_PER_SECOND_RESETPUMP,    // phys +0x3CC * 0.44704
            lpCar->GetCurrentAISection(),                                // car  +0x73E
            lpPhysicsState->mfTimeInAir    > 0.0f,                       // phys +0x404
            lpPhysicsState->mbCrashing,                                  // phys +0x44A
            lbIsInShowtime,
            lpCar->IsOnStartLine(),                                      // car  +0x77C == 0
            lpPhysicsState->mfTimeDrifting > 0.0f,                       // phys +0x400
            lpPhysicsState->mbIsFrontRayOccluded,                        // phys +0x450
            lpCar->IsTouchingAnotherRaceCar(),                           // car  +0x772
            lpCar->IsTouchingPlayer() );                                 // car  +0x773
    }
}

// =================================================================================================
// SendResetOnTrackRequests @0x822CE178
//
//   0x822CE18C  requests = lpOutput->GetAIModuleRequestInterface()
//   0x822CE1B8  for (i = 0; i < 35; ++i)                        (BurnoutConstants.h:84)
//   0x822CE1C8    assert(car->muType < E_RACE_CAR_TYPE_COUNT)   (BrnRaceCar.h:482)
//   0x822CE1EC    if (car->muType == E_RACE_CAR_TYPE_INACTIVE) continue
//   0x822CE1F8    if (!car->mbToBeResetOnTrack) continue
//   0x822CE208    ResetOnTrackRequest::Construct(&req, i, car->mfResetOnTrackSpeed(+0x84),
//                                                car->mfResetOnTrackDistance(+0x88),
//                                                car->meResetOnTrackType(+0x8C))
//   0x822CE224    requests->mResetOnTrackRequestQueue.AddEvent(req)
//
// ⚠️ THE FLAG IS **NOT** CLEARED HERE. The console leaves mbToBeResetOnTrack set and clears it
// on the RESULT side (ProcessResetOnTrackResultQueue's `stb r19, 0x90(r31)`), so a request that
// the AI never answers is re-sent every frame until it is. Reproduced as-is: clearing it here
// would silently turn a retry into a single shot.
// =================================================================================================
void RaceCarEntityModule::SendResetOnTrackRequests(
        RaceCarEntityModuleIO::OutputBuffer_PostScene* lpOutput )
{
    // 0x822CE188..0x822CE18C: the console calls GetAIModuleRequestInterface on lpOutput with no null test.
    BrnAI::AIModuleIO::AIModuleRequestInterface* lpAIResquestInterface =
        lpOutput->GetAIModuleRequestInterface();

    for( EGlobalRaceCarIndex leGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0;
         leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT;
         ++leGlobalRaceCarIndex )
    {
        RaceCar* lpRaceCar = GetGlobalRaceCar( leGlobalRaceCarIndex );

        // 0x822CE1C8..0x822CE1F4: IsActive's own muType tripwire (BrnRaceCar.h:482), then muType != INACTIVE.
        if( lpRaceCar->IsActive() && lpRaceCar->ToBeResetOnTrack() )
        {
            lpAIResquestInterface->RequestResetOnTrack( leGlobalRaceCarIndex,
                                                        lpRaceCar->GetResetOnTrackSpeed(),
                                                        lpRaceCar->GetResetOnTrackDist(),
                                                        lpRaceCar->GetResetOnTrackType() );
        }
    }
}

// =================================================================================================
// ProcessResetOnTrackResultQueue @0x822F4580 -- the CONSUMER, both rings.
//
// ---- ring 1: the reset-on-track RESULTS (0x822F45CC..0x822F4730) -------------------------------
//   results = lpInput->GetAIModuleResultInterface()          (0x822B5800, this+196656)
//   for (i = 0; i < results->mResetPosResultEventQueue.miLength; ++i)
//     r   = queue.GetEvent(i)
//     car = GetGlobalRaceCar(r.meGlobalRaceCarIndex)          (r +0x24)
//     car->mbToBeResetOnTrack = false                         (stb 0x90 -- ⭐ ALWAYS, even when
//                                                              the car is not placeable)
//     assert(car->muType < E_RACE_CAR_TYPE_COUNT)
//     if (car->muType == E_RACE_CAR_TYPE_INACTIVE || car->mpActiveRaceCar == 0) continue
//     ac = car->GetActiveRaceCar()
//     if (r.meState == E_STATE_SUCCESS)                       (r +0x20 == 0)
//         ac->RequestPlaceOnTrack(r.mResetPosition, r.mResetDirection, r.mfResetSpeed)
//     else
//         ac->GetResetCoords(&pos, &dir)                      (r4 == pos, r5 == dir)
//         ac->RequestPlaceOnTrack(pos, dir, min(r.mfResetSpeed, flt_82FAD610))
//     if (ac == GetActiveRaceCar(mePlayerActiveRaceCarIndex))
//         lpOutput->GetGameEventQueue()->AddEvent(<empty>, 37, 1)
//         lpOutput->GetPlayerResetInterface()->SetPlayerResetPos(ac->mPlaceOnTrackPosition)
//
// ⭐ THE ARGUMENT ORDER OF GetResetCoords IS LOAD-BEARING AND THE ASM IS THE ONLY WITNESS:
// `addi r5, r1, var_B0 ; addi r4, r1, var_A0` -- r4 (var_A0) is the POSITION out-parameter and
// r5 (var_B0) the DIRECTION, and the RequestPlaceOnTrack that follows loads v1 from var_A0 and
// v2 from var_B0. Swap them and the car is placed at its own facing vector, i.e. within a metre
// or two of the world origin, which is exactly the failure four earlier briefs PREDICTED for
// this arm for an unrelated (and now retracted) reason.
//
// ⭐ AND THE FAILURE ARM IS NOT AN ERROR PATH. It recovers every car the AI cannot place --
// measured 2026-09-22 over two Road Rage runs: 84 of 227 applied results were FAILURE (own reset
// coords), the rest SUCCESS -- so its speed cap (KF_FAILURE_RESET_SPEED_CAP, 10 mph) decides how
// a large share of rivals come back after a reset.
//
// ---- ring 2: the place-on-track REQUESTS (0x822F4734..0x822F486C) ------------------------------
//   The same shape over results->mPlaceOnTrackRequestQueue (the console reaches it as
//   `interface + 0x1810`, which is exactly sizeof(EventQueue<ResetOnTrackResult,128>) ==
//   0x10 + 128*48 -- i.e. the SECOND member, by name here). No GetResetCoords arm: a
//   place-on-track request always carries its own pose. The console prints
//   "Calling RequestPlaceOnTrack\n" through the dev log on every one; kept.
// =================================================================================================
void RaceCarEntityModule::ProcessResetOnTrackResultQueue(
        const RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpInput,
        RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpOutput )
{
    CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", CGS_ARTIST_FILE_BRNRACECARENTITYMODULE_CPP, 1539);   // X360 :1539

    // ---- ring 1: reset-on-track results ----------------------------------------------------- DWARF :1512
    // ARTIST calls GetAIModuleResultInterface (0x822B5800) at 0x822F45CC for this ring and again at 0x822F4738 for
    // ring 2: the interface is not held in a local (DWARF names only the two queues). No null test of the
    // interface or of lpOutput exists in the console body (0x822F45C8..0x822F4730).
    const BrnAI::AIModuleIO::AIModuleResultInterface::ResetOnTrackResultQueue* lpResetOnTrackResultQueue =
        lpInput->GetAIModuleResultInterface()->GetResetOnTrackResultQueue();

    for( s32 liEventIndex = 0; liEventIndex < lpResetOnTrackResultQueue->GetLength(); ++liEventIndex )   // :1513
    {
        const BrnAI::AIModuleIO::ResetOnTrackResult* lpResult = &lpResetOnTrackResultQueue->GetEvent( liEventIndex );   // :1517

        RaceCar* lpRaceCar = GetGlobalRaceCar( lpResult->GetGlobalRaceCarIndex() );   // :1518

        // The console clears the pending flag FIRST and unconditionally (stb 0x90, 0x822F4634): the
        // request has been answered whether or not the car can be placed.
        lpRaceCar->ClearResetOnTrack();

        // 0x822F4630..0x822F4684: the IsActive muType tripwire (BrnRaceCar.h:482) and the muType / mpActiveRaceCar test.
        if( lpRaceCar->HasActiveRaceCar() )
        {
            ActiveRaceCar* lpActiveRaceCar = lpRaceCar->GetActiveRaceCar();   // :1528 (0x822F468C, a call)

            if( lpResult->GetState() == BrnAI::AIModuleIO::ResetOnTrackResult::E_STATE_SUCCESS )
            {
                lpActiveRaceCar->RequestPlaceOnTrack( lpResult->GetResetPosition(),
                                                      lpResult->GetResetDirection(),
                                                      lpResult->GetResetSpeed() );
            }
            else
            {
                // ⭐ THE ARGUMENT ORDER OF GetResetCoords IS LOAD-BEARING AND THE ASM IS THE ONLY WITNESS:
                // `addi r5, r1, 0x60 ; addi r4, r1, 0x70` -- r4 (0x70) is the POSITION out-parameter and r5
                // (0x60) the DIRECTION, and the RequestPlaceOnTrack that follows loads v1 from 0x70 and v2
                // from 0x60. The speed is rw::math::fpu::Min<float> (`fsubs ; fsel`, 0x822F46C8..0x822F46DC).
                Vector3 lPosition;    // :1540
                Vector3 lDirection;   // :1541
                lpActiveRaceCar->GetResetCoords( &lPosition, &lDirection );
                lpActiveRaceCar->RequestPlaceOnTrack( lPosition, lDirection,
                    rw::math::fpu::Min<f32>( lpResult->GetResetSpeed(), KF_FAILURE_RESET_SPEED_CAP ) );
            }

            if( lpActiveRaceCar == GetPlayerActiveRaceCar() )
            {
                // The console's payload-less game event: `li r5, 0x25 ; li r6, 1` on a stack
                // slot it never writes (an empty CgsModule::Event derivative is one byte). A
                // zero byte is passed here rather than an uninitialised one -- the consumer
                // reads the TYPE, not the payload, and an uninitialised byte on a shared queue
                // is how a plausible wrong value gets read as data later.
                const u8 lu8EmptyEvent = 0;
                lpOutput->GetGameEventQueue()->AddEvent(
                    reinterpret_cast<const CgsModule::Event*>( &lu8EmptyEvent ),
                    KI_GAME_EVENT_PLAYER_PLACED_ON_TRACK, 1 );

                lpOutput->GetPlayerResetInterface()->SetPlayerResetPos(
                    lpActiveRaceCar->GetPlaceOnTrackPosition() );
            }
        }
    }

    // ---- ring 2: place-on-track requests ---------------------------------------------------- DWARF :1558
    const BrnAI::AIModuleIO::AIModuleResultInterface::PlaceOnTrackRequestQueue* lpPlaceOnTrackRequestQueue =
        lpInput->GetAIModuleResultInterface()->GetPlaceOnTrackRequestQueue();

    for( s32 liEventIndex = 0; liEventIndex < lpPlaceOnTrackRequestQueue->GetLength(); ++liEventIndex )
    {
        const BrnAI::AIModuleIO::PlaceOnTrackRequest* lpRequest = &lpPlaceOnTrackRequestQueue->GetEvent( liEventIndex );   // :1562

        RaceCar* lpRaceCar = GetGlobalRaceCar( lpRequest->GetGlobalRaceCarIndex() );   // :1563

        // The console inlines HasActiveRaceCar (assert h:482) and GetActiveRaceCar (IsInWorld's own assert h:547, then the
        // "IsInWorld()" assert h:401) here: 0x822F4788..0x822F4820.
        if( lpRaceCar->HasActiveRaceCar() )
        {
            ActiveRaceCar* lpActiveRaceCar = lpRaceCar->GetActiveRaceCar();   // :1568

            if( ( CgsDev::Message::gxMessageFilterFlags & 1 ) != 0 )   // 0x822F4820..0x822F482C
            {
                *CgsDev::Log::gpDebugPrint << "Calling RequestPlaceOnTrack\n";
            }

            lpActiveRaceCar->RequestPlaceOnTrack( lpRequest->GetResetPosition(),
                                                  lpRequest->GetResetDirection(),
                                                  lpRequest->GetResetSpeed() );
        }
    }
}

// =================================================================================================
// RaceCarEntityModule::CheckForResetOnTrackConditions @0x822CE9E0 (305 X360 instructions)
//
// ⭐ THE OTHER PRODUCER OF mbToBeResetOnTrack, and the piece this file's own banner named as
// missing. It had NO DEFINITION ANYWHERE IN THE TREE (tools/re/hasbody.py) until now: the crash
// pump above answers a FINISHED CRASH; this is the per-frame watchdog that answers everything
// else that can strand a car -- drowning, a super-fatal surface, wedging, a force-reset, falling
// out of the world, or hanging in the air.
//
// ⛔ IT IS NOT A ROLL SUSPECT, and this is why -- so the next wave does not re-open it. Every arm
// that could fire during a wall wreck is gated against exactly that: the wedged arm is ANDed with
// `!mbCrashing`, and the in-air arm needs mfTimeInAir > 10 s, which a crashing car does not
// accumulate. Measured over this wave's crash sweep, not one recorded crash reached this reset.
//
// SIX CONDITIONS, in the console's own order (lbNeedsReset == r27):
//
//  (1) THE SURFACE UNDER THE CAR (0x822CEC14..0x822CED6C). If the above-ground line test's
//      intersection point is at or above (mvfLowestPointWorldSpace - mfResetOnWaterHeight) --
//      i.e. the car really is standing on the thing it hit -- consult that surface's tag:
//        * WATER (KAB_SURFACE_IS_WATER[surfaceId]):
//            crashing -> mbCrashedIntoWater = true, reset NOW;
//            driving  -> if mfTimeInWater > 1 s: zero the timer, mbIsWrecked = true, reset;
//                        either way mbCrashedIntoWater = true.
//        * else SUPER-FATAL (CollisionTag bit 12): mbIsWrecked = true, reset.
//  (2) mbIsWedgedInWorld && !mbCrashing            (0x822CED6C..0x822CED84)
//  (3) mbForceReset                                (0x822CED88..0x822CED94)
//  (4) position.y < -100 m, fell out of the world  (0x822CED98..0x822CEDEC)
//  (5) mfTimeInAir > 10 s, hung in the air         (0x822CEDF0..0x822CEE40)
//  then RaceCar::RequestResetOnTrack(0.0f, E_RESET_TYPE_STANDARD, 0.0f).
//
// ⚠️⚠️ ARM (5) IS AN ASSIGNMENT, NOT AN OR. The asm writes the flag outright
// (`clrlwi r27, r11, 24` @0x822CEE40), so a car airborne for more than ten seconds has every
// earlier verdict OVERWRITTEN -- including (4)'s "fell out of the world", the case most likely to
// co-occur with it. That is the console's behaviour, transcribed; no defect is being claimed.
// Its showtime term is `bne` at 0x822CEE28: IN showtime -> do NOT reset (flying is the point of
// showtime). Hex-Rays renders the pair as `if (A || (v36=1, B)) v36 = 0;`, which agrees -- but
// both terms were re-read off the asm, because it is the asm that decides.
//
// ⭐ THE CALL'S ARGUMENT LIST IS THE PPC FLOAT RULE, not a mystery. The asm sets r3, r5 = 1,
// f1 = f2 = 0.0 and leaves r4/r6 untouched, which is exactly
// RequestResetOnTrack(f32 speed -> f1 [eats r4], EResetType -> r5, f32 distance -> f2 [eats r6]).
// Hex-Rays' invented `v29 // r4` parameter is the consumed-but-unwritten GPR slot.
//
// THREE CONSTANTS, READ OUT OF THE IMAGE (tools/re/x360rd.py), not inferred:
//   flt_82014898 == 0xC2C80000 == -100.0f            the world floor
//   flt_820149B0 == 0x41200000 ==   10.0f            the in-air timeout, seconds
//   flt_82014460 == 0x34000000 == 1.1920929e-07f     FLT_EPSILON, the surface-list tripwire
//
// THE PROLOGUE (0x822CE9F0..0x822CEB34) is a pure DEV TRIPWIRE and is transcribed as one: it
// re-resolves mSurfaceList onto the surfacelist class's default collection, reads element 1 of a
// list attribute as a RefSpec, builds an Attrib::Gen::surface over the collection that RefSpec
// names, and asserts the leading quad of that surface's attribute data is not all-but-zero
// ("Surface list appears to be corrupt", BrnRaceCarEntityModule.cpp:2516). No gameplay effect;
// it is here because the console does it every frame.
// =================================================================================================
namespace
{
    // qword_82FAD4F0 -- the collection key the console passes beside the surfacelist class key.
    // ⭐ IT IS NOT ZERO. The image byte is 0 because the slot is written by a CRT static
    // initialiser (the thunk @0x82C4B988: StringToKey("340654") -> std qword_82FAD4F0), and the
    // same slot is what WorldEntityModule::PrepareSurfaceList @0x822F9C58 loads for ITS bind.
    // Read as 0 it selected the class's default collection, which carries no "Surfaces"
    // attribute, so the lookup fell through to DefaultDataArea's zeroed RefSpec and the tripwire
    // reported "Surface list appears to be corrupt" on every boot while the world module's bind
    // of the very same list resolved 20 surfaces. Found with the lis/@l pair sweep
    // (tools/re/findinit.py): three readers, one writer in the CRT init bank.
    const u64 KU_SURFACE_LIST_COLLECTION_KEY = Attrib::StringToKey( "340654" );

    // The attribute key the watchdog reads off mSurfaceList, built by the asm at
    // 0x822CEA28..0x822CEA40 (`lis -0xC26 / ori 0x7F1F` low, `lis 0xADC / ori 0xE56E` high,
    // insrdi). Its NAME is not recovered -- an AttribSys key is a hash -- but the shape is:
    // element index 1 of a list attribute whose element type is Attrib::RefSpec.
    const u64 KU_SURFACE_LIST_ENTRY_ATTRIBUTE = 0x0ADCE56EF3DA7F1Full;

    // The console's `Attrib::DefaultDataArea(0x18)` fallback when the attribute is absent: the
    // null-element area for one RefSpec (attribinstance.h:171 records the same 24 bytes).
    const u32 KU_REF_SPEC_DATA_AREA_BYTES = 0x18u;

    const f32 KF_FELL_OUT_OF_WORLD_HEIGHT   = -100.0f;                     // 0x82014898 (flt_82014898)
    const f32 KF_MAX_TIME_IN_AIR            = 10.0f;                       // 0x820149B0 (flt_820149B0)

}

void RaceCarEntityModule::CheckForResetOnTrackConditions()
{
    // ---- the surface-list tripwire (0x822CE9F0..0x822CEB34) --------------------------------
    {
        mSurfaceList.Change( Attrib::FindCollectionWithDefault(
                                 Attrib::Gen::surfacelist::KU_SURFACELIST_CLASS_KEY,
                                 KU_SURFACE_LIST_COLLECTION_KEY ) );

        void* lpEntry = mSurfaceList.GetAttributePointer( KU_SURFACE_LIST_ENTRY_ATTRIBUTE, 1u );
        if( lpEntry == 0 )
        {
            lpEntry = Attrib::DefaultDataArea( KU_REF_SPEC_DATA_AREA_BYTES );
        }

        Attrib::RefSpec* lpRefSpec = static_cast<Attrib::RefSpec*>( lpEntry );
        Attrib::Gen::surface lSampleSurface(
            const_cast<Attrib::Collection*>( lpRefSpec->GetCollection() ), 0 );

        // DWARF :2470 lSampleColour (Vector4). ARTIST 0x822CEA70..0x822CEAA8: `vspltisw -1 ; vslw` sign mask,
        // `vandc` of the sample's four floats (lvx128 from the surface's data), `vcmpgtfp.` against the splat of
        // flt_82014460 (EPSILON, IsZero's default tolerance), CR6 "all false" read back -> rw::math::vpu::IsZero(Vector4).
        // The failure is a stream assert (0x822CEAC0..0x822CEB2C: gpcMessageBuffer + the string at 0x82012D20),
        // line 0x9d4 == 2516.
        Vector4 lSampleColour = lSampleSurface.DebugRenderColor();
        CGS_ASSERT_STREAM_AT( !rw::math::vpu::IsZero( lSampleColour ),
                    "Surface list appears to be corrupt", CGS_ARTIST_FILE_BRNRACECARENTITYMODULE_CPP, 2516 );  // :2516
    }

    // ---- the per-car walk (0x822CEB94..0x822CEE94) ------------------------------------------
    // The loop-guard assert ("leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT", BurnoutConstants.h:39)
    // lives in EActiveRaceCarIndex's committed range-guarded operator++, exactly as it does in
    // WorldModule::BridgeInputToEntityModules.
    for( EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++ )
    {
        ActiveRaceCar* lpActiveRaceCar = GetActiveRaceCar( leActiveRaceCarIndex );   // DWARF :2476

        bool lbResetRequired = false;                                               // DWARF :2478

        if( !lpActiveRaceCar->IsActive() )
        {
            continue;
        }

        const BrnPhysics::Vehicle::RaceCarState* lpPhysicsState = lpActiveRaceCar->GetPhysicsState();   // DWARF :2484 (BrnActiveRaceCar.h:1096)
        RaceCar* lpGlobalRaceCar = lpActiveRaceCar->GetGlobalRaceCar();                              // DWARF :2485 (BrnActiveRaceCar.h:1089)

        // (1) THE SURFACE THE CAR IS STANDING ON. DWARF :2489 lAboveGroundTest is a COPY of the physics state's
        // AboveGroundTestResult (ARTIST 0x822CEC14..0x822CEC74: a 16-byte vector load/store of +0x1C0 and four
        // ld/std pairs over +0x1D0..+0x1EF into the stack). The console splats mfResetOnWaterHeight, subtracts it
        // from the whole mvfLowestPointWorldSpace and compares the intersection point's .y against every lane
        // (vcmpgefp. read on CR6 bit 0 == ALL), 0x822CEC78..0x822CEC9C.
        BrnPhysics::Vehicle::AboveGroundTestResult lAboveGroundTest = lpPhysicsState->mAboveGroundTestResult;

        if( lAboveGroundTest.mIntersectionPosition.GetY() >=
            ( lpActiveRaceCar->mvfLowestPointWorldSpace - rw::math::vpu::VecFloat( mfResetOnWaterHeight ) ) )
        {
            // DWARF :2497 lCollisionTag / :2498 lu8SurfaceId. mCollisionTag is a BrnWorld::CollisionTag
            // (BrnSimpleVehiclePhysics.h:57), so the surface id and the super-fatal flag come from its own
            // accessors: GetSurfaceId == `srwi 4 ; clrlwi 26` (0x822CECA8/0x822CECB0), IsSuperFatal ==
            // `srwi 12 ; clrlwi 31` on the copy stored at 0x50(r1) (0x822CED50..0x822CED58).
            BrnWorld::CollisionTag lCollisionTag = lAboveGroundTest.mCollisionTag;
            const u8 lu8SurfaceId = lCollisionTag.GetSurfaceId();

            CGS_ASSERT_AT( BrnPhysics::Vehicle::gbReadSurfaceProperties,
                        "BrnPhysics::Vehicle::gbReadSurfaceProperties" , CGS_ARTIST_FILE_BRNRACECARENTITYMODULE_CPP, 2551);   // :2551

            // The console indexes byte_82FB7DF4 with the raw 6-bit id and no range test
            // (0x822CECD8..0x822CECDC: `clrlwi r11,r30,0x18 ; lbzx r11,r11,r16`, straight into the compare).
            if( BrnPhysics::Vehicle::KAB_SURFACE_IS_WATER[lu8SurfaceId] )
            {
                // The latches are written BARE, as the console writes them -- see the friend
                // grant at the top of BrnActiveRaceCar.h, whose note already cites this
                // function's two stores at 0x822CED44 / 0x822CED64.
                // IsCrashing(): the inlined header accessor with its IsAttached() assert (BrnActiveRaceCar.h:1418,
                // 0x822CECE8..0x822CED10), then the byte at +0x52A (0x822CED14).
                if( lpActiveRaceCar->IsCrashing() )
                {
                    lpActiveRaceCar->mbCrashedIntoWater = true;             // stb 1, 0x783
                    lbResetRequired = true;
                }
                else
                {
                    // DWARF :2511 kfTimeInWaterBeforeReset, flt_82001C98 (0x822CED28..0x822CED34).
                    const f32 kfTimeInWaterBeforeReset = 1.0f;
                    if( lpActiveRaceCar->mfTimeInWater > kfTimeInWaterBeforeReset )
                    {
                        lpActiveRaceCar->mfTimeInWater = 0.0f;           // stfs f31, 0x784, flt_82001CC0
                        lpActiveRaceCar->mbIsWrecked   = true;              // stb 1, 0x782
                        lbResetRequired = true;
                    }
                    lpActiveRaceCar->mbCrashedIntoWater = true;             // stb 1, 0x783
                }
            }
            else if( lCollisionTag.IsSuperFatal() )
            {
                lpActiveRaceCar->mbIsWrecked = true;                        // stb 1, 0x782
                lbResetRequired = true;
            }
        }

        // (2) wedged, and not already being handled as a crash.
        if( lpPhysicsState->mbIsWedgedInWorld && !lpPhysicsState->mbCrashing )
        {
            lbResetRequired = true;
        }

        // (3) the physics side asked for it outright.
        if( lpPhysicsState->mbForceReset )
        {
            lbResetRequired = true;
        }

        // (4) fell out of the world: `vcmpgtfp.` of the splat of flt_82014898 against the Y splat of the
        // returned position (0x822CEDA0..0x822CEDE8), all lanes -> operator< on the Y lane.
        if( lpActiveRaceCar->GetPosition().GetY() < KF_FELL_OUT_OF_WORLD_HEIGHT )
        {
            lbResetRequired = true;
        }

        // (5) hung in the air. ⚠️ ASSIGNS lbResetRequired -- see the banner. The showtime term is
        // `lbzx r11, r21, 0x1823D` @0x822CEE18..0x822CEE20 with r21 == this: module +0x1823D is
        // mCrashPlayManager (+0x180F0) . mbIsInShowtime (+0x14D).
        if( lpPhysicsState->mfTimeInAir > KF_MAX_TIME_IN_AIR && !mPlayerVehicleControls.mbReset )
        {
            lbResetRequired = ( !mCrashPlayManager.IsInShowtime()
                          && BrnPhysics::KI_HOLD_CAR_SPINING_IN_AIR == 0 );
        }

        if( lbResetRequired )
        {
            lpGlobalRaceCar->RequestResetOnTrack( 0.0f, BrnAI::E_RESET_TYPE_STANDARD, 0.0f );   // flt_82001CC0 (f31)
        }
    }
}

}   // namespace BrnWorld

#undef CGS_ARTIST_FILE_BRNRACECARENTITYMODULE_CPP
#undef CGS_ARTIST_FILE_BRNRACECAR_H
