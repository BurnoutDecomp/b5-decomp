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
// ⚠️ THE PERF MONITOR (dword_82F30154 / dword_82F30168) IS NOT STARTED. Its AddMonitor never
// runs on this build (AIModule::Construct's monitor block is parked), so starting a monitor on
// handle 0 would time an unnamed row. Same disposition as ResetOnTrackManager::Construct's.
// =================================================================================================

#include "GameSource/World/AI/BrnAIModule.h"
#include "GameSource/World/AI/BrnAIDriver.h"
#include "GameSource/World/AI/BrnAIAggression.h"
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO.h"                // AIModuleIO::InputBuffer
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO_OutputBuffer.h"   // AIModuleIO::OutputBuffer
#include "GameSource/World/AI/SharedIO/BrnAIModuleRequestInterface.h"  // AIModuleRequestInterface
#include "GameSource/World/AI/SharedIO/BrnAIModuleResultInterface.h"   // AIModuleResultInterface
#include "GameSource/World/AI/SharedIO/BrnRaceCarAIInterfaces.h"       // RaceCarAIInterface
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h" // CgsSystem::TimerStatusInterface

#include "GameSource/World/AI/Route/BrnRouteMapModuleIO.h"           // the transient "Route" IO pair
#include "GameSource/World/AI/BrnAIModule_Routes.h"                   // AIModuleRoutes:: legs (lane A5)
#include "GameShared/GameClasses/Module/CgsModuleIOHelper.h"           // CgsModule::IOHelper<T>
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"       // the game-event queue (event 113)
#include "GameSource/GameState/BrnGameEvents.h"                         // RequestGameTrainingEvent (DWARF BrnAIModule.cpp:712 lTraining)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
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
    // ---- the STUCK-DRIVER sweep, 0x8278A86C..0x8278A92C (landed 2026-09-04, lane R4's recovery) --------
    // The park that stood here said GetAIDriver / IsStuck / the driver objects "do not exist in this
    // tree"; all three do now. Per active slot: driver->mbIsActive && IsStuck() && !(updateSet & 1) &&
    // car && !car->mbIsPlayer && mbEnableDrivingInput -> a synthetic STANDARD reset request
    // (speed = race style ? flt_8300D9A4 : flt_8300DC60, distance = race style ? flt_820C488C : 0)
    // pushed on the manager, then the driver's stuck timer is zeroed. The two .bss speeds are
    // dyn-init @0x82C68518 / @0x82C68538 = 120 mph / 60 mph * 0.44704 (image.bin); flt_820C488C = 5.0.
    if ((lUpdateSet & 1) == 0 && mbEnableDrivingInput)
    {
        const f32 KF_STUCK_RESET_SPEED_RACE    = 120.0f * 0.44704f;   // flt_8300D9A4 (53.6448)
        const f32 KF_STUCK_RESET_SPEED_DEFAULT = 60.0f * 0.44704f;    // flt_8300DC60 (26.8224)
        const f32 KF_STUCK_RESET_DISTANCE_RACE = 5.0f;                // flt_820C488C
        for (s32 liSlot = 0; liSlot < KI_MAX_ACTIVE_RACE_CARS; ++liSlot)
        {
            AIDriver* lpDriver = GetAIDriver(static_cast<EActiveRaceCarIndex>(liSlot));
            if (lpDriver == 0 || !lpDriver->IsActive() || !lpDriver->IsStuck())
            {
                continue;
            }
            AICar* lpCar = lpDriver->GetCar();
            if (lpCar == 0 || lpCar->IsPlayerCar())
            {
                continue;
            }
            const bool lbRace = (lpCar->GetRouteFindingStyle() == E_ROUTE_FINDING_RACE
                                 || static_cast<s32>(lpCar->GetRouteFindingStyle()) == 6);
            AIModuleIO::ResetOnTrackRequest lRequest;
            lRequest.Construct(static_cast<EGlobalRaceCarIndex>(lpCar->GetRaceCarIndex()),
                               lbRace ? KF_STUCK_RESET_SPEED_RACE : KF_STUCK_RESET_SPEED_DEFAULT,
                               lbRace ? KF_STUCK_RESET_DISTANCE_RACE : 0.0f,
                               E_RESET_TYPE_STANDARD);
            mResetOnTrackManager.PushResetOnTrackRequest(&lRequest);
            lpDriver->ResetStuckTime();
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
                lpAICar->mPosition = lpResult->GetResetPosition();
                lpAICar->SetDirection(lpResult->GetResetDirection());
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
            lpAICar->mPosition = lpRequest->GetResetPosition();
            lpAICar->SetDirection(lpRequest->GetResetDirection());
            if (CgsDev::Message::gxMessageFilterFlags & 1)                   // ARTIST 0x8279AE00..0x8279AE7C
                *CgsDev::Log::gpDebugPrint << "<AI> Transfrom dir set to " << lpRequest->GetResetDirection() << "\n";
            // [PC HARNESS, NOT X360] BRN_AI_PAD_PLAYER=pursuit re-targets a re-seated target (BrnAIHarnessPad.h).

        }
    }

    CgsDev::PerfMonCpu::StopMonitor(miResetOnTrackPM);                       // ARTIST 0x8279AE90
}

