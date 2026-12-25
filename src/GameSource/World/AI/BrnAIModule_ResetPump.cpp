
// =================================================================================================
// BrnAIModule_ResetPump.cpp -- the AI MODULE's half of the reset-on-track round trip
// (resetpump wave, 2026-08-26).
//
//   BrnAI::AIModule::Update                    @0x8279B478  (a MINIMAL-COMPLETE SLICE)
//   BrnAI::AIModule::ProcessRequestInterface   @0x8278A7A8  (the request drain; a SLICE)
//   BrnAI::AIModule::UpdateResetOnTrackManager @0x8279ABB0  (the manager tick; a SLICE)
//   BrnAI::AIModule::GetAICar                  @0x82765AD0  (whole)
//
// ⭐⭐⭐ WHY Update IS A SLICE AND NOT A STUB, AND WHY THE SLICE IS THE RIGHT SHAPE
// The console's Update is a 25-callee per-frame spine over the whole opponent AI: driver
// updates, route requests, traffic sorting, in/out-of-range vehicle export, BuzzBy. Every one of
// those callees is ABSENT from this tree and most of them reach the AIDriver / AICar interiors
// that BrnAICar.h still models as explicit pads. Reproducing the spine would mean 6,000+ lines
// of code that cannot run.
//
// What CAN run, today, is the reset-on-track pump -- and it is a self-contained sub-chain of the
// same body, in the console's own order:
//     ProcessRequestInterface(input, output, updateSet)      (console call at 0x8279B838)
//     lfTime = simTimer.mTime.seconds + simTimer.mTime.fraction   (0x8279B844..0x8279B86C)
//     UpdateResetOnTrackManager(output->GetAIModuleResultInterface(), lfTime)  (0x8279B87C)
// Both calls sit INSIDE the console's `if (mbPlayerDataSet)` gate, which this slice reproduces
// rather than skips -- that flag is the console's own "is there a player car to reason about",
// and RCEM::WriteUpdatedAIData (landed this wave) is the only thing that raises it.
//
// ⛔ [HISTORY 2026-08-26 -- every leg below has landed since (aiwave 2026-09-03; PausedUpdate
// whole 2026-09-22)] THE FOURTEEN LEGS THIS SLICE DID NOT RUN, named so nobody re-derives
// the list: PausedUpdate @0x8279A1E0 · the transient RouteMapModuleIO "Route" input buffer
// (created at 0x8279B4F8, destroyed at the tail) · HandleGameActions @0x82791FD0 ·
// HandleManagementEvents @0x82798620 · StoreDrivenCarData @0x827957F0 · SortTrafficIntoAICars
// @0x8278A970 · the RaceRouteRequest append · UpdateCars @0x8279A518 · RouteRequestManager::Update
// @0x82797FA8 · RouteMapModule::Update (vtbl+68) · UpdateCarRoutes @0x827955F0 · the RouteResponse
// append · UpdateDrivers @0x8279B148 · ProcessAIVehicleInputs @0x82795E10 ·
// ProcessOutOfRangeVehicles @0x8276E910 · ProcessInRangeVehicles @0x8276EA18 · ExportCarData
// @0x8276EB28 · BuzzBy::Update @0x8278B8C8 and its game-event 113 tail. NONE of them is on the
// reset-on-track path, and every one of them is an ABSENT function, not a dropped call.
// DELETE-WHEN the AIDriver/AICar stack lands.
//
// =================================================================================================

#include "GameSource/World/AI/BrnAIModule.h"
#include "GameSource/World/AI/BrnAIModule_Constants.h"
#include "GameSource/World/AI/BrnAIDriver.h"
#include "GameSource/World/AI/BrnAIAggression.h"
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO.h"                // AIModuleIO::InputBuffer
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO_OutputBuffer.h"   // AIModuleIO::OutputBuffer
#include "GameSource/World/AI/SharedIO/BrnAIModuleRequestInterface.h"  // AIModuleRequestInterface
#include "GameSource/World/AI/SharedIO/BrnAIModuleResultInterface.h"   // AIModuleResultInterface
#include "GameSource/World/AI/SharedIO/BrnRaceCarAIInterfaces.h"       // RaceCarAIInterface
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h" // CgsSystem::TimerStatusInterface

#include "GameSource/World/AI/Route/BrnRouteMapModuleIO.h"           // the transient "Route" IO pair
#include "GameShared/GameClasses/Module/CgsModuleIOHelper.h"           // CgsModule::IOHelper<T>
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"       // the game-event queue (event 113)
#include "GameSource/GameState/BrnGameEvents.h"                         // RequestGameTrainingEvent (DWARF BrnAIModule.cpp:712 lTraining)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Module/CgsModuleUtils.h"   // LockBuffersForIO / UnlockBuffersForIO
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#define CGS_ARTIST_FILE_BRNAIMODULE_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/BrnAIModule.cpp"

namespace BrnAI
{
// =================================================================================================
// GetAICar @0x82765AD0: the bounds assertion does not gate the array address.
// DWARF BrnAIModule.h:442 `AICar * GetAICar(EGlobalRaceCarIndex)`, non-const; both bounds are
// signed (cmpwi 0 / blt, cmpwi 0x23 / blt at 0x82765AE4..0x82765AF0), as in GetAIDriver.
// =================================================================================================
AICar* AIModule::GetAICar(EGlobalRaceCarIndex leGlobalRaceCarIndex)
{
    if (!(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0 && leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
        lMessage << "Invalid AI car index: " << static_cast<s32>(leGlobalRaceCarIndex);
        CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                                  CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\BrnAIModule.h", 445));
        CgsDev::Assert::EndAssert();
    }
    return &maAICars[static_cast<s32>(leGlobalRaceCarIndex)];
}

// =================================================================================================
// Update @0x8279B478. The time UpdateResetOnTrackManager gets is the simulation clock (TimerStatus::mTime,
// 0x8279B844..0x8279B870), not a frame delta: the manager ages its recent resets with it.
// =================================================================================================
void AIModule::Update(CgsModule::IOBufferStack* lpInputBufferStack,
                      CgsModule::IOBufferStack* lpOutputBufferStack,
                      const AIModuleIO::InputBuffer* lpInputBuffer,
                      AIModuleIO::OutputBuffer* lpOutputBuffer,
                      BrnUpdateSet lUpdateSet)
{
    if ((lUpdateSet & 1) != 0)
    {
        PausedUpdate(lpInputBufferStack, lpOutputBufferStack, lpInputBuffer, lpOutputBuffer, lUpdateSet);
        return;
    }

    CgsDev::PerfMonCpu::StartMonitor(miUpdatePM);

    Vector3 lPlayerPosition;     // :603
    Vector3 lPlayerDirection;    // :604
    f32     lfSimTimeStep;       // :605
    bool    lbBuzzByOccurred;    // :606

    CGS_ASSERT_AT(lpInputBufferStack  != 0, "lpInputBufferStack != NULL", CGS_ARTIST_FILE_BRNAIMODULE_CPP, 611);
    CGS_ASSERT_AT(lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", CGS_ARTIST_FILE_BRNAIMODULE_CPP, 612);
    CGS_ASSERT_AT(lpInputBuffer       != 0, "lpInputBuffer != NULL", CGS_ARTIST_FILE_BRNAIMODULE_CPP, 613);
    CGS_ASSERT_AT(lpOutputBuffer      != 0, "lpOutputBuffer != NULL", CGS_ARTIST_FILE_BRNAIMODULE_CPP, 614);

    CgsModule::IOHelper<RouteMapModuleIO::InputBuffer> lpRouteInputBuffer(lpInputBufferStack, "Route");   // :616

    lpInputBuffer->LockForRead();
    lpOutputBuffer->LockForWrite();

    bool lbIsPlayerActive = lpInputBuffer->GetRaceCarAIInterface()->mbPlayerDataSet;                      // :622
    if (lbIsPlayerActive == true)
    {
        lfSimTimeStep = lpInputBuffer->GetTimerInterface()->GetSimTimerStatus()->GetCurrentTimeStep();
        lPlayerPosition = lpInputBuffer->GetRaceCarAIInterface()->GetPlayerCarPosition();
        lPlayerDirection = lpInputBuffer->GetRaceCarAIInterface()->GetPlayerCarDirection();

        mePlayerActiveRaceCarIndex = lpInputBuffer->GetRaceCarAIInterface()->GetPlayerActiveRaceCarIndex();
        if (GetPlayerDriver() != 0 && GetPlayerDriver()->IsActive())
        {
            mePlayerGlobalRaceCarIndex = GetPlayerDriver()->GetGlobalRaceCarIndex();
        }

        // The race clock (0x8279B678..0x8279B6C0).
        mRaceBalancingManager.Update(GetPlayerCar(), lfSimTimeStep);

        CgsModule::LockBuffersForIO(lpRouteInputBuffer);
        HandleGameActions(lpInputBuffer, lpOutputBuffer, lpRouteInputBuffer);
        CgsModule::UnlockBuffersForIO(lpRouteInputBuffer);

        HandleManagementEvents(lpInputBuffer);
        StoreDrivenCarData(lpInputBuffer);
        SortTrafficIntoAICars(lpInputBuffer);

        {
            CgsModule::IOHelper<RouteMapModuleIO::OutputBuffer> lpRouteOutputBuffer(lpOutputBufferStack, "Route");   // :657

            CgsModule::LockBuffersForIO(lpRouteInputBuffer);
            lpRouteInputBuffer->GetRaceRouteRequestQueue()->Append(*lpInputBuffer->GetRaceRouteRequestQueue());
            UpdateCars(lfSimTimeStep, lpRouteInputBuffer, lpOutputBuffer);
            mRouteRequestManager.Update(maAICars, GetPlayerCar(), GetAISectionsData(), lpRouteInputBuffer, &mBuzzBy);
            CgsModule::UnlockBuffersForIO(lpRouteInputBuffer);

            mRouteMapModule.Update(lpInputBufferStack, lpOutputBufferStack, lpRouteInputBuffer, lpRouteOutputBuffer);

            lpRouteOutputBuffer->LockForRead();
            UpdateCarRoutes(lpOutputBuffer, lpRouteOutputBuffer);
            lpOutputBuffer->GetRouteMapResponseQueue()->Append(*static_cast<const RouteMapModuleIO::OutputBuffer*>(lpRouteOutputBuffer)->GetRouteResponseQueue());
            lpRouteOutputBuffer->UnlockForRead();
        }

        UpdateDrivers(lpInputBuffer, lpOutputBuffer, lPlayerPosition, lfSimTimeStep);
        ProcessRequestInterface(lpInputBuffer, lpOutputBuffer, lUpdateSet);
        UpdateResetOnTrackManager(lpOutputBuffer->GetAIModuleResultInterface(),
                                  lpInputBuffer->GetTimerInterface()->GetSimTimerStatus()->GetTime().GetFloatVal());

        ProcessAIVehicleInputs(lpOutputBuffer);
        ProcessOutOfRangeVehicles(lpOutputBuffer);
        ProcessInRangeVehicles(lpOutputBuffer);
        ExportCarData(lpOutputBuffer);

        mBuzzBy.Update(lfSimTimeStep, GetPlayerCar(), mpClosestCar, &lbBuzzByOccurred);
        if (lbBuzzByOccurred)
        {
            BrnGameState::GameStateModuleIO::RequestGameTrainingEvent lTraining;   // :712
            lTraining.meTrainingType = 16;
            lpOutputBuffer->GetGameEventQueue()->AddGameEvent(lTraining);
        }
    }

    lpInputBuffer->UnlockForRead();
    lpOutputBuffer->UnlockForWrite();
    CgsDev::PerfMonCpu::StopMonitor(miUpdatePM);
}

// ================================================================================
// AIModule::PausedUpdate  @0x8279A1E0   -- THE SIM-PAUSED ARM OF Update.
//
// Update branches here at 0x8279B4B0 (`clrlwi r11, r8, 31` then `beq` -> `bl 0x8279A1E0`)
// INSTEAD of running its body, with r8 (lUpdateSet) untouched (0x8279B49C..0x8279B4B8), and the
// console's paused frame STILL DRAINS THE PER-FRAME QUEUES. The whole body, in order:
//   0x8279A208..0x8279A298  the four NULL asserts (:767..:770 == 0x2FF..0x302: input stack,
//                           output stack, input buffer, output buffer)
//   0x8279A2B4  IOHelper<RouteMapModuleIO::InputBuffer> lpRouteInputBuffer(inStack, "Route")  (CreateIOBuffer)
//   0x8279A2F0  LockForRead (lpInputBuffer)
//   0x8279A2F8  LockForWrite(lpOutputBuffer)
//   0x8279A334  LockForWrite(routeIn)                    assert @:238 (0xEE)
//   0x8279A348  HandleGameActions(in, out, routeIn)
//   0x8279A370  UnlockForWrite(routeIn)                  assert @:248 (0xF8)
//   0x8279A37C  HandleManagementEvents(in)
//   0x8279A390  IOHelper<RouteMapModuleIO::OutputBuffer> lpRouteOutputBuffer(outStack, "Route")
//   0x8279A3DC  LockForWrite(routeIn)
//   0x8279A3FC  routeIn->RaceRouteRequestQueue.Append(in->RaceRouteRequestQueue)   (@0x8276AE00/@0x8276D488)
//   0x8279A424  UnlockForWrite(routeIn)
//   0x8279A450  mRouteMapModule.Update(inStack, outStack, routeIn, routeOut)       (vtbl+0x44)
//   0x8279A458  LockForRead(routeOut)
//   0x8279A474  out->RouteResponseQueue.Append(routeOut->RouteResponseQueue)       (@0x8276DB18/@0x8276B148)
//   0x8279A47C  UnlockForRead(routeOut)
//   0x8279A488  ~lpRouteOutputBuffer (DestroyIOBuffer<OutputBuffer>)
//   0x8279A4C8  ProcessRequestInterface(in, out, lUpdateSet)   (bit 0 set: the stuck sweep is skipped)
//   0x8279A4D0  UnlockForRead(in)
//   0x8279A4D8  UnlockForWrite(out)
//   0x8279A4E4  ~lpRouteInputBuffer  (DestroyIOBuffer<InputBuffer>, LAST)
// There is NO UpdateCarRoutes on this path -- the responses are only appended.
//
// WHY IT MATTERS (owner session 2026-09-16, [ASSERT 4]):
//     lpCar->GetState() == E_AI_CAR_STATE_OUT_OF_RANGE   (BrnAIModule_Events.cpp:332)
// The player's car is spawned while the sim is PAUSED (`[sim-pause] action 87 -> RESUMED`
// lands AFTER the spawn in that log). RaceCarEntityModule::SpawnRaceCar posts an
// AttachAIControlEvent into the AI interface's management queue on that paused frame. With
// this function absent the frame returned immediately, nobody drained the queue, and the
// queue is PER-FRAME -- so the ATTACH was destroyed, not deferred.
//
// ⛔ CORRECTED 2026-09-22 (crash parity G05-D2): the body stopped after HandleManagementEvents
// ("the route slice ... nothing in this tree consumes it on a paused frame"). It does: the
// RouteMapModule's in-flight A* (`else if (mAStar.IsInProgress()) ProcessRaceRoute(0, ...)`,
// 0x8279402C) advances one Compute per paused frame on the console and a finished response is
// appended to the AI output, and ProcessRequestInterface hands that frame's reset-on-track
// requests to the manager. The PC froze the search for the whole pause and never drained them.
// ================================================================================
void AIModule::PausedUpdate( CgsModule::IOBufferStack* lpInputBufferStack,
                             CgsModule::IOBufferStack* lpOutputBufferStack,
                             const AIModuleIO::InputBuffer* lpInputBuffer,
                             AIModuleIO::OutputBuffer* lpOutputBuffer,
                             BrnUpdateSet lUpdateSet )
{
    CGS_ASSERT_AT(lpInputBufferStack  != 0, "lpInputBufferStack != NULL", CGS_ARTIST_FILE_BRNAIMODULE_CPP, 767);    // X360 :767 (0x2FF)
    CGS_ASSERT_AT(lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", CGS_ARTIST_FILE_BRNAIMODULE_CPP, 768);   // X360 :768 (0x300)
    CGS_ASSERT_AT(lpInputBuffer       != 0, "lpInputBuffer != NULL", CGS_ARTIST_FILE_BRNAIMODULE_CPP, 769);         // X360 :769 (0x301)
    CGS_ASSERT_AT(lpOutputBuffer      != 0, "lpOutputBuffer != NULL", CGS_ARTIST_FILE_BRNAIMODULE_CPP, 770);        // X360 :770 (0x302)


    CgsModule::IOHelper<RouteMapModuleIO::InputBuffer> lpRouteInputBuffer(lpInputBufferStack, "Route");   // 0x8279A2B4

    lpInputBuffer->LockForRead();                                    // 0x8279A2F0
    lpOutputBuffer->LockForWrite();                                  // 0x8279A2F8

    CgsModule::LockBuffersForIO(lpRouteInputBuffer);
    HandleGameActions(lpInputBuffer, lpOutputBuffer, lpRouteInputBuffer);     // 0x8279A348
    CgsModule::UnlockBuffersForIO(lpRouteInputBuffer);

    HandleManagementEvents(lpInputBuffer);                           // 0x8279A37C

    {
        CgsModule::IOHelper<RouteMapModuleIO::OutputBuffer> lpRouteOutputBuffer(lpOutputBufferStack, "Route");   // 0x8279A390

        CgsModule::LockBuffersForIO(lpRouteInputBuffer);
        lpRouteInputBuffer->GetRaceRouteRequestQueue()->Append(*lpInputBuffer->GetRaceRouteRequestQueue());      // 0x8279A3FC
        CgsModule::UnlockBuffersForIO(lpRouteInputBuffer);

        mRouteMapModule.Update(lpInputBufferStack, lpOutputBufferStack, lpRouteInputBuffer, lpRouteOutputBuffer);   // 0x8279A450

        lpRouteOutputBuffer->LockForRead();                                               // 0x8279A458
        lpOutputBuffer->GetRouteMapResponseQueue()->Append(*static_cast<const RouteMapModuleIO::OutputBuffer*>(lpRouteOutputBuffer)->GetRouteResponseQueue());        // 0x8279A474
        lpRouteOutputBuffer->UnlockForRead();                                             // 0x8279A47C
    }   // ~lpRouteOutputBuffer -- 0x8279A488

    ProcessRequestInterface(lpInputBuffer, lpOutputBuffer, lUpdateSet);         // 0x8279A4C8

    lpInputBuffer->UnlockForRead();                                  // 0x8279A4D0
    lpOutputBuffer->UnlockForWrite();                                // 0x8279A4D8
}   // ~lpRouteInputBuffer -- 0x8279A4E4

// =================================================================================================
// ProcessRequestInterface @0x8278A7A8 -- a SLICE (the request drain, whole).
//
//   0x8278A7C0  requests = lpInputBuffer->GetAIModuleRequestInterface()
//   0x8278A7D8  for (i = 0; i < requests->mResetOnTrackRequestQueue.miLength; ++i)
//   0x8278A7E4    mResetOnTrackManager.PushResetOnTrackRequest(&queue.GetEvent(i))
//   0x8278A80C  then an 8-slot AI-DRIVER sweep: for each active-car slot whose AIDriver is live
//               and IsStuck(), and only when the frame is NOT paused, build a synthetic
//               ResetOnTrackRequest (type/speed chosen by the driver's AICar state) and push it
//               too, then zero the driver's stuck timer.
//
void AIModule::ProcessRequestInterface(const AIModuleIO::InputBuffer* lpInputBuffer,
                                       AIModuleIO::OutputBuffer* lpOutputBuffer,
                                       BrnUpdateSet lUpdateSet)
{
    (void)lpOutputBuffer;   // console a3 -- the sweep below never reads it either

    // ARTIST 0x8278A7C0..0x8278A7DC goes straight from the accessor to the queue length.
    const AIModuleIO::AIModuleRequestInterface::ResetOnTrackRequestQueue* lpResetOnTrackRequestQueue =
        lpInputBuffer->GetAIModuleRequestInterface()->GetResetOnTrackRequestQueue();

    for (s32 liEvent = 0; liEvent < lpResetOnTrackRequestQueue->GetLength(); ++liEvent)
    {
        mResetOnTrackManager.PushResetOnTrackRequest(&lpResetOnTrackRequestQueue->GetEvent(liEvent));
    }

    // The stuck-driver sweep, 0x8278A814..0x8278A958: a standard reset request for every active AI car that is stuck while the simulation runs
    // and AI cars take their driving input.
    for (EActiveRaceCarIndex leDriverActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;          // :2066
         leDriverActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leDriverActiveRaceCarIndex++)
    {
        if (GetAIDriver(leDriverActiveRaceCarIndex)->IsActive() && GetAIDriver(leDriverActiveRaceCarIndex)->IsStuck())
        {
            bool lbSimPaused = (lUpdateSet & 1) != 0;                                         // :2085

            if (!lbSimPaused && !GetAIDriver(leDriverActiveRaceCarIndex)->GetCar()->IsPlayerCar() && mbEnableDrivingInput)
            {
                AIModuleIO::ResetOnTrackRequest lRequest;                                     // :2092
                const AICar* lpAICar = GetAIDriver(leDriverActiveRaceCarIndex)->GetCar();     // :2093
                if (lpAICar != 0)
                {
                    if (lpAICar->IsInAggressiveGameMode())
                    {
                        lRequest.Construct(static_cast<EGlobalRaceCarIndex>(lpAICar->GetRaceCarIndex()), KF_AI_RESET_ON_TRACK_SPEED,
                                           5.0f /* 0x820C488C */, E_RESET_TYPE_STANDARD);
                    }
                    else
                    {
                        lRequest.Construct(static_cast<EGlobalRaceCarIndex>(lpAICar->GetRaceCarIndex()), KF_AI_STUCK_RESET_ON_TRACK_SPEED,
                                           0.0f, E_RESET_TYPE_STANDARD);
                    }
                    mResetOnTrackManager.PushResetOnTrackRequest(&lRequest);
                    GetAIDriver(leDriverActiveRaceCarIndex)->ResetStuckTime();
                }
            }
        }
    }
}

// ARTIST 8279ABB0: process resets, refresh aggression state for in-range
// cars, and apply each successful placement to the AI model as well as physics.
void AIModule::UpdateResetOnTrackManager(AIModuleIO::AIModuleResultInterface* lpResultInterface,
                                         f32 lfTime)
{
    CgsDev::PerfMonCpu::StartMonitor(miResetOnTrackPM);                      // ARTIST 0x8279ABE0 (dword_82F30168)

    if (GetPlayerCar() != 0)
    {
        mResetOnTrackManager.Update(
            lpResultInterface,
            GetPlayerCar()->GetGlobalRaceCarIndex(),   // 0x8279AC1C
            lfTime,
            mCamera);

        // ARTIST 0x8279AC40..0x8279AE90. Keep the AI model in step with the
        // world/physics reset. In-range cars also discard their pre-reset aggression
        // target, even when the reset request failed.
        const AIModuleIO::AIModuleResultInterface::ResetOnTrackResultQueue* lpResetOnTrackResultQueue = lpResultInterface->GetResetOnTrackResultQueue();
        for (s32 liResultIndex = 0; liResultIndex < lpResetOnTrackResultQueue->GetLength(); ++liResultIndex)
        {
            const AIModuleIO::ResetOnTrackResult* lpResult = &lpResetOnTrackResultQueue->GetEvent(liResultIndex);
            AICar* lpAICar = GetAICar(lpResult->GetGlobalRaceCarIndex());
            if (lpAICar->meCarState == E_AI_CAR_STATE_IN_RANGE)
                lpAICar->GetDriver()->GetAggression()->Prepare(lpAICar);
            if (lpResult->GetState() == AIModuleIO::ResetOnTrackResult::E_STATE_SUCCESS)
            {
                lpAICar->SetTransform(lpResult->GetResetPosition(), lpResult->GetResetDirection());
                // ARTIST 0x8279AD14..0x8279AD84: the debug print (flag word 0x82F31908, stream
                // 0x82F31904, strings 0x820C8BC4 and 0x82001CC4).
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "<AI> Transfrom dir set to " << lpResult->GetResetDirection() << "\n";
                // [PC HARNESS, NOT X360] BRN_AI_PAD_PLAYER=pursuit re-targets a reset target (BrnAIHarnessPad.h).

            }
            else if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "<AI> Transform NOT set\n";          // ARTIST 0x8279AD88..0x8279ADAC (0x820C8BAC)
            }
        }
        const AIModuleIO::AIModuleResultInterface::PlaceOnTrackRequestQueue* lpPlaceOnTrackRequestQueue = lpResultInterface->GetPlaceOnTrackRequestQueue();
        for (s32 liRequestIndex = 0; liRequestIndex < lpPlaceOnTrackRequestQueue->GetLength(); ++liRequestIndex)
        {
            const AIModuleIO::PlaceOnTrackRequest* lpRequest = &lpPlaceOnTrackRequestQueue->GetEvent(liRequestIndex);
            AICar* lpAICar = GetAICar(lpRequest->GetGlobalRaceCarIndex());
            lpAICar->SetTransform(lpRequest->GetResetPosition(), lpRequest->GetResetDirection());
            if (CgsDev::Message::gxMessageFilterFlags & 1)                   // ARTIST 0x8279AE00..0x8279AE7C
                *CgsDev::Log::gpDebugPrint << "<AI> Transfrom dir set to " << lpRequest->GetResetDirection() << "\n";
            // [PC HARNESS, NOT X360] BRN_AI_PAD_PLAYER=pursuit re-targets a re-seated target (BrnAIHarnessPad.h).

        }
    }

    CgsDev::PerfMonCpu::StopMonitor(miResetOnTrackPM);                       // ARTIST 0x8279AE90
}

}

#undef CGS_ARTIST_FILE_BRNAIMODULE_CPP