// =================================================================================================
// Update @0x8279B478 -- THE MINIMAL-COMPLETE SLICE. See the file banner for what it does not run.
//
// Console order, with the reproduced steps starred:
//   0x8279B4B0  if (lUpdateSet & 1) return PausedUpdate(..., lUpdateSet)         ⭐ (whole since 2026-09-22)
//   0x8279B4C4  StartMonitor(dword_82F30154)                                     [PARKED]
//   0x8279B4D0  assert(lpInputBufferStack)  ...  :611                          ⭐
//   0x8279B4E4  assert(lpOutputBufferStack) ...  :612                          ⭐
//   0x8279B4F0  assert(lpInputBuffer)       ...  :613                          ⭐
//   0x8279B4F4  assert(lpOutputBuffer)      ...  :614                          ⭐
//   0x8279B4F8  the transient RouteMapModuleIO "Route" input buffer              [PARKED]
//   0x8279B558  lpInputBuffer->LockForRead(); lpOutputBuffer->LockForWrite()    ⭐
//   0x8279B57C  if (lpInputBuffer->GetRaceCarAIInterface()->mbPlayerDataSet)    ⭐ THE GATE
//   0x8279B5A4    dt = simTimer.mfTimeStepMultiplier * simTimer.mfBaseTimeStep   [PARKED with
//                                                                                its consumers]
//   0x8279B5C8    the player pose/direction reads                                [PARKED]
//   0x8279B5F8    mePlayerActiveRaceCarIndex = ai->GetPlayerActiveRaceCarIndex()⭐
//   0x8279B640    the AI-driver arm that writes mePlayerGlobalRaceCarIndex       [PARKED]
//   ... fourteen legs ...                                                        [PARKED]
//   0x8279B838    ProcessRequestInterface(lpInputBuffer, lpOutputBuffer, lUpdateSet)  ⭐
//   0x8279B844    lfTime = (f32)simTimer.mTime.miSeconds + simTimer.mTime.mfFraction  ⭐
//   0x8279B87C    UpdateResetOnTrackManager(lpOutputBuffer->GetAIModuleResultInterface(), lfTime) ⭐
//   ... five more legs ...                                                       [PARKED]
//   0x8279B9C0  UnlockForRead / UnlockForWrite / StopMonitor / DestroyIOBuffer  ⭐ (locks only)
//
// ⚠️ THE TIME ARGUMENT IS AN ABSOLUTE TIME, NOT A DELTA, and the two are three instructions
// apart in the console. `lwz r10, 0x28(timer) ; lfs f0, 0x2C(timer) ; ... fcfid ; frsp ;
// fadds f30, f13, f0` -- +0x28/+0x2C are the SIM TimerStatus's mTime.{miSeconds, mfFraction}
// (the sim block starts at +24, mTime at +16). The manager uses it to age its recent-reset ring
// against a 3.0 s window, so feeding it the frame delta instead would make that ring never age.
// =================================================================================================
void AIModule::Update(CgsModule::IOBufferStack* lpInputBufferStack,
                      CgsModule::IOBufferStack* lpOutputBufferStack,
                      const AIModuleIO::InputBuffer* lpInputBuffer,
                      AIModuleIO::OutputBuffer* lpOutputBuffer,
                      BrnUpdateSet lUpdateSet)
{
    if ((lUpdateSet & 1) != 0)
    {
        // 2026-09-16: PausedUpdate IS RECONSTRUCTED NOW (below). The banner that stood here
        // said a request posted on a paused frame "waits for the next running frame" --
        // THAT WAS WRONG, and it cost an assert in the owner's session: the management queue
        // is a PER-FRAME buffer, so an event nobody drains is DESTROYED, not deferred.
        // 0x8279B49C..0x8279B4B8: r8 (lUpdateSet) reaches PausedUpdate untouched.
        PausedUpdate(lpInputBufferStack, lpOutputBufferStack, lpInputBuffer, lpOutputBuffer, lUpdateSet);
        return;
    }

    CGS_ASSERT_AT(lpInputBufferStack  != 0, "lpInputBufferStack != NULL", CGS_ARTIST_FILE_BRNAIMODULE_CPP, 611);    // X360 :611
    CGS_ASSERT_AT(lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", CGS_ARTIST_FILE_BRNAIMODULE_CPP, 612);   // X360 :612
    CGS_ASSERT_AT(lpInputBuffer       != 0, "lpInputBuffer != NULL", CGS_ARTIST_FILE_BRNAIMODULE_CPP, 613);         // X360 :613
    CGS_ASSERT_AT(lpOutputBuffer      != 0, "lpOutputBuffer != NULL", CGS_ARTIST_FILE_BRNAIMODULE_CPP, 614);        // X360 :614

    (void)lpInputBufferStack;    // used only by the parked "Route" IO-buffer pair
    (void)lpOutputBufferStack;

    if (lpInputBuffer == 0 || lpOutputBuffer == 0)
    {
        return;
    }

    lpInputBuffer->LockForRead();
    lpOutputBuffer->LockForWrite();

    const AIModuleIO::RaceCarAIInterface* lpRaceCarAI = lpInputBuffer->GetRaceCarAIInterface();

    if (lpRaceCarAI != 0 && lpRaceCarAI->mbPlayerDataSet)
    {
        mePlayerActiveRaceCarIndex = lpRaceCarAI->GetPlayerActiveRaceCarIndex();

        // ================================================================================
        // ⭐ 2026-09-03 (aiwave): THE FULL CONSOLE SPINE, rows 7..37 of scratch/aiwave/A1_update_spine.md
        // (AIModule::Update @0x8279B478). The reset pump (rows 29..31) keeps its place in the order.
        // The transient "Route" IO buffer pair: IOHelper<InputBuffer> is created on the INPUT stack
        // before the body (row 4, @0x8279B4F8) and destroyed at the tail (row 40); the OUTPUT one
        // spans rows 19..27. Both are hoisted here, inside the mbPlayerDataSet gate, which is the
        // only observable difference (an empty create/destroy pair on the frames the gate is shut).
        // ================================================================================
        const CgsSystem::TimerStatusInterface* lpTimers = lpInputBuffer->GetTimerInterface();
        f32 lfSimTimeStep = 0.0f;                                                                   // row 7
        if (lpTimers != 0)
        {
            const CgsSystem::TimerStatus* lpSim = lpTimers->GetSimTimerStatus();
            lfSimTimeStep = lpSim->GetTimeStepMultiplier() * lpSim->GetBaseTimeStep();
        }
        const Vector3 lPlayerPosition = lpRaceCarAI->GetPlayerCarPosition();            // row 8 (v127)
        (void)lpRaceCarAI->GetPlayerCarDirection();                                       // row 9 (dead)

        // row 11: mePlayerGlobalRaceCarIndex from the player's active driver (0x8279B640..0x8279B6A0)
        {
            AIDriver* lpPlayerDriver = GetAIDriver(mePlayerActiveRaceCarIndex);
            if (lpPlayerDriver != 0 && lpPlayerDriver->IsActive())
            {
                mePlayerGlobalRaceCarIndex = (lpPlayerDriver->GetCar() != 0)
                    ? static_cast<EGlobalRaceCarIndex>(lpPlayerDriver->GetCar()->GetRaceCarIndex())
                    : E_GLOBAL_RACE_CAR_INDEX_INVALID;
            }
        }
        // row 12, 0x8279B66C..0x8279B674: `lwz r4, +0x3E9FC ; bl GetAICar` -- unconditional. The
        // host's `== INVALID ? 0` mapping that stood here is gone (FX-NANPOL, 2026-09-24): the index
        // is never INVALID (row 11 stores -1 only for an active driver without a car, and SetAICar
        // raises mbIsActive and binds the car together), so it only ever fed a dead null guard.
        AICar* lpPlayerCar = GetAICar(mePlayerGlobalRaceCarIndex);        // row 12
        // row 12's tail, 0x8279B678..0x8279B6C0: RaceBalancingManager::Update inlined off
        // `addis r11,r31,4 ; addi -0x2630` == &mRaceBalancingManager -- THE RACE CLOCK. It was
        // misfiled as an AIDebugComponent accumulator (+270912 == 0x3D9D0 + 0x4870 == mfRaceTime)
        // and dropped until 2026-09-22 (crash parity G05-D4).
        mRaceBalancingManager.Update(lpPlayerCar, lfSimTimeStep);

        {
            CgsModule::IOHelper<RouteMapModuleIO::InputBuffer> lpRouteInputBuffer(lpInputBufferStack, "Route");   // row 4

            lpRouteInputBuffer->LockForWrite();                                                    // row 13
            HandleGameActions(lpInputBuffer, lpOutputBuffer, lpRouteInputBuffer);                  // row 14
            lpRouteInputBuffer->UnlockForWrite();                                                  // row 15
            HandleManagementEvents(lpInputBuffer);                                        // row 16
            StoreDrivenCarData(lpInputBuffer);                                            // row 17
            SortTrafficIntoAICars(lpInputBuffer);                                         // row 18

            {
                CgsModule::IOHelper<RouteMapModuleIO::OutputBuffer> lpRouteOutputBuffer(lpOutputBufferStack, "Route");   // row 19

                lpRouteInputBuffer->LockForWrite();                                                // row 20
                AIModuleRoutes::AppendRaceRouteRequests(lpRouteInputBuffer, lpInputBuffer);
                UpdateCars(lfSimTimeStep, lpRouteInputBuffer, lpOutputBuffer);                              // row 21
                mRouteRequestManager.Update(maAICars, lpPlayerCar, GetAISectionsData(),   // row 22
                                            lpRouteInputBuffer, &mBuzzBy);
                lpRouteInputBuffer->UnlockForWrite();                                              // row 23

                mRouteMapModule.Update(lpInputBufferStack, lpOutputBufferStack, lpRouteInputBuffer, lpRouteOutputBuffer);   // row 24

                lpRouteOutputBuffer->LockForRead();                                                // row 25 (0x8279B7D4)
                UpdateCarRoutes(lpOutputBuffer, lpRouteOutputBuffer);                              // row 26 (0x8279B7E4)
                AIModuleRoutes::AppendRouteResponses(lpOutputBuffer, lpRouteOutputBuffer);         // row 27 (0x8279B7E8..0x8279B800)
                lpRouteOutputBuffer->UnlockForRead();                                              //        (0x8279B808)
            }

            UpdateDrivers(lpInputBuffer, lpOutputBuffer, lPlayerPosition, lfSimTimeStep);       // row 28

            ProcessRequestInterface(lpInputBuffer, lpOutputBuffer, lUpdateSet);           // row 29
            if (lpTimers != 0)                                                            // rows 30..31
            {
                const CgsSystem::Time lSimTime = lpTimers->GetSimTimerStatus()->GetTime();
                const f32 lfTime = static_cast<f32>(lSimTime.GetSeconds()) + lSimTime.GetFraction();
                UpdateResetOnTrackManager(
                    lpOutputBuffer->GetAIModuleResultInterface(),
                    lfTime);
            }

            ProcessAIVehicleInputs(lpOutputBuffer);                                       // row 32
            ProcessOutOfRangeVehicles(lpOutputBuffer);                                    // row 33
            ProcessInRangeVehicles(lpOutputBuffer);                                       // row 34
            ExportCarData(lpOutputBuffer);                                                // row 35

            bool lbBuzzByOccurred = false;                                                   // row 36
            mBuzzBy.Update(lfSimTimeStep, lpPlayerCar, mpClosestCar, &lbBuzzByOccurred);
            if (lbBuzzByOccurred)                                                            // row 37: event 113, payload 16
            {
                BrnGameState::GameStateModuleIO::RequestGameTrainingEvent lTraining;
                lTraining.meTrainingType = 16;
                lpOutputBuffer->GetGameEventQueue()
                    ->AddEvent(&lTraining, 113, sizeof(lTraining));
            }
        }   // ~IOHelper<InputBuffer> -- row 40
    }

    lpInputBuffer->UnlockForRead();
    lpOutputBuffer->UnlockForWrite();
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

    lpRouteInputBuffer->LockForWrite();                                       // 0x8279A334
    HandleGameActions(lpInputBuffer, lpOutputBuffer, lpRouteInputBuffer);     // 0x8279A348
    lpRouteInputBuffer->UnlockForWrite();                                     // 0x8279A370

    HandleManagementEvents(lpInputBuffer);                           // 0x8279A37C

    {
        CgsModule::IOHelper<RouteMapModuleIO::OutputBuffer> lpRouteOutputBuffer(lpOutputBufferStack, "Route");   // 0x8279A390

        lpRouteInputBuffer->LockForWrite();                                               // 0x8279A3DC
        AIModuleRoutes::AppendRaceRouteRequests(lpRouteInputBuffer, lpInputBuffer);      // 0x8279A3FC
        lpRouteInputBuffer->UnlockForWrite();                                             // 0x8279A424

        mRouteMapModule.Update(lpInputBufferStack, lpOutputBufferStack, lpRouteInputBuffer, lpRouteOutputBuffer);   // 0x8279A450

        lpRouteOutputBuffer->LockForRead();                                               // 0x8279A458
        AIModuleRoutes::AppendRouteResponses(lpOutputBuffer, lpRouteOutputBuffer);        // 0x8279A474
        lpRouteOutputBuffer->UnlockForRead();                                             // 0x8279A47C
    }   // ~lpRouteOutputBuffer -- 0x8279A488

    ProcessRequestInterface(lpInputBuffer, lpOutputBuffer, lUpdateSet);         // 0x8279A4C8

    lpInputBuffer->UnlockForRead();                                  // 0x8279A4D0
    lpOutputBuffer->UnlockForWrite();                                // 0x8279A4D8
}   // ~lpRouteInputBuffer -- 0x8279A4E4

}   // namespace BrnAI

#undef CGS_ARTIST_FILE_BRNAIMODULE_CPP
