// ARTIST 0x820C3B74..0x820C3CB3: the world constants, the text tables, then the network, power parking and camera constants.
#include "GameSource/World/BrnWorldSharedConstants.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameSource/Network/Parameters/BrnNetworkCarDeformAmount.h"   // 0x820C3B84
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"
#include "GameSource/Network/Utilities/BrnNetworkRounder.h"
#include "GameShared/GameClasses/Graphics/CgsCamera.h"
#include "rw/audio/core/plugins/LowPassFir64.h"                  // 0x820C3CB4
#include "rw/audio/core/util.h"                                  // 0x820C3CBC
#include "GameSource/Replays/Stream/BrnReplayStreamHeader.h"     // 0x820C3CC8
#include "GameSource/World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.h"
// No console word: ARTIST's AI unit does not hold this header's 10.0f. It stands here, not behind the race car headers, because the unit still
// lacks 0x820C3FC8 (ICE::MILE) and 0x820C3FD4 (KF_VECTOR_NORMALISED_TOLERANCE), whose readers no build names.
#include "GameSource/World/EntityModules/RaceCarEntityModule/NearMisses/BrnNearMissData.h"
#include "GameSource/World/AI/BrnAICar.h"
// ARTIST 0x82CD25B0..0x82CD2628: these come before the first constant of this file.
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"   // 0x820C3DC4, right after the traffic constants
#include "GameSource/Physics/DeformationManager/BrnDeformationConstants.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"
#include "BrnAIModule.h"   // before the game module: its words are 0x820C3DD8..0x820C3FB0, the camera's and ICE's follow
#include "GameSource/Game/BrnGameModule.hpp"
// Not this header's word: ARTIST's unit holds a 0.5 at 0x820C40E0 whose name is unknown, and the traffic header's 0.5 takes its place.
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficPhysicsInfo_Inline.h"
#include "GameSource/World/AI/BrnAIModule_Constants.h"   // ARTIST 0x82CD262C..0x82CD2638, right after them

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // gpDebugPrint / gxMessageFilterFlags
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"         // AcquireResourceResponse
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO_OutputBuffer.h"            // AIModuleIO::OutputBuffer
#include "SharedClasses/AI/AISectionsResourceType.h"                            // BrnAI::AISectionsData
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h"          // RequestInterface<N>::AcquireResource (header-inline; ARTIST inlines it into LoadMapData)
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/BrnAIModule.cpp"

// FOLDED FROM BrnAIModule_Events.cpp
// =================================================================================================
// BrnAIModule_Events.cpp -- the ACTIVATION half of BrnAI::AIModule's per-frame spine
// (aiwave lane A7, 2026-09-03). Partfile of BrnAIModule.cpp.
//
//   BrnAI::AIModule::HandleManagementEvents      @0x82798620  (586 insns; whole)
//   BrnAI::AIModule::HandleGameActions           @0x82791FD0  (280 insns; whole)
//   BrnAI::AIModule::OnRollingStart              @0x8276E5C8  (37 insns;  whole)
//   BrnAI::AIModule::OnModeStartRacing           @0x8276E4B0  (69 insns;  whole)
//   BrnAI::AIModule::OnModeFinished              @0x8277B970  (67 insns;  whole)
//   BrnAI::AIModule::OnRaceCarReachedFinish      @0x8277B8D0  (40 insns;  whole)
//   BrnAI::AIModule::OnModeStart                 @0x82791DB8  (133 insns; whole since 2026-09-23)
//   BrnAI::AIModule::OnModeEnd                   @0x8277BA80  (96 insns;  whole since 2026-09-22)
//  BrnAI::AIModule::OnPlayerTakedown  (34 insns;  whole)
//   BrnAI::AIModule::OnRaceCarReachedCheckpoint  @0x8278A658  (50 insns;  whole -- export hole, ppcdis; CC-10)
//  BrnAI::AIModule::SetupRaceBalancingManager  (125 insns; whole)
//
// =================================================================================================
// ⭐⭐⭐ WHY THIS FILE EXISTS: NOTHING ELSE ON THIS BUILD ACTIVATES AN AI DRIVER.
//
// Lane A1 landed every drive leg of AIModule::Update (BrnAIModule_Drive.cpp) and found all of them
// silent no-ops: UpdateDrivers skips a slot whose AIDriver::mbIsActive is clear, StoreDrivenCarData
// skips a driver with no AICar, ProcessAIVehicleInputs emits no record for either. `mbIsActive` has
// exactly ONE writer that turns it ON in the whole image -- AIDriver::SetAICar @0x827963C8 -- and
// exactly ONE caller of that: HandleManagementEvents' E_EVENT_ACTIVATE_RACE_CAR arm, right here
// (asm 0x827989C0). Two writers turn it OFF, both also here (the DEACTIVATE arm @0x82798B68).
//
// THE ACTIVATION SEQUENCE, end to end (all four hops are in the tree today):
//
//  1. PRODUCER -- RaceCarEntityModule, writing its OWN OutputBuffer_PreScene's RaceCarAIInterface:
//       RCEM::SpawnRaceCar @0x822FE5D8    -> mManagementQueue.AddEvent<AttachAIControlEvent>(ev, 0)
//                                            (BrnRaceCarEntityModule.cpp:2216..:2222)
//       RCEM::AttachAIControl             -> RaceCarAIInterface::ActivateRaceCar(global, active)
//                                            == AddEvent<ActivateRaceCarEvent>(ev, 1)
//       RCEM::RemoveRaceCar @~0x82304564  -> ::DeactivateRaceCar(global, isInAMode)  (type 2)
//                                            (BrnRaceCarEntityModule.cpp:1981)
//       RCEM::DetachAIControl             -> ::DetachAIControl(global)               (type 3)
//                                            (BrnRaceCarEntityModule.cpp:2084)
//       RCEM::SetUpAIForMode @0x82301620  -> ::SetUpOutOfRangeRaceCar(...)           (type 5)
//                                          + AddEvent<AddCarToCurrentModeEvent>(ev, 6)
//                                            (BrnRaceCarEntityModule_Rivals.cpp:731/:742..:751 and
//                                             BrnRaceCarEntityModule_ModeArming.cpp:731/:742..:751)
//       (types 4 PlayerControlChangedEvent and 7 RemoveCarFromCurrentModeEvent have their typed
//        AddEvent instantiations committed -- VariableEventQueue_16384_16.cpp:41/:42 -- but no
//        reconstructed producer yet; see `## parks` in the lane report.)
//
//  2. BRIDGE -- WorldModule::BridgeRaceCarModuleToAIModule_PreScene @0x827A4FA0
//       (WorldBridgeEntityModulesToAI.cpp:15, called from BrnWorldModule.cpp:2759 -- WIRED, its
//        boot gate was retired 2026-08-26):
//            lpAIInputBuffer->SetRaceCarAIInterface(
//                lpRaceCarOutputBuffer_PreScene->GetRaceCarAIInterface());
//       and InputBuffer::SetRaceCarAIInterface (BrnAIModuleIO_InputBuffer_Accessors.cpp:218) is
//       `mRaceCarAIInterface = *lpInterface;` -- the console's XMemCpy of all 0x43D0 bytes, which
//       INCLUDES the 16 KB management queue at RaceCarAIInterface+0x2F8. The queue therefore
//       arrives at the AI module by value, as a copy, every frame.
//
//  3. CONSUMER -- this file. AIModule::Update row #16 (asm 0x8279B714) calls
//       HandleManagementEvents(lpInputBuffer), which reads
//       `lpInputBuffer->GetRaceCarAIInterface()->mManagementQueue` -- the SAME named member the
//       producer's AddEvent writes and the bridge copies. Both ends match by name; the console
//       reaches it as `RaceCarAIInterface + 760` (0x2F8), which BrnRaceCarAIInterfaces.h pins.
//
//  4. EFFECT -- E_EVENT_ACTIVATE_RACE_CAR (id 1) calls AIDriver::SetAICar, which sets
//       driver->mbIsActive = 1 and car->meCarState = E_AI_CAR_STATE_IN_RANGE. From the next frame
//       on, UpdateDrivers/StoreDrivenCarData/ProcessAIVehicleInputs all see that slot.
//
// WHICH EVENT IDS ACTIVATE A DRIVER (the answer the lane report repeats):
//    id 0  E_EVENT_ATTACH_AI_CONTROL   -- car INACTIVE -> OUT_OF_RANGE. No driver yet.
//    id 1  E_EVENT_ACTIVATE_RACE_CAR   -- ⭐ THE ONE. driver->SetAICar(car): mbIsActive = 1,
//                                          driver->mpCar = car, car->meCarState = IN_RANGE.
//    id 2  E_EVENT_DEACTIVATE_RACE_CAR -- the inverse: mbIsActive = 0, driver->mpCar = NULL,
//                                          car back to OUT_OF_RANGE.
//    id 3  E_EVENT_DETACH_AI_CONTROL   -- car OUT_OF_RANGE -> INACTIVE.
//
// =================================================================================================
// THE TWO QUEUES THIS FILE DRAINS
//
//   HandleManagementEvents: VariableEventQueue<16384,16>, console RaceCarAIInterface+0x2F8, reached
//     as InputBuffer::GetRaceCarAIInterface()->mManagementQueue. Event ids are
//     BrnAI::AIModuleIO::EEvent (BrnRaceCarAIInterfaces.h, DWARF :284) 0..7, and the console's
//     switch is a DENSE 8-entry jump table (asm 0x827987CC `cmplwi r29, 7` -> jpt_827987EC), so
//     every id maps 1:1 onto that enum with no shift.
//
//   HandleGameActions: VariableEventQueue<13312,16>, console InputBuffer+0x103BC, reached as
//     InputBuffer::GetGameActionQueue() (X360 0x8276D530). Its jump table is keyed on
//     `type - 7` (asm 0x82792084 `addi r11, r3, -7`; `cmplwi 0x7C` -> 125 cases), so IDA's
//     "jumptable case N" is action type N + 7. The sixteen live arms are types
//     7, 14, 23, 30, 34, 35, 39, 50, 99, 106, 113, 114, 120, 122, 123, 131 -- see the enum grow in
//     BrnGameActions.h for the six of those this tree did not carry yet.
//
// =================================================================================================
// CONSOLE-vs-HOST NOTES (every deviation is flagged at its site as well)
//
//  * X360 offsets in the comments are IDENTITY, never host addressing. Everything is by member.
//  * The console's asserts are reproduced non-gating (CGS_ASSERT) exactly where they fire. The
//    PC tree's `[GUARD]` null early-outs are not on x360: ARTIST has no such paths.
//  * `flt_82001CC0` (the f31 both functions preload) is 0.0f -- image.bin file offset 0x1CC0 reads
//    00000000. Spelled 0.0f here.
//  * The console's `stfs f31, <int field>` stores into meBehaviour-adjacent INT fields are 4-byte
//    zero stores; they are written as the typed zero of the real member (e.g. `miNodeCount = 0`),
//    which is the same bit pattern.
//  * TWO DIFFERENT CASTS, for two different record families. The management-event records derive
//    from CgsModule::Event (BrnRaceCarAIInterfaces.h), so the queue payload is downcast with
//    static_cast. The GAME-ACTION records derive from the empty tag `GameAction<T>`
//    (BrnGameActions.h:743) instead, which is NOT an Event, so the payload is reinterpret_cast --
//    the same idiom, for the same reason, as the other HandleGameActions in this tree
//    (BrnRaceCarEntityModule.cpp:2532).
// =================================================================================================

#include "GameSource/World/AI/BrnAIModule.h"
#include "GameSource/World/AI/BrnAICar.h"
#include "GameSource/World/AI/BrnAIDriver.h"
#include "GameSource/World/AI/BrnAIBuzzBy.h"
#include "GameSource/World/AI/BrnAIAggressiveness.h"                   // Aggressiveness::SetAggression
#include "GameSource/World/AI/BrnAISharedConstants.h"                  // EAIBehaviour / EAICarState / ERouteFindingStyle
#include "GameSource/World/AI/Route/BrnRoute.h"                        // BrnAI::Route (the in-place route invalidations)
#include "GameSource/World/AI/Route/BrnRouteMapModuleIO.h"             // RouteMapModuleIO::InputBuffer / RaceRouteRequest
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO.h"                // AIModuleIO::InputBuffer (+ its GameActionQueue)
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO_OutputBuffer.h"   // AIModuleIO::OutputBuffer (carried, never read)
#include "GameSource/World/AI/SharedIO/BrnRaceCarAIInterfaces.h"       // RaceCarAIInterface + the eight EEvent records
#include "GameSource/World/BrnWorldSharedConstants.h"                  // BrnWorld::E_CAR_CONTROL_AI_MODULE
#include "GameSource/GameState/BrnGameActions.h"                       // EGameActionType + the action records
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h"  // BrnGameState::GameModeParams
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"

#include <cmath>

// FOLDED FROM BrnAIModule_Routes.cpp
// =================================================================================================
// BrnAIModule_Routes.cpp -- the AI MODULE's side of the per-frame ROUTE round trip
// (aiwave A5, 2026-09-03). Partfile of BrnAIModule.cpp.
//
//   BrnAI::AIModule::UpdateCarRoutes  @0x827955F0  (127 insns; DWARF BrnAIModule.cpp:1495
//                                                   `void UpdateCarRoutes(OutputBuffer*, const OutputBuffer*)`)
//   + the two queue appends AIModule::Update @0x8279B478 inlines around it (0x8279B744 and
//     0x8279B800) and the read-lock bracket they share with it (0x8279B7D4 / 0x8279B808).
//
// ⭐ UpdateCarRoutes IS AN AIModule MEMBER (again, 2026-09-22): the console's body reads the two
// private player cursors and the embedded RaceBalancingManager, and the aiwave free-function form
// that took them as arguments could neither reach the manager (so the rubber-band route update was
// an empty park) nor evaluate the console's own event-117 gate. The two queue appends stay free
// functions in BrnAI::AIModuleRoutes -- they touch no module state -- and AIModule::Update /
// PausedUpdate call them in the console's order.
//
// =================================================================================================
// THE TRANSIENT "Route" IO BUFFER PAIR -- what AIModule::Update @0x8279B478 does, precisely
// =================================================================================================
// Two CgsModule::IOHelper<T> RAII objects (CgsModuleIOHelper.h: {mpStack, mpBuffer}, ctor =
// mpStack->CreateIOBuffer<T>(&mpBuffer, name) + assert, dtor = mpStack->DestroyIOBuffer<T>(&mpBuffer)
// + assert), both named "Route", both on Update's own stack frame:
//
//   INPUT  IOHelper<RouteMapModuleIO::InputBuffer>  at sp+var_90  ({mpStack @+0, mpBuffer @+4})
//     0x8279B578  ctor @0x82794B80 (lpInputBufferStack, "Route")
//                   -> IOBufferStack::CreateIOBuffer<RouteMapModuleIO::InputBuffer> @0x82791878:
//                      Alloc(0x3B0 == 944 bytes, "Route") then InputBuffer::Construct (the
//                      RaceRouteRequest[1] and ExtrapolatedRouteRequest[12] queues)
//     0x8279B92C  dtor inlined: DestroyIOBuffer<RouteMapModuleIO::InputBuffer> @0x8278A200
//                   (IOBuffer::Destruct + Free(944)), asserted (CgsModuleIOHelper.h:57)
//     SCOPE: the WHOLE non-paused body -- created before the input/output locks, destroyed after
//     StopMonitor, i.e. it exists even on frames where mbPlayerDataSet is clear.
//     STACK: lpInputBufferStack (Update's 2nd arg == the AI module's INPUT stack).
//
//   OUTPUT IOHelper<RouteMapModuleIO::OutputBuffer> at sp+var_A0  ({mpStack @+0, mpBuffer @+4})
//     0x8279B71C  ctor sub_82794BE8 (lpOutputBufferStack, "Route")
//                   -> CreateIOBuffer<RouteMapModuleIO::OutputBuffer> @0x82791960: Alloc(82192 ==
//                      0x14110 bytes, "Route") then OutputBuffer::Construct (RouteResponse[16])
//     0x8279B810  dtor = IOHelper<RouteMapModuleIO::OutputBuffer>::~IOHelper @0x82791820 (the
//                   export named "BrnAI::RouteMapModule") -> DestroyIOBuffer<OutputBuffer>
//                   @0x8278A2D8 (IOBuffer::Destruct + Free(82192)), asserted
//     SCOPE: inside the mbPlayerDataSet gate only -- from just after SortTrafficIntoAICars to just
//     before UpdateDrivers.
//     STACK: lpOutputBufferStack (Update's 3rd arg == the AI module's OUTPUT stack).
//
//   Both are LIFO pushes on the module's own stacks, so the destroy order (output first at
//   0x8279B810, input last at 0x8279B92C) is the reverse of the create order -- CgsIOBufferStack's
//   Free asserts exactly that.
//
// The console sequence between them (all inside the mbPlayerDataSet gate):
//   0x8279B724  IOBuffer::LockForWrite(routeIn)   (the 1-arg CgsModule::LockBuffersForIO @0x823B6F30
//                                                 is `assert(p); LockForWrite(p)`)
//   0x8279B744  routeIn->GetRaceRouteRequestQueue()->Append(*aiIn->GetRaceRouteRequestQueue())
//                                                 == AppendRaceRouteRequests() below
//   0x8279B758  UpdateCars(dt, routeIn, aiOut)     (lane A1/A2)
//   0x8279B798  mRouteRequestManager.Update(maAICars, GetAICar(mePlayerGlobalRaceCarIndex),
//                 GetAISectionsData(), routeIn, &mBuzzBy)          (BrnRouteRequestManager.cpp)
//   0x8279B7A0  IOBuffer::UnlockForWrite(routeIn)
//   0x8279B7C8  mRouteMapModule.Update(lpInputBufferStack, lpOutputBufferStack, routeIn, routeOut)
//                                                 (vtbl+68 == RouteMapModule::Update @0x82793ED8)
//   0x8279B7D4  IOBuffer::LockForRead(routeOut)
//   0x8279B7E4  UpdateCarRoutes(aiOut, routeOut)  == UpdateCarRoutes() below
//   0x8279B800  aiOut->GetRouteMapResponseQueue()->Append(*routeOut->GetRouteResponseQueue())
//                                                 == AppendRouteResponses() below
//   0x8279B808  IOBuffer::UnlockForRead(routeOut)
//   0x8279B810  ~IOHelper<OutputBuffer>           (routeOut is gone from here on)
// =================================================================================================

#include "GameSource/World/AI/BrnAIModule.h"                             // AIModule / AICar
#include "GameSource/World/AI/BrnAIModule_Routes.h"                      // the two free appends
#include "GameSource/World/AI/BrnAIDriver.h"                             // AIDriver::GetCar (event-117 gate)
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO.h"                  // AIModuleIO::InputBuffer
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO_OutputBuffer.h"     // AIModuleIO::OutputBuffer
#include "GameSource/World/AI/Route/BrnRouteMapModuleIO.h"               // the "Route" buffer pair
#include "GameSource/World/AI/Route/BrnRoute.h"                          // BrnAI::Route
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"         // VariableEventQueue<1536,16>
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"

// FOLDED FROM BrnAIModule_wS34_00.cpp
// BrnAIModule_wS34_00.cpp -- BrnAI::AIModule's release machine and its stage-enum
// post-increment (the release half of the lifecycle in BrnAIModule.cpp).

#include "GameSource/World/AI/BrnAIModule.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT

// =================================================================================================
// GameSource/World/AI/BrnAIModule.cpp  --  BrnAI::AIModule's own lifecycle spine.
//
//   AIModule::AIModule   @0x827E3780
//   AIModule::Construct  @0x82794D08  (398 insns)
//   AIModule::Prepare    @0x82798070  (224 insns)
//   AIModule::LoadMapData@0x82795340  (167 insns)
//   BrnAI::operator++(AIModule::EPrepareStage&, int) @0x82765A10
//
// =================================================================================================
// ⭐⭐⭐ WHY THIS FILE IS WHAT A CRASHED CAR HAS BEEN WAITING FOR
// =================================================================================================
// The crash exit lands `mbToBeResetOnTrack` on the RaceCar, and "CHOOSE WHERE TO PUT THE CAR"
// comes from BrnAI::ResetOnTrackManager reading the AI road network. That manager is an EMBEDDED
// MEMBER of this class, its ONLY constructor call site in the whole image is Prepare stage 3
// below, and the AI road network itself (AI.dat, "WorldMapData") is loaded by LoadMapData --
// stage 2 below.
//
// ⚠️ What is still parked is flagged individually at its site (see the Construct banner): the
// AIDebugComponent, the RouteMapDebugComponent, the six perf monitors and the ContactSpyInterface.
// =================================================================================================


namespace BrnAI
{
s32 AIModule::miUpdatePM = 0;
s32 AIModule::miUpdateCarsPM = 0;
s32 AIModule::miUpdateDriversPM = 0;
s32 AIModule::miUpdateDriverPM = 0;
s32 AIModule::miUpdateDriversRoundRobinPM = 0;
s32 AIModule::miResetOnTrackPM = 0;

namespace
{
    // The console's "is this a real number" test is a per-lane `vcmpeqfp v,v` self-compare -- a
    // NaN test, NOT a finiteness test (an infinity passes it). Spelled exactly that way.
    inline bool IsNotNaN(f32 lfValue) { return !(lfValue != lfValue); }

    // The console inlines AICar::SetBehaviour's body (WITHOUT its range assert -- there is no
    // `bl AICar::SetBehaviour` at any of these sites) in nine places across this file:
    //   mfBehaviourTimer = 0; mePreviousBehaviour = meBehaviour; meBehaviour = new.
    // Note the ORDER the asm uses: the old behaviour is loaded BEFORE the new one is stored, so a
    // self-assignment still lands the old value in mePreviousBehaviour.
    inline void SetBehaviourInline(AICar* lpCar, EAIBehaviour leBehaviour)
    {
        const EAIBehaviour lePrevious = lpCar->meBehaviour;
        lpCar->mfBehaviourTimer   = 0.0f;
        lpCar->meBehaviour        = leBehaviour;
        lpCar->mePreviousBehaviour = lePrevious;
    }

    // The console's inlined "this route is stale" pair: Route::meStatus = E_STATUS_UNINITIALISED
    // and Route::miNodeCount = 0, both reached through the AICar pointer (mRoute is at AICar+0).
    inline void InvalidateRouteInline(AICar* lpCar)
    {
        Route* const lpRoute = lpCar->GetRoute();
        lpRoute->meStatus    = Route::E_STATUS_UNINITIALISED;   // car+0x1408
        lpRoute->miNodeCount = 0;                               // car+0x1400
    }

}

namespace AIModuleRoutes
{

namespace
{
    // DWARF GameSource/GameState/BrnGameEvents.h:127 `E_EVENT_PLAYER_ROUTE_UPDATED = 117` (the
    // `li r5, 0x75` at 0x827957D8). [FLAG header_request] the tree's BrnGameEvents.h enum does
    // not carry 117 yet; DELETE-WHEN it does and use the enumerator.
    const s32 KI_EVENT_PLAYER_ROUTE_UPDATED = 117;

}

// =================================================================================================
// 0x8279B728..0x8279B744 -- the GUI / mode-manager race-route requests that arrived through the
// AI module's own input buffer are copied onto the transient "Route" input's 1-slot queue.
//   r29 = routeIn ; bl RouteMapModuleIO::InputBuffer::GetRaceRouteRequestQueue @0x8276AE00 (W)
//   r28 = aiIn    ; bl AIModuleIO::InputBuffer::GetRaceRouteRequestQueue     @0x8276D488 (R)
//   bl BaseEventQueue<RaceRouteRequest>::Append @0x8277B588  (the "Base event queue overflow"
//   tripwire is the queue's own: the destination holds ONE request)
// PRE: lpRouteInputBuffer write-locked (0x8279B724), lpInputBuffer read-locked (0x8279B580).
// =================================================================================================
void AppendRaceRouteRequests(RouteMapModuleIO::InputBuffer* lpRouteInputBuffer,
                             const AIModuleIO::InputBuffer* lpInputBuffer)
{
    CGS_ASSERT(lpRouteInputBuffer != 0, "lpRouteInputBuffer != NULL");
    CGS_ASSERT(lpInputBuffer      != 0, "lpInputBuffer != NULL");
    if (lpRouteInputBuffer == 0 || lpInputBuffer == 0)
    {
        return;
    }

    RouteMapModuleIO::RaceRouteRequestQueue*       lpDestination = lpRouteInputBuffer->GetRaceRouteRequestQueue();
    const RouteMapModuleIO::RaceRouteRequestQueue* lpSource      = lpInputBuffer->GetRaceRouteRequestQueue();

    lpDestination->Append(*lpSource);
}

// =================================================================================================
// 0x8279B7E8..0x8279B800 -- every RouteResponse of the frame (AI-owned or not) is copied onto the
// AI module's OUTPUT buffer, where WorldModule::BridgeAIModuleToOutput (AppendRouteResponseQueue)
// carries it to the game-state / GUI bridges (BridgeWorldToGameState, BridgeWorldRouteInformationToGui).
//   bl 0x8276B148  routeOut->GetRouteResponseQueue()          (const, R; read lock asserted)
//   bl 0x8276DB18  aiOut->GetRouteMapResponseQueue()      (W; the AI output is write-locked
//                                                              by the spine at 0x8279B588)
//   bl 0x8277B668  BaseEventQueue<RouteResponse>::Append
// PRE: lpRouteOutputBuffer read-locked, lpOutputBuffer write-locked.
// =================================================================================================
void AppendRouteResponses(AIModuleIO::OutputBuffer* lpOutputBuffer,
                          const RouteMapModuleIO::OutputBuffer* lpRouteOutputBuffer)
{
    CGS_ASSERT(lpOutputBuffer      != 0, "lpOutputBuffer != NULL");
    CGS_ASSERT(lpRouteOutputBuffer != 0, "lpRouteOutputBuffer != NULL");
    if (lpOutputBuffer == 0 || lpRouteOutputBuffer == 0)
    {
        return;
    }

    const RouteMapModuleIO::RouteResponseQueue* lpSource = lpRouteOutputBuffer->GetRouteResponseQueue();
    AIModuleIO::OutputBuffer::RouteResponseQueue* lpDestination = lpOutputBuffer->GetRouteMapResponseQueue();

    lpDestination->Append(*lpSource);
}

}

// BrnAI::operator++(AIModule::EReleaseStage&, int), declared in BrnAIModule.h. The release-stage
// twin of the EPrepareStage operator in BrnAIModule.cpp: caches the current stage, advances it
// by one, asserts it has not walked past E_RELEASESTAGE_DONE and returns the old value.
AIModule::EReleaseStage operator++(AIModule::EReleaseStage& leEnumIndex, int)
{
    AIModule::EReleaseStage leOldValue = leEnumIndex;
    leEnumIndex = static_cast<AIModule::EReleaseStage>(static_cast<int>(leEnumIndex) + 1);
    CGS_ASSERT_AT(leEnumIndex <= AIModule::E_RELEASESTAGE_DONE,
               "leEnumIndex <= AIModule::E_RELEASESTAGE_DONE", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\BrnAIModule.h", 419);
    return leOldValue;
}

void AIModule::AssertNativeLayout()
{
    CGS_STATIC_ASSERT((offsetof(AIModule, maAICars) == 0x230), "maAICars native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, maAIDrivers) == 0x2EE50), "maAIDrivers native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mRaceBalancingManager) == 0x3D9D0), "mRaceBalancingManager native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mRouteRequestManager) == 0x42268), "mRouteRequestManager native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mAIDebugComponent) == 0x424AC), "mAIDebugComponent native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mResetOnTrackManager) == 0x45DB0), "mResetOnTrackManager native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mMasterRoute) == 0x46B60), "mMasterRoute native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mePrepareStage) == 0x47F6C), "mePrepareStage native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, meReleaseStage) == 0x47F70), "meReleaseStage native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, meLoadMapDataStage) == 0x47F74), "meLoadMapDataStage native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mRandom) == 0x47F80), "mRandom native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mResourceReceiverQueue) == 0x47FB0), "mResourceReceiverQueue native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mMapDataHandle) == 0x483C8), "mMapDataHandle native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mLuaDataHandle) == 0x483D0), "mLuaDataHandle native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mRouteMapModule) == 0x483D8), "mRouteMapModule native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mePlayerActiveRaceCarIndex) == 0x4E9F8), "mePlayerActiveRaceCarIndex native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mCamera) == 0x4EA00), "mCamera native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, miLineUpdateTokenCounter) == 0x4EB60), "miLineUpdateTokenCounter native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mfProgressionRankAsRatio) == 0x4EB64), "mfProgressionRankAsRatio native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mContactSpyInterface) == 0x4EB68), "mContactSpyInterface native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, muNumAggressiveCars) == 0x4EB78), "muNumAggressiveCars native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, maWayPointDistance) == 0x4EB84), "maWayPointDistance native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, meCurrentRoundRobin) == 0x4EBC8), "meCurrentRoundRobin native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, meAggressorIndex) == 0x4EBD0), "meAggressorIndex native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, meVictimIndex) == 0x4EBD4), "meVictimIndex native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, meProximityGlobalRaceCarIndexRoundRobin) == 0x4EBD8), "meProximityGlobalRaceCarIndexRoundRobin native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mBuzzBy) == 0x4EBDC), "mBuzzBy native offset");
    CGS_STATIC_ASSERT((offsetof(AIModule, mpClosestCar) == 0x4ED10), "mpClosestCar native offset");
    CGS_STATIC_ASSERT((sizeof(AIModule) == 0x4ED20), "AIModule native size");
}

AIModule::AIModule()
{
}

// The loaded AI road network. The X360's GetAISectionsData @0x8277BC00 builds a temporary
// ResourcePtr<AISectionsData> from mMapDataHandle, reads its memory resource, asserts it non-null
// ("lpAISectionsData != NULL", BrnAIModule.cpp:2485) and unlinks the temporary. This is that read
// without the temporary's intrusive-list churn -- the route map module already holds a bound
// ResourcePtr onto the same resource from its own Prepare.
const AISectionsData* AIModule::GetLoadedAISectionsData() const
{
    if ( !mRouteMapModule.HasAISectionsData() )
    {
        return 0;
    }
    return mRouteMapModule.GetAISectionsData();
}

// =================================================================================================
// Construct @0x82794D08   (398 insns)
//
//   0x82794D14  bl  CgsModule::ModuleSingleBuffered::Construct(this)
//   ...         stw 0,  0x47F6C(this)   mePrepareStage     = E_PREPARESTAGE_START
//   ...         stw 0,  0x47F74(this)   meLoadMapDataStage = 0
//   ...         stw 3,  0x47F70(this)   meReleaseStage     = E_RELEASESTAGE_DONE
//   ...         (the +270908..+270948 AIDebugComponent seed block + its Register)
//   ...         bl  BrnAI::RouteRequestManager::Construct(this + 270952)
//   ...         stw 1024, 0x47FC0 / stw 16, 0x47FC4 / stw this+0x47FC8, 0x47FB0
//                                      == EventReceiverQueue<1024,16>::Construct
//   ...         bl  CgsModule::BaseEventReceiverQueue::Clear(this + 294832)
//   ...         bl  CgsModule::ModuleSingleBuffered::Construct(this + 295896)   (mRouteMapModule)
//   ...         bl  BrnAI::RouteMapDebugComponent::Construct(this+321948, this+295896, this)
//   ...         (the this+294784 CgsNumeric::Random prime, unrolled)
//   ...         six CgsDev::PerfMonCpu::AddMonitor("AI Module, ...") + their >= 0 asserts
//   ...         bl  BrnAI::AIDebugComponent::Construct(this + 271532, this)
//   ...         35x AICar::Construct  /  8x AIDriver::Construct
//   0x82795...  stw 1,  4(this)        Module::mbIsNewModule = true
//   ...         the +322400..+322435 flag block, +322040/+322044, ContactSpyInterface::Construct
//
// ⭐ `mbIsNewModule = true` IS LOAD-BEARING AND IT IS THE LAST THING THE CONSOLE DOES. Every
// data-structure arm of CgsModule::ModuleSingleBuffered::Prepare is guarded by `if
// (!mbIsNewModule)`, and those arms Create/Prepare data structures this module does not have.
// The crash-exit wave measured exactly this: its module's Prepare gate blamed "the call resolves
// to the BASE ModuleSingleBuffered::Prepare" when the real defect was the derived Construct
// never running to set this flag. Without this store, stage 1 below would take the allocation
// path and fail.
//
void AIModule::Construct()
{
    CgsModule::ModuleSingleBuffered::Construct();                                            // PS3 :117

    mePrepareStage     = E_PREPARESTAGE_START;                                               // :119
    meReleaseStage     = E_RELEASESTAGE_DONE;                                                // :120
    meLoadMapDataStage = E_LOADMAPDATA_REQUEST_BUNDLE;                                       // :121

    mRaceBalancingManager.Construct(this);                                                   // :123
    mRouteRequestManager.Construct();                                                        // :124
    mResourceReceiverQueue.Construct();                                                      // :126
    mRouteMapModule.Construct(this);                                                         // :127
    mRandom.Construct();                                                                     // :128

    miUpdatePM = CgsDev::PerfMonCpu::AddMonitor("AI Module, Update", CgsDev::E_PMP_7, false, 5.0f, true);   // :131, 0x82794FEC..
    miUpdateCarsPM = CgsDev::PerfMonCpu::AddMonitor("AI Module, Update Cars", CgsDev::E_PMP_7, false, 5.0f, true);
    miUpdateDriversPM = CgsDev::PerfMonCpu::AddMonitor("AI Module, Update Drivers", CgsDev::E_PMP_7, false, 5.0f, true);
    miUpdateDriverPM = CgsDev::PerfMonCpu::AddMonitor("Driver, Update", CgsDev::E_PMP_7, false, 3.0f, true);
    miUpdateDriversRoundRobinPM = CgsDev::PerfMonCpu::AddMonitor("AI Module, Round Robin ", CgsDev::E_PMP_7, false, 5.0f, true);
    miResetOnTrackPM = CgsDev::PerfMonCpu::AddMonitor("AI Module, Reset On Track", CgsDev::E_PMP_7, false, 2.0f, true);

    CGS_ASSERT_AT(miUpdatePM >= 0, "miUpdatePM >= 0", CGS_ARTIST_FILE, 138);
    CGS_ASSERT_AT(miUpdateCarsPM >= 0, "miUpdateCarsPM >= 0", CGS_ARTIST_FILE, 139);
    CGS_ASSERT_AT(miUpdateDriversPM >= 0, "miUpdateDriversPM >= 0", CGS_ARTIST_FILE, 140);
    CGS_ASSERT_AT(miUpdateDriverPM >= 0, "miUpdateDriverPM >= 0", CGS_ARTIST_FILE, 141);
    CGS_ASSERT_AT(miResetOnTrackPM >= 0, "miResetOnTrackPM >= 0", CGS_ARTIST_FILE, 142);

    mAIDebugComponent.Construct(this);                                                       // :146

    EGlobalRaceCarIndex leGlobalRaceCarIndex;                                                // DWARF :150
    for (leGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0;
         leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT;
         leGlobalRaceCarIndex++)
    {
        GetAICar(leGlobalRaceCarIndex)->Construct(leGlobalRaceCarIndex);                     // :153
    }

    EActiveRaceCarIndex leActiveRaceCarIndex;                                                // DWARF :157
    for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++)
    {
        GetAIDriver(leActiveRaceCarIndex)->Construct();                                      // :160
    }

    // 0x82795244..0x82795318. The console leaves mbDonutStart (+0x4EB80) alone.
    miLineUpdateTokenCounter = 0;                                                            // :163
    muNumAggressiveCars      = 3;                                                            // :165
    mbDoInRangeCatchup       = true;
    mbDoOutOfRangeCatchup    = true;
    mbDoAggressiveDriving    = true;
    mbEnableDrivingInput     = true;
    mbIsInOnlineGameMode     = false;
    mbIsInGameMode           = false;
    mbAIDrivesPlayer         = false;
    mbAIPlayerInvulnerable   = true;
    mbFullRollingStart       = false;
    mbHighTakenDownPenalty   = false;                                                        // :176

    mbIsNewModule = true;                                                                    // :182

    mePlayerActiveRaceCarIndex       = E_ACTIVE_RACE_CAR_INDEX_0;                            // :184
    mePlayerGlobalRaceCarIndex       = E_GLOBAL_RACE_CAR_INDEX_0;
    meSpeedSelectionMethod           = E_AI_SPEED_SELECTION_METHOD_FREE_ROAM;
    meDefaultPlayerRouteFindingStyle = E_ROUTE_FINDING_FREE_ROAM;
    meDefaultAIRouteFindingStyle     = E_ROUTE_FINDING_FREE_ROAM;                            // :188

    mContactSpyInterface.Construct();                                                        // :189
    mMasterRoute.Construct();                                                                // :190
}

// =================================================================================================
// SetupRaceBalancingManager  (declaration reference BrnAIModule.cpp)
//
// Seeds the race-balancing rubber-band for the mode that is starting. Only modes carrying the
// balance flag (+0x864 bit 0x8000, `ld r11,0x860(params) ; rlwinm r11,r11,0,16,16`) are balanced;
// every other mode leaves the manager untouched and the rivals run at their unbalanced pace.
// For each rival the mode declares, its OpponentBalanceData's two 8-point catch-up curves are
// copied into a stack RaceBalancingGraph (ahead row then behind row, point by point) and appended
// to a 7-slot array, which is handed to RaceBalancingManager::OnRaceStart together
// with the mode's checkpoint count and the module's take-down-penalty flag.
// =================================================================================================
void AIModule::SetupRaceBalancingManager(const BrnGameState::GameModeParams* lpGameModeParams)
{
    if (lpGameModeParams->GetFlag(0x8000u))                                                  // PS3 :204, rlwinm 0,16,16
    {
        CgsContainers::Array<RaceBalancingGraph, 7u> lRaceBalancingGraphArray;               // DWARF :206
        s32 liOpponentIndex;                                                                 // DWARF :207

        lRaceBalancingGraphArray.Construct();

        for (liOpponentIndex = 0; liOpponentIndex < lpGameModeParams->GetOpponentCount(); ++liOpponentIndex)   // :211
        {
            s32                liPointIndex;                                                 // DWARF :213
            RaceBalancingGraph lRaceBalancingGraph;                                          // DWARF :214
            const BrnProgression::OpponentBalanceData* lpRaceBalanceData =
                lpGameModeParams->GetOpponentData(liOpponentIndex)->GetRaceBalanceData();    // DWARF :215

            lRaceBalancingGraph.Construct();

            for (liPointIndex = 0; liPointIndex < RaceBalancingGraph::KI_GRAPH_POINT_COUNT; ++liPointIndex)   // :219
            {
                lRaceBalancingGraph.SetPoint(E_GRAPH_TYPE_AHEAD, liPointIndex, lpRaceBalanceData->GetAheadTime(liPointIndex));
                lRaceBalancingGraph.SetPoint(E_GRAPH_TYPE_BEHIND, liPointIndex, lpRaceBalanceData->GetBehindTime(liPointIndex));
            }

            lRaceBalancingGraphArray.Append(lRaceBalancingGraph);
        }

        mRaceBalancingManager.OnRaceStart(&lRaceBalancingGraphArray, lpGameModeParams->GetCheckpointCount(),
                                          mbHighTakenDownPenalty);                           // :228, lbzx r6, +0x4EB81
    }
}

// =================================================================================================
// Prepare @0x82798070   (224 insns)   -- a 6-stage machine over mePrepareStage (+294764),
// re-entered once per frame from WorldModule::Prepare stage eWorldPrepareAI until it returns true.
// The console's switch falls THROUGH from each case into the next, so one frame can complete
// several stages; the jump table at 0x8279810C is the resume-point dispatch.
//
//   case 0 START      ++stage; mResourceReceiverQueue.Clear(); DebugComponent::Register(+271532)
//   case 1 MANAGER    if (!ModuleSingleBuffered::Prepare(this)) return false; ++stage
//   case 2 RESOURCES  if (!LoadMapData(this, lpOutputBuffer)) return false;   ++stage
//   case 3 ROUTEMAP   if ((*(vtbl(this+295896) + 64))(this+295896, *(u64*)(this+295880)))
//                     { +322500 = 0;
//                       ResetOnTrackManager::Construct(this+286128,
//                                                      ResourcePtr<AISectionsData>(this+295880),
//                                                      this+560);
//                       ++stage; ... } else return false
//   case 4 AICARS     AIDriver::Prepare(GetAIDriver(i), GetAISectionsData(), i, this+294784) x8
//                     + the +322400..+322832 owner/flag block + the flt_8300D5A0.. rodata seeds
//   case 5 DONE       meReleaseStage = E_RELEASESTAGE_START; return true
//
// ⭐ vtable slot 64/4 == 16 is one past ModuleSingleBuffered's last virtual, i.e.
// RouteMapModule's OWN first -- which is RouteMapModule::Prepare @0x8277FDE8. Written by name.
// ⭐ `ld r4, 0(this+295880)` is ONE 64-bit load: the console passes the whole 8-byte
// ResourceHandle by value in a single GPR.
//
// Stage 4 is whole since 2026-09-22 (crash parity G05-D1): AIDriver::Prepare x8, the cursor /
// closest-car / take-down-penalty stores, and the inlined BuzzBy::Prepare -- including the
// Construct of BuzzBy's file-static Random (the flt_8300D5A0.. words, which are that Random's ring,
// not independent globals).
// =================================================================================================
bool AIModule::Prepare( const BrnResource::GameDataIO::AllocatorList* lpAllocatorList,
                        AIModuleIO::OutputBuffer* lpOutputBuffer )
{
    CGS_ASSERT_AT( lpAllocatorList != NULL, "lpAllocatorList != NULL" , CGS_ARTIST_FILE, 248);
    CGS_ASSERT_AT( lpOutputBuffer != NULL, "lpOutputBuffer != NULL" , CGS_ARTIST_FILE, 249);

    switch ( mePrepareStage )                                                                // PS3 :250
    {
        case E_PREPARESTAGE_START:
            mePrepareStage++;                                                                // :254
            mResourceReceiverQueue.Clear();
            mAIDebugComponent.Register();                                                    // :259
            // fall through

        case E_PREPARESTAGE_MANAGER:
            if ( !CgsModule::ModuleSingleBuffered::Prepare() )                               // :266
            {
                break;
            }
            mePrepareStage++;                                                                // :270
            // fall through

        case E_PREPARESTAGE_RESOURCES:
            if ( !LoadMapData( lpOutputBuffer ) )                                            // :276
            {
                break;
            }
            mePrepareStage++;                                                                // :281
            // fall through

        case E_PREPARESTAGE_ROUTEMAP:
            if ( !mRouteMapModule.Prepare( mMapDataHandle ) )                                // :287
            {
                break;
            }

            maWayPointDistance.Construct();
            mResetOnTrackManager.Construct( CgsResource::ResourcePtr<AISectionsData>( mMapDataHandle ), maAICars );   // :294
            mePrepareStage++;                                                                // :296
            // fall through

        case E_PREPARESTAGE_AICARS:
        {
            EActiveRaceCarIndex leActiveRaceCarIndex;                                        // DWARF :302
            AISectionsData*     lpAISectionsData = GetAISectionsData();                      // DWARF :303
            s32                 liRoundRobinIndex;                                           // DWARF :304

            meAggressorIndex = E_ACTIVE_RACE_CAR_INDEX_0;                                    // :307
            meVictimIndex    = E_ACTIVE_RACE_CAR_INDEX_0;

            for ( leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;                          // :311
                  leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                  leActiveRaceCarIndex++ )
            {
                GetAIDriver( leActiveRaceCarIndex )->Prepare( lpAISectionsData, leActiveRaceCarIndex, &mRandom );   // :313
            }

            miLineUpdateTokenCounter = 0;                                                    // :317

            for ( liRoundRobinIndex = 0; liRoundRobinIndex < E_ROUND_ROBIN_COUNT; ++liRoundRobinIndex )   // :320
            {
                meCurrentRoundRobin[liRoundRobinIndex] = E_ACTIVE_RACE_CAR_INDEX_0;          // :322
            }

            meProximityGlobalRaceCarIndexRoundRobin = E_GLOBAL_RACE_CAR_INDEX_0;             // :327
            mBuzzBy.Prepare( maAICars, &mResetOnTrackManager );                              // :331
            mfClosestDistance      = FLT_MAX;                                                // :335, flt_8204F664
            mpClosestCar           = NULL;                                                   // :336
            mbHighTakenDownPenalty = false;                                                  // :338
            mePrepareStage++;
            // fall through
        }

        case E_PREPARESTAGE_DONE:
            meReleaseStage = E_RELEASESTAGE_START;                                           // :344
            return true;

        default:
            CGS_FAIL_AT( "0", CGS_ARTIST_FILE, 353 );                                        // :351
            break;
    }

    return false;                                                                            // :355
}

// =================================================================================================
// LoadMapData @0x82795340   (167 insns)   -- Prepare stage 2. A 5-state sub-machine over
// meLoadMapDataStage (+294772) that loads the AI bundle and then acquires the road network out of
// it. THIS IS THE FUNCTION THAT MAKES THE AI ROAD NETWORK EXIST.
//
//   case 0  LockForWrite(out); iface = out->GetAIResourceRequestInterface();
//           assert(iface); iface->LoadBundle(&mResourceReceiverQueue, 1, 5, "AI.dat", false);
//           UnlockForWrite(out); stage = 1
//   case 1  if (mResourceReceiverQueue count < 1) return false;
//           mResourceReceiverQueue.Clear(); stage = 2
//   case 2  LockForWrite(out); iface = out->GetAIResourceRequestInterface(); assert(iface);
//           record { mpUser = &mResourceReceiverQueue, miEventId = 1, miPoolId = 5,
//                    mResourceId = ID::HashString("WorldMapData") };
//           VariableEventQueue<4096,16>::AddEvent(iface, &record, 4, 24);
//           UnlockForWrite(out); stage = 3
//   case 3  if (count < 1) return false;
//           walk the receiver queue; for each event with miEventId == 1 copy the reply's
//           {mpResourceMemory, mpSourceEntry} pair into mMapDataHandle; return true
//   case 4  return true
//
// ⭐ THE `| 0x500000000` IS THE KNOWN HEX-RAYS FUSION ARTIFACT, NOT PART OF THE ID. The
// decompiler fuses the interleaved `li r10, 5` (which is the SEPARATE miPoolId store at +0x08)
// into the `std` of the hash. The tree already documents this family in
// BrnGameDataRequestQueueImpl.h ("TAGGED-ID CORRECTION"): CgsResource::ID::HashString ends
// `clrldi r3,r11,32` and Pool::FindResource compares the whole 64-bit value, so an id with the
// pool packed into the top bits matches NOTHING and the request parks on the receiver queue for
// ever. The case-2 record is therefore spelled through the committed
// RequestInterface<N>::AcquireResource builder, which builds exactly that record (mpUser,
// miEventId, miPoolId and the untagged 64-bit resource id) and posts it with type 4.
//
// ⭐ THE REPLY IS READ BY MEMBER, NEVER AT THE CONSOLE'S LITERAL +0x18/+0x1C. The X360 does
// `this[73970] = v9[6]; this[73971] = v9[7]`, i.e. the pair at payload +24/+28 -- which IS
// CgsResource::Events::AcquireResourceResponse::{mpResourceMemory, mpSourceEntry}
// (PoolModule::DoAcquireResourceRequest @0x828FCD48 builds it). The host handle is 16 bytes where
// the console's is 8 and every literal past it shifts, so the read goes through the member names.
// Same idiom as StuntManager's district-map acquire and StreetManager::LoadDistrictMap.
//
// ⚠️ FAITHFUL, NOT "FIXED": case 3 never advances the stage to 4. It does not need to -- Prepare
// only calls this while ITS stage is RESOURCES, and the moment this returns true Prepare steps
// past it and never calls again. Left exactly as the console has it.
// =================================================================================================
bool AIModule::LoadMapData( AIModuleIO::OutputBuffer* lpOutputBuffer )
{
    CGS_ASSERT_AT( lpOutputBuffer != 0, "lpOutputBuffer != NULL" , CGS_ARTIST_FILE, 372);

    switch ( meLoadMapDataStage )
    {
        case E_LOADMAPDATA_REQUEST_BUNDLE:
        {
            lpOutputBuffer->LockForWrite();

            BrnResource::GameDataIO::RequestInterface<4096>* lpResourceRequestInterface =
                lpOutputBuffer->GetAIResourceRequestInterface();
            CGS_ASSERT_AT( lpResourceRequestInterface != 0, "lpResourceRequestInterface != NULL", CGS_ARTIST_FILE, 386);   // ARTIST 0x827953F8..0C (li r5,0x182)

            lpResourceRequestInterface->LoadBundle( &mResourceReceiverQueue, 1, 5, "AI.dat", false );

            lpOutputBuffer->UnlockForWrite();

            meLoadMapDataStage = E_LOADMAPDATA_AWAIT_BUNDLE;
        }
        // fall through

        case E_LOADMAPDATA_AWAIT_BUNDLE:
        {
            if ( mResourceReceiverQueue.GetCount() < 1 )
            {
                return false;
            }
            mResourceReceiverQueue.Clear();
            meLoadMapDataStage = E_LOADMAPDATA_REQUEST_MAPDATA;
        }
        // fall through

        case E_LOADMAPDATA_REQUEST_MAPDATA:
        {
            lpOutputBuffer->LockForWrite();

            BrnResource::GameDataIO::RequestInterface<4096>* lpResourceRequestInterface =
                lpOutputBuffer->GetAIResourceRequestInterface();
            CGS_ASSERT_AT( lpResourceRequestInterface != 0, "lpResourceRequestInterface != NULL", CGS_ARTIST_FILE, 418);   // ARTIST 0x82795480..94 (li r5,0x1a2)

            lpResourceRequestInterface->AcquireResource( &mResourceReceiverQueue, 1, 5,
                                                         "WorldMapData" );

            lpOutputBuffer->UnlockForWrite();

            meLoadMapDataStage = E_LOADMAPDATA_AWAIT_MAPDATA;
        }
        // fall through

        case E_LOADMAPDATA_AWAIT_MAPDATA:
        {
            if ( mResourceReceiverQueue.GetCount() < 1 )
            {
                return false;
            }

            const CgsModule::Event* lpEvent = 0;
            s32                     liEventSize  = 0;
            mResourceReceiverQueue.GetFirstEvent( &lpEvent, &liEventSize );

            while ( lpEvent != 0 )
            {
                // reinterpret_cast, not static_cast: CgsResource::Events::Event and
                // CgsModule::Event are unrelated roots and the receiver queue hands out the
                // module one.
                const CgsResource::Events::AcquireResourceResponse* lpAcquire =
                    reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>( lpEvent );
                CGS_ASSERT_AT( lpAcquire != 0, "lpAcquire", CGS_ARTIST_FILE, 445);   // ARTIST 0x82795540..54 (li r5,0x1bd; string 0x8200BFDC)

                if ( lpAcquire->miEventId != 1 )   // ARTIST 0x82795560 beq -> the copy; the failure falls through first
                {
                    CGS_FAIL_AT(
                        "AIModule::LoadMapData, have received a resource with an ID that wasn't requested" , CGS_ARTIST_FILE, 469);
                }
                else
                {
                    mMapDataHandle = lpAcquire->GetHandle();
                    // DWARF CgsResourceIOEvents.h:816 GetHandle()
                }

                mResourceReceiverQueue.GetNextEvent( lpEvent, &lpEvent, &liEventSize );
            }

            return true;
        }

        case E_LOADMAPDATA_DONE:
        {
            return true;
        }

        default:
        {
            CGS_FAIL_AT( "AIModule::LoadMapData in a weird state" , CGS_ARTIST_FILE, 491);
            return true;
        }
    }
}

// =================================================================================================
// Release (vtable slot 2), the mirror of Prepare: a 4-stage machine over meReleaseStage (+0x47F70)
// re-entered from WorldModule::Release stage eWorldReleaseAI until it returns true. Each case
// falls through into the next, so one call can finish several stages:
//
//   case 0 START     mResourceReceiverQueue.Clear() (+0x47FB0); ++stage
//   case 1 BASE      if (!ModuleSingleBuffered::Release()) return false; ++stage
//   case 2 ROUTEMAP  if (!mRouteMapModule.Release()) return false; ++stage   (vtbl+8 on +0x483D8)
//   case 3 DONE      mePrepareStage = E_PREPARESTAGE_START (+0x47F6C); return true
//   default          assert "0"; return false
// =================================================================================================
bool AIModule::Release()
{
    switch ( meReleaseStage )
    {
        case E_RELEASESTAGE_START:
        {
            mResourceReceiverQueue.Clear();
            meReleaseStage++;
        }
        // fall through

        case E_RELEASESTAGE_BASE:
        {
            if ( !CgsModule::ModuleSingleBuffered::Release() )
            {
                return false;
            }
            meReleaseStage++;
        }
        // fall through

        case E_RELEASESTAGE_ROUTEMAP:
        {
            if ( !mRouteMapModule.Release() )
            {
                return false;
            }
            meReleaseStage++;
        }
        // fall through

        case E_RELEASESTAGE_DONE:
        {
            mePrepareStage = E_PREPARESTAGE_START;
            return true;
        }

        default:
        {
            CGS_ASSERT_AT( false,
                "0",
                    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
                    "../World/AI/BrnAIModule.cpp", 550 /* ARTIST 0x8276E34C */);

            return false;
        }
    }
}

// =================================================================================================
// Destruct @0x8276E380 (vtable 0x820D0D98 slot 3). Its only dispatch is WorldModule::Destruct
// @0x827BD108..0x827BD11C (vtbl+0xC on mAIModule) <- BrnGameModule::Destruct @0x823BC868 <- the tail
// of main (0x827E6640); the PC's BrnMain.cpp GameRelease leaves that chain gated, so nothing on this
// build reaches it yet.
//
//   0x8276E398              ModuleSingleBuffered::Destruct()
//   0x8276E39C..0x8276E3A4  mResourceReceiverQueue.Clear()                         (this + 0x47FB0)
//   0x8276E3A8..0x8276E3BC  vtbl+0xC on mRouteMapModule (this + 0x483D8) == RouteMapModule::Destruct
//                           @0x827750D0; the tree has no override, so ModuleSingleBuffered::Destruct
//                           -- the non-debug half of 0x827750D0
//   0x8276E3C0..0x8276E400  the AIDebugComponent (this + 0x424AC) Destruct, inlined: assert
//                           `mpAIModule != NULL` (BrnAIDebugComponent.cpp:265), mpAIModule = NULL,
//                           then the ICF-folded empty base Destruct
//   0x8276E404..0x8276E40C  mContactSpyInterface.Construct()                      (this + 0x4EB68)
//
// It is reached only at process teardown, never per frame.
// =================================================================================================
void AIModule::Destruct()
{
    CgsModule::ModuleSingleBuffered::Destruct();
    mResourceReceiverQueue.Clear();
    mRouteMapModule.Destruct();
    mAIDebugComponent.Destruct();
    mContactSpyInterface.Construct();
}

// =================================================================================================
// OnRaceCarReachedFinish @0x8277B8D0   (DWARF BrnAIModule.cpp:821)
//
// One car crossed the line. Its route is invalidated; a NON-player finisher that was racing is
// switched onto an "away from the action" style -- AVOID_PLAYER(4) when the player is still
// racing, ALWAYS_STRAIGHT(5) when the player is not -- and its speed-selection method goes back to
// free-roam. A player finisher only gets the route invalidation.
// =================================================================================================
void AIModule::OnRaceCarReachedFinish(
        const BrnGameState::GameStateModuleIO::RaceCarReachedFinishAction* lpAction)
{
    // PS3 :823. The player's car is fetched first (0x8277B8F0), then the finisher (0x8277B900).
    GetAICar(lpAction->meGlobalRaceCarIndex)->OnCrossedFinishLine(GetAICar(mePlayerGlobalRaceCarIndex));
}

// =================================================================================================
// OnRaceCarReachedCheckpoint @0x8278A658   (DWARF BrnAIModule.cpp:835)   (50 insns; whole)
//
// An ARTIST export hole -- no .ida-exports JSON and no row in the name index; HandleGameActions
// reaches it with `bl 0x8278A658` @0x827922B4 -- decoded whole with tools/re/ppcdis.py 0x8278A658
// (0x8278A658..0x8278A718; crash parity CC-10). A race car crossed a checkpoint: its AICar drops
// its route so the route-request brain plans the next leg, aims at the NEXT checkpoint's AI
// section and advances its checkpoint cursor; for an AI opponent the rubber band then logs it.
//   0x8278A674/0x8278A678  lpAICar = GetAICar(action->meGlobalRaceCarIndex)          (lwz 4(r31))
//   0x8278A680..0x8278A6D0 AICar::OnReachedCheckpoint(action->miCheckPointIndex (lwz 8(r31)),
//                              action->muNextCheckpointAISectionIndex (lhz 0xC(r31)))   -- inlined
//   0x8278A6B8..0x8278A6F0 if (AICar::IsOpponent())                                    -- inlined
//   0x8278A6F4..0x8278A700   RaceBalancingManager::OnOpponentReachedCheckpoint @0x82789D88
//                              (this + 0x3D9D0 == &mRaceBalancingManager, lpAICar,
//                               action->miCheckPointIndex (lwz 8(r31), reloaded))
// The PS3 twin (DecFIGS @0x9CB6D4) is the same shape. The console tests nothing on the car: the
// producer, ModeManager::TransmitAndIncrementCheckPointsReached, asserts the global index is in
// range before it posts, so GetAICar never reaches its PC-only bail (0) from here.
// =================================================================================================
void AIModule::OnRaceCarReachedCheckpoint(
        const BrnGameState::GameStateModuleIO::RaceCarReachedCheckpointAction* lpRaceCarReachedCheckpointAction)
{
    AICar* const lpAICar = GetAICar(lpRaceCarReachedCheckpointAction->meGlobalRaceCarIndex);   // PS3 :837

    lpAICar->InvalidateRoute();                                                                // :839
    lpAICar->OnReachedCheckpoint(lpRaceCarReachedCheckpointAction->miCheckPointIndex,          // :842
                                 lpRaceCarReachedCheckpointAction->muNextCheckpointAISectionIndex);

    if (lpAICar->IsOpponent())
    {
        mRaceBalancingManager.OnOpponentReachedCheckpoint(
            lpAICar, lpRaceCarReachedCheckpointAction->miCheckPointIndex);                     // :846, 0x8278A700
    }
}

// =================================================================================================
// OnModeFinished @0x8277B970   (DWARF BrnAIModule.cpp:859)
//
// The mode is over. Every ACTIVE car has its route invalidated; the player-flagged cars also get
// the post-race behaviour the notify record's single byte selects (won -> POST_RACE_WIN(9),
// lost -> POST_RACE_LOSE(10)) plus a route-style/method reset and a fresh route timestamp.
//
// NOTE the console's gate at 0x8277B9AC is `mbIsPlayer` (car+0x1549), NOT mbIsInGameMode --
// the outer arm runs for every ACTIVE car, the inner one only for the player's.
// =================================================================================================
void AIModule::OnModeFinished(const BrnGameState::GameStateModuleIO::FinishedModeNotifyAction* lpFinishedModeAction)
{
    for (EGlobalRaceCarIndex leIndex = E_GLOBAL_RACE_CAR_INDEX_0;                             // PS3 :864
         leIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT;
         leIndex++)
    {
        AICar* const lpAICar = GetAICar(leIndex);
        if (lpAICar->IsActive())                                                              // :868
        {
            // :870, ARTIST 0x8277B9E8 reads the action with no null test.
            lpAICar->OnFinishedMode(lpFinishedModeAction->mbPlayerWon);
        }
    }
}

// =================================================================================================
// OnPlayerTakedown  (declaration reference BrnAIModule.cpp)
//
// One rival was taken down by the player: bump that rival's race-balancing take-down tally, which
// RaceBalancingRoute::GetTime weights by mfTakenDownTimePenalty, so the rubber-band gives a rival
// the player keeps wrecking a correspondingly easier par time.
//
// The console reaches BOTH of the seats it needs off ONE base register --
// `addis r11,r31,4 ; addi r11,r11,-0x2630` == module + 0x3D9D0 == &mRaceBalancingManager -- and
// then uses +0x4878 (mbInRace) and +0x1C4 (maRaceBalancingRoutes). Nothing here belongs to the AI
// debug overlay.
// =================================================================================================
void AIModule::OnPlayerTakedown(
        const BrnGameState::GameStateModuleIO::OnPlayerTakedownAction* lpOnPlayerTakedownAction)
{
    AICar* const lpAICar = GetAICar(lpOnPlayerTakedownAction->meVictimGlobalRaceCarIndex);

    // The victim has to be one of the mode's numbered rivals and not the player's own car; the
    // console tests the raw +0x153A byte against the 0xFF "no slot" sentinel before sign-extending
    // it for the array index.
    if (lpAICar->IsOpponent())
    {
        mRaceBalancingManager.OnOpponentTakenDown(lpAICar);
    }
}

// =================================================================================================
// OnModeStart @0x82791DB8   (DWARF BrnAIModule.cpp:903)
//
// Latch the mode's AI configuration out of its GameModeParams: the driving-input / online bytes,
// the race balancing, the route heuristic and every checkpoint's blocked sections, the aggressive
// car count, the route-finding and speed-selection styles, the start flags, and the master route.
// =================================================================================================
void AIModule::OnModeStart(const BrnGameState::GameModeParams* lpGameModeParams)
{
    CGS_ASSERT_AT(lpGameModeParams != 0, "lpGameModeParams != NULL", CGS_ARTIST_FILE, 911);                            // :911

    // +0x94 IS GameModeParams::mbIsOnline (crash parity G04-D2, 2026-09-22 -- the old park said it
    // had no pinned member): GameModeParams::Construct @0x8231C370 zeroes it (`stb 0, 0x94(r3)`),
    // every online mode's Start stores 1 there (OnlineRaceMode 0x82338F24, OnlineRoadRageMode
    // 0x8233951C, OnlineStuntRunMode 0x82339ECC, OnlineShowtimeMode 0x823222B4,
    // OnlineFreeBurnLobbyMode 0x82322374), and the PC online Starts already write
    // `lpGameModeParams->mbIsOnline = true`. Offline the byte is 0, so these store exactly the
    // Construct values; an online mode now turns the AI's driving input off as the console does.
    mbEnableDrivingInput     = !lpGameModeParams->mbIsOnline;                                  // 0x82791DF4 lbz 0x94 ; cntlzw ; extrwi -> 0x82791E1C stbx 0x4EB7C
    mbIsInOnlineGameMode     = lpGameModeParams->mbIsOnline;                                   // 0x82791E24 lbz 0x94 -> 0x82791E38 stbx 0x4EB7D
    mbIsInGameMode           = true;                                                          // 0x82791E34 (stb 1, 0x4EB7E)
    mfProgressionRankAsRatio = lpGameModeParams->mfProgressionRankAsRatio;                    // 0x82791E3C/40 (lfs 4)

    SetupRaceBalancingManager(lpGameModeParams);                                              // 0x82791E44

    // 0x82791E4C `lwz r11, 0x854(params)` -> 0x82791E64 `stwx r11, this, 0x424A8`: the mode's A*
    // heuristic into mRouteRequestManager (console +270952) + 0x240 == meDefaultAStarDistanceFunction
    // -- the inlined SetDefaultAStarDistanceFunction. GenerateStandardRouteRequest @0x82791490 reads
    // it for every non-player RACE route. ModeManager::SetupPathfinding writes the 0/1/2 it copies.
    // (Crash parity G04-D1, 2026-09-22 -- the park that stood here called the member absent.)
    mRouteRequestManager.SetDefaultAStarDistanceFunction(
        static_cast<AStarDistanceFunction>(static_cast<s32>(lpGameModeParams->GetAStarDistanceFunction())));

    // 0x82791E90..0x82791F14: every checkpoint's blocked sections into the RRM slot of the same index
    // (crash parity G04-D1, 2026-09-23 -- a FLAG stood here while the accessor had no body). The count
    // is re-read every pass (0x82791E90 `lwz 0x2C0(params+0x260)` with GetCheckpointCount's "Array used
    // before Construct/Clear" assert); CheckpointData_16__ @0x822AE100 is the checked element read;
    // `addi r4, cp, 8` is GetBlockSectionIds(); then the inlined SetBlockSections (:101 assert,
    // `stw 0, 0x20(slot)`, AppendArray<8> @0x8278A108). GenerateStandardRouteRequest @0x82791490 reads
    // the slots for every RACE-style route (AICar::OnModeStart sets car+0x153D for RACE).
    for (s32 liCheckpointIndex = 0; liCheckpointIndex < lpGameModeParams->GetCheckpointCount(); ++liCheckpointIndex)
    {
        mRouteRequestManager.SetBlockSections(
            liCheckpointIndex, lpGameModeParams->GetCheckpointData(liCheckpointIndex)->GetBlockSectionIds());
    }

    muNumAggressiveCars              = static_cast<u8>(lpGameModeParams->GetAIAggressiveCarCount());  // 0x82791F38 (lbz 0x84C)
    meDefaultPlayerRouteFindingStyle = static_cast<ERouteFindingStyle>(
                                           lpGameModeParams->GetDefaultPlayerRouteFindingStyle());   // 0x82791F44 (0x840)
    meDefaultAIRouteFindingStyle     = static_cast<ERouteFindingStyle>(
                                           lpGameModeParams->GetDefaultAIRouteFindingStyle());       // 0x82791F4C (0x844)
    meSpeedSelectionMethod           = static_cast<EAISpeedSelectionMethod>(
                                           lpGameModeParams->GetAISpeedSelectionMethod());           // 0x82791F54 (0x848)

    // asm 0x82791F58..0x82791FB0: two bits out of the mode's flag word.
    mbFullRollingStart = lpGameModeParams->GetFlag(0x04000000u);                              // rlwinm 0,5,5
    mbDonutStart       = lpGameModeParams->GetFlag(0x08000000u);                              // rlwinm 0,4,4

    // asm 0x82791FB4..0x82791FBC: the master route is dropped (all three head words).
    mMasterRoute.Construct();

    mBuzzBy.SetInGameMode(true);                                                              // 0x82791FC0 (stb 1, 0x4EBE0)
}

// =================================================================================================
// OnModeStartRacing @0x8276E4B0   (DWARF BrnAIModule.cpp:953)
//
// `lbSkipPlayerCar` (r4) is set by the FULL-ROLLING-START path (HandleGameActions action 30) and
// clear by the normal start (action 34). Every in-mode, ACTIVE car that is not being skipped gets
// AICar::OnModeStartRacing; the master route is then rebuilt from the player's car unless the mode
// is online; and both start-mechanism flags are consumed.
//
// `*(this + 270921) = 0` is mRaceBalancingManager.mbOnStartLine (module + 0x42249
// == manager + 0x4879): the grid has released, so the rubber-band stops holding the field on the
// start line. That is the manager's OnRaceStartPlaying, inlined.
// =================================================================================================
void AIModule::OnModeStartRacing(bool lbSkipPlayerCar)
{
    mRaceBalancingManager.OnRaceStartPlaying();

    for (EGlobalRaceCarIndex leIndex = E_GLOBAL_RACE_CAR_INDEX_0;
         leIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT;
         leIndex++)
    {
        AICar* const lpCar = GetAICar(leIndex);
        // asm 0x8276E4E8: skip the player's own car when lbSkipPlayerCar is set.
        if (lbSkipPlayerCar && lpCar->mbIsPlayer)
        {
            continue;
        }
        // asm 0x8276E4F8..0x8276E510: IsActive() && mbIsInGameMode.
        if (lpCar->IsActive() && lpCar->mbIsInGameMode)
        {
            lpCar->OnModeStartRacing();                                                     // 0x82765C50
        }
    }

    // asm 0x8276E55C..0x8276E578: offline only -- rebuild the master route from the player's car.
    // `Route::Construct(this + 289632, GetAICar(mePlayerGlobalRaceCarIndex))` -- the console hands
    // the AICar POINTER straight in as the source Route because mRoute sits at AICar+0.
    // DWARF lists GetPlayerCar (no local); ARTIST has no null test of it (0x8276E594..0x8276E5A0).
    if (!mbIsInOnlineGameMode)
    {
        mMasterRoute.Construct(GetPlayerCar()->GetRoute());
    }

    mbFullRollingStart = false;                                                             // 0x8276E584
    mbDonutStart       = false;                                                             // 0x8276E58C
}

// =================================================================================================
// OnRollingStart @0x8276E5C8   (DWARF BrnAIModule.cpp:993)
//
// Every car that is in the mode starts rolling. The loop is the console's `do { } while` over all
// 35 global slots with the BurnoutConstants.h:84 post-increment guard (reproduced by
// `operator++(EGlobalRaceCarIndex&, int)`), and the body is the inlined SetBehaviour.
// =================================================================================================
void AIModule::OnRollingStart()
{
    for (EGlobalRaceCarIndex leGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0;
         leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT;
         leGlobalRaceCarIndex++)
    {
        AICar* lpAICar = GetAICar(leGlobalRaceCarIndex);
        if (lpAICar->mbIsInGameMode)
        {
            lpAICar->SetBehaviour(E_AI_BEHAVIOUR_ROLLING_START);
        }
    }
}

// =================================================================================================
// OnModeEnd @0x8277BA80   (DWARF BrnAIModule.cpp:1016)
//
// The mirror of OnModeStart. `lbRestoreDrivingInput` is HandleGameActions action 39's computed
// argument (see there); it is clear only for a non-final online round.
// =================================================================================================
void AIModule::OnModeEnd(bool lbRestoreDrivingInput)
{
    // The console's FIRST store, unconditional and before the lbRestoreDrivingInput test:
    // 0x8277BA90/0x8277BA98 `lis 4 ; ori 0x24A8` -> 0x8277BAAC `stwx r31(0), this, r11` ==
    // mRouteRequestManager.meDefaultAStarDistanceFunction = 0 (EUCLIDEAN). (Crash parity G04-D3,
    // 2026-09-22 -- parked until then as "layout not carried".)
    mRouteRequestManager.SetDefaultAStarDistanceFunction(E_ASTAR_DISTANCE_EUCLIDEAN);

    if (lbRestoreDrivingInput)                                                                // 0x8277BA9C
    {
        mbEnableDrivingInput = true;                                                          // 0x8277BAA8
        mbIsInOnlineGameMode = false;                                                         // 0x8277BAB0
    }

    muNumAggressiveCars = 3;                                                                  // 0x8277BAB8 (li 3)

    for (EGlobalRaceCarIndex leIndex = E_GLOBAL_RACE_CAR_INDEX_0;
         leIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT;
         leIndex++)
    {
        AICar* const lpCar = GetAICar(leIndex);
        if (!lpCar->mbIsInGameMode)                                                           // car+0x154B
        {
            continue;
        }

        lpCar->mfWrongWayTime            = 0.0f;                                              // car+0x14F4
        lpCar->muDestinationSectionIndex = 0x7FFF;                                            // car+0x1536
        InvalidateRouteInline(lpCar);                                                         // car+0x1408 / +0x1400
        lpCar->meRouteFindingStyle       = E_ROUTE_FINDING_FREE_ROAM;                          // car+0x14C0
        lpCar->meSpeedSelectionMethod    = E_AI_SPEED_SELECTION_METHOD_FREE_ROAM;              // car+0x14BC
        ++lpCar->miRouteTimeStamp;                                                             // car+0x1528
        lpCar->SetBehaviour(E_AI_BEHAVIOUR_CRUISING);                                     // car+0x14E0/B4/B8
        lpCar->mbIsInGameMode            = false;                                               // car+0x154B
        lpCar->mbUseAIShortcuts          = 0;                                                   // car+0x153E
        lpCar->mbWantsAlternativeRoute   = 0;                                                   // car+0x153F
        lpCar->mAggressiveness.SetAggression(0.0f);                                             // car+0x140C/0x1410
    }

    meSpeedSelectionMethod = E_AI_SPEED_SELECTION_METHOD_FREE_ROAM;                            // 0x8277BBA0 (stw 0, 0x4EB6C)

    // The four stores off `module + 0x3D9D0` (0x8277BBA8..0x8277BBB4, all four hang off the single
    // base `addis r11,r30,4 ; addi r11,r11,-0x2630` == &mRaceBalancingManager): the manager's race
    // teardown -- mbInRace, both table counts and miCheckpointCount.
    mRaceBalancingManager.OnRaceEnd();

    // 0x8277BB8C/0x8277BB98 r9 = this + 0x42288 (== mRouteRequestManager + 0x20, slot 0's count),
    // then 0x8277BBB8..0x8277BBC8 16 x `stw 0, 0(r9); r9 += 0x24`: the inlined ClearBlockSections.
    // The compiler interleaves these independent stores with OnRaceEnd's; order is immaterial.
    // (Crash parity G04-D3, 2026-09-22.)
    mRouteRequestManager.ClearBlockSections();

    mMasterRoute.Destruct();

    mBuzzBy.SetInGameMode(false);                                                              // 0x8277BC1C (stb 0, 0x4EBE0)
    mbIsInGameMode = false;                                                                    // 0x8277BC24 (stb 0, 0x4EB7E)
}

// =================================================================================================
// AIModule::UpdateCarRoutes @0x827955F0 -- hand every AI-owned RouteResponse of the frame to its car.
//
//   r29 = this, r22 = lpOutputBuffer (aiOut), r31 = lpRouteOutputBuffer (routeOut)
//   0x8279560C  assert(lpRouteOutputBuffer != NULL)                             (:1503)
//   0x82795638  r25 = routeOut->GetRouteResponseQueue()  (const, R @0x8276B148 -- asserts the
//               read lock the caller took at 0x8279B7D4)
//   0x82795640  assert(lpRouteResponseQueue != NULL)                            (:1507)
//   0x82795664  r26 = queue->miLength ; for (i = 0; i < r26; ++i)
//   0x8279568C    r30 = &queue->GetEvent(i)  (@0x823AC158, the 5136-stride checked accessor)
//   0x82795694    assert(lpRouteResponse != NULL)                               (:1517)
//   0x827956B4    if (response->muOwnerId (+0x140C) != 0) continue     -- E_OWNER_AI only;
//                 GUI / mode-manager routes are for the bridge, not for a car
//   0x827956C4    car = GetAICar(response->muEventId (+0x140E))          -- the race-car index
//                 the request builder packed (BrnRouteRequestManager.cpp)
//   0x827956D0    if (car->meCarState (+0x14C8) not in {IN_RANGE, OUT_OF_RANGE}) continue
//   0x8279570C    car->UpdateRoute(response->GetRoute(), GetAISectionsData())   @0x8276F2C8
//   0x82795710    if (car->miOpponentIndex (+0x153A) != -1 && !car->mbIsPlayer (+0x1549)
//   0x8279573C        && car->mbIsInGameMode (+0x154B))
//   0x8279575C      mRaceBalancingManager.UpdateOpponentRoute(car, GetAISectionsData())
//                                        (add r3, r29, 0x3D9D0; the accessor is CALLED AGAIN)
//   0x8279577C  driver = GetAIDriver(mePlayerActiveRaceCarIndex)  (+0x4E9F8)
//   0x82795780  if (driver->mpCar (+0x1CE0) != NULL)             -- no mbIsActive test here
//   0x8279579C    car = GetAICar(mePlayerGlobalRaceCarIndex)          (+0x4E9FC, re-read here)
//   0x827957A0    if (car->mRoute.meStatus (+0x1408) != UNINITIALISED && miNodeCount (+0x1400) > 0)
//   0x827957E0      aiOut->GetGameEventQueue()->AddEvent(<1 uninitialised stack byte>, 117, 1)
//                                                                    == E_EVENT_PLAYER_ROUTE_UPDATED
//
void AIModule::UpdateCarRoutes(AIModuleIO::OutputBuffer* lpOutputBuffer,
                               const RouteMapModuleIO::OutputBuffer* lpRouteOutputBuffer)
{
    CGS_ASSERT_AT(lpRouteOutputBuffer != 0, "lpRouteOutputBuffer != NULL", CGS_ARTIST_FILE, 1503);   // :1503

    const RouteMapModuleIO::RouteResponseQueue* lpRouteResponseQueue =
        lpRouteOutputBuffer->GetRouteResponseQueue();
    CGS_ASSERT_AT(lpRouteResponseQueue != 0, "lpRouteResponseQueue != NULL", CGS_ARTIST_FILE, 1507);   // :1507

    const s32 liResponseCount = lpRouteResponseQueue->GetLength();
    for (s32 liResponse = 0; liResponse < liResponseCount; ++liResponse)
    {
        const RouteMapModuleIO::RouteResponse* lpRouteResponse =
            &lpRouteResponseQueue->GetEvent(liResponse);
        CGS_ASSERT_AT(lpRouteResponse != 0, "lpRouteResponse != NULL", CGS_ARTIST_FILE, 1517);   // :1517

        if (lpRouteResponse->GetOwnerId() != static_cast<u16>(RouteMapModuleIO::E_OWNER_AI))
        {
            continue;
        }

        AICar* lpAICar = GetAICar(static_cast<EGlobalRaceCarIndex>(lpRouteResponse->GetEventId()));

        if (!lpAICar->IsActive())
        {

            continue;
        }

        lpAICar->UpdateRoute(lpRouteResponse->GetRoute(), GetAISectionsData());           // 0x827956FC/0x8279570C



        if (lpAICar->IsOpponent() && lpAICar->mbIsInGameMode)   // 0x82795710..0x82795744: IsOpponent's bool, then the game-mode byte
        {
            mRaceBalancingManager.UpdateOpponentRoute(lpAICar, GetAISectionsData());       // 0x82795748..0x8279575C
        }
    }

    // ---- the player's own route -> E_EVENT_PLAYER_ROUTE_UPDATED (0x8279576C..0x827957E0) ----
    // Both results are dereferenced with no null test, as on the console (0x82795780 `lwz
    // 0x1CE0(r3)`, 0x827957A0 `lwz 0x1408(r3)`). The host-only [GUARD]s that stood here are removed
    // (crash parity FX-NANPOL, 2026-09-24; review A on dce59f43): this runs only inside
    // AIModule::Update's mbPlayerDataSet gate (row 26), where mePlayerActiveRaceCarIndex is the
    // slot RaceCarEntityModule::WriteUpdatedAIData published (it returns on -1 and asserts >= 0;
    // AttachActiveRaceCar asserts every slot < 8), so GetAIDriver never bails; and
    // mePlayerGlobalRaceCarIndex is always a car slot (see RaceBalancingManager::Update).
    AIDriver* lpPlayerDriver = GetAIDriver(mePlayerActiveRaceCarIndex);                      // 0x8279577C
    if (lpPlayerDriver->GetCar() != 0)                                                       // 0x82795780 lwz 0x1CE0
    {
        const AICar* lpPlayerAICar = GetAICar(mePlayerGlobalRaceCarIndex);   // 0x8279579C
        if (lpPlayerAICar->HasValidRoute())                                                   // 0x827957A0..0x827957B8
        {
            // DWARF :1537 `PlayerRouteUpdatedEvent lPlayerRouteUpdated` (empty: the console posts
            // one unwritten stack byte, 0x827957D4..0x827957E0); no test of lpOutputBuffer.
            BrnGameState::GameStateModuleIO::PlayerRouteUpdatedEvent lPlayerRouteUpdated;
            lpOutputBuffer->GetGameEventQueue()->AddGameEvent(lPlayerRouteUpdated);
        }
    }
}

// =================================================================================================
// HandleGameActions @0x82791FD0   (DWARF BrnAIModule.cpp:1552)
//
// int __fastcall (r3 = this, r4 = lpInputBuffer, r5 = lpOutputBuffer, r6 = lpRouteInputBuffer).
// r5 IS NEVER READ by the console body -- it is carried for the prototype (the caller passes the
// AI output buffer at asm 0x8279B6FC). r6 is the transient RouteMapModuleIO "Route" input buffer
// that only action 50 touches; the caller brackets this call with LockBuffersForIO /
// UnlockBuffersForIO on it (asm 0x8279B6F0 / 0x8279B70C).
//
// Register map: r30 = this, r27 = the action pointer, r31 = lpRouteInputBuffer (reloaded from the
// stack every iteration -- asm 0x82792080), r29 = 0, r22 = 1, r14 = 3, f31 = 0.0f,
// r28 = 0x4E9FC (&mePlayerGlobalRaceCarIndex), r23 = 0x4EBDC (&mBuzzBy),
// r26 = 0x4EBE1 (&mBuzzBy.mbIsInJunkyard), r25 = 0x4ED08 (&mBuzzBy.miCarsAwaitingCollection),
// r19 = 0x4EB70 (&meDefaultPlayerRouteFindingStyle).
// =================================================================================================
void AIModule::HandleGameActions(const AIModuleIO::InputBuffer* lpInputBuffer,
                                 AIModuleIO::OutputBuffer* lpOutputBuffer,
                                 RouteMapModuleIO::InputBuffer* lpRouteInputBuffer)
{
    using namespace BrnGameState::GameStateModuleIO;

    (void)lpOutputBuffer;   // carried for the prototype; the console body never reads r5.

    // DWARF :1556 / :1559 / :1560 / :1561.
    const AIModuleIO::InputBuffer::GameActionQueue* const lpGameActionQueue = lpInputBuffer->GetGameActionQueue();
    const CgsModule::Event* lpAction;
    s32 liActionSize;
    s32 liActionType = lpGameActionQueue->GetFirstEvent(&lpAction, &liActionSize);

    while (lpAction != NULL)                                                                 // PS3 :1563
    {
        switch (liActionType)                                                                // :1565, 0x82792084
        {
            case E_ACTION_RACE_CAR_REACHED_FINISH:                                           // 114, 0x8279229C
                OnRaceCarReachedFinish(static_cast<const RaceCarReachedFinishAction*>(lpAction));
                break;

            case E_ACTION_RACE_CAR_REACHED_CHECKPOINT:                                       // 113, 0x827922AC
                OnRaceCarReachedCheckpoint(static_cast<const RaceCarReachedCheckpointAction*>(lpAction));
                break;

            // A donut start swallows the intro-stop entirely; a full rolling start jumps straight to
            // racing; otherwise the cars roll off the line.
            case E_ACTION_STOP_MODE_INTRO:                                                   // 30, 0x827922BC
                if (!mbDonutStart)                                                           // :1583
                {
                    if (mbFullRollingStart)                                                  // :1585
                    {
                        OnModeStartRacing(true);
                    }
                    else
                    {
                        OnRollingStart();                                                    // :1591
                    }
                }
                break;

            case E_ACTION_FINISHED_MODE_NOTIFY:                                              // 35, 0x827922FC
                OnModeFinished(static_cast<const FinishedModeNotifyAction*>(lpAction));      // :1600
                break;

            case E_ACTION_PREPARE_FOR_MODE:                                                  // 23, 0x8279230C
                OnModeStart(static_cast<const PrepareForModeAction*>(lpAction)->GetGameModeParams());   // :1606
                break;

            case E_ACTION_START_PLAYING_MODE:                                                // 34, 0x8279231C
                OnModeStartRacing(false);                                                    // :1612
                break;

            // An online round that is not the last one does not restore the module's driving-input / online flags.
            case E_ACTION_STOP_MODE:                                                         // 39, 0x8279232C
            {
                const StopModeAction* lpStopModeAction = static_cast<const StopModeAction*>(lpAction);   // DWARF :1619
                OnModeEnd(!lpStopModeAction->IsNextRoundAvailable());                        // :1621
                break;
            }

            case E_ACTION_UPDATE_ROAD_RAGE_MADNESS:                                          // 131, 0x8279237C
            {
                const UpdateRoadRageMadnessAction* lpUpdateRoadRageMadnessAction =
                    static_cast<const UpdateRoadRageMadnessAction*>(lpAction);               // DWARF :1627
                AIDriver* lpDriver = GetAIDriver(lpUpdateRoadRageMadnessAction->mActiveRaceCarID);   // DWARF :1629

                if (lpDriver->IsActive())                                                    // :1631, no null test (0x82792388)
                {
                    AICar* lpCar = lpDriver->GetCar();                                       // DWARF :1633
                    lpCar->SetRoadRageMadness(lpUpdateRoadRageMadnessAction->mRoadRageMadnesss);   // :1634
                }
                break;
            }

            // Forward somebody else's route question into the route input buffer. The record's own owner and event
            // ids are carried through, unlike every AI-side builder, which stamps E_OWNER_AI.
            case E_ACTION_REQUEST_ROUTE_INFO:                                                // 50, 0x827923A4
            {
                CGS_ASSERT_AT(lpRouteInputBuffer != NULL, "lpRouteInputBuffer", CGS_ARTIST_FILE, 1644);
                const RequestRouteInfoAction* lpRouteRequest = static_cast<const RequestRouteInfoAction*>(lpAction);
                RouteMapModuleIO::RaceRouteRequest lRouteRequest;
                CGS_ASSERT_AT(lpRouteRequest != NULL, "lpRouteRequest", CGS_ARTIST_FILE, 1649);

                lRouteRequest.Construct(static_cast<u16>(lpRouteRequest->meRequestOwner), lpRouteRequest->mu16EventID,   // :1654
                                        lpRouteRequest->maPositions[0], lpRouteRequest->maPositions[1],
                                        lpRouteRequest->maSectionIndices[0], lpRouteRequest->maSectionIndices[1]);
                lpRouteInputBuffer->GetRaceRouteRequestQueue()->AddEventSafe(lRouteRequest);   // :1656
                break;
            }

            case E_ACTION_ON_PLAYER_TAKEDOWN:                                                // 14, 0x82792448
                OnPlayerTakedown(static_cast<const OnPlayerTakedownAction*>(lpAction));      // :1662
                break;

            // The player car stops dead and one more car is queued for BuzzBy collection.
            case E_ACTION_SHUTDOWN:                                                          // 120, 0x82792458
                GetPlayerCar()->SetBehaviour(E_AI_BEHAVIOUR_STOP);
                mBuzzBy.AddCarAwaitingCollection();                                          // :1672
                break;

            case E_ACTION_AWARD_SEQUENCE_START:                                              // 122, 0x82792488
                GetPlayerCar()->SetBehaviour(E_AI_BEHAVIOUR_STOP);
                break;

            case E_ACTION_AWARD_SEQUENCE_END:                                                // 123, 0x827924A8
                GetPlayerCar()->SetBehaviour(E_AI_BEHAVIOUR_CRUISING);
                break;

            case E_ACTION_DRIVE_THRU_JUNK_YARD_ON_GAME_START:                                // 106, 0x827924C8
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)                        // :1693
                {
                    *CgsDev::Log::gpDebugPrint << "<AI> Is in startup junkyard\n";
                }
                GetPlayerCar()->SetIsInJunkyard(true);
                mBuzzBy.ClearCarsAwaitingCollection();                                       // :1698
                mBuzzBy.SetInJunkyard(true);
                break;

            case E_ACTION_DRIVE_THRU_JUNK_YARD:                                              // 99, 0x82792504
            {
                const DriveThruJunkYardAction* lpJunkYardDriveThruAction =
                    static_cast<const DriveThruJunkYardAction*>(lpAction);                   // DWARF :1705

                if (lpJunkYardDriveThruAction->mbIsInJunkYard)                               // :1707
                {
                    mBuzzBy.SetInJunkyard(true);
                }
                else
                {
                    mBuzzBy.SetInJunkyard(false);
                }

                GetPlayerCar()->SetIsInJunkyard(lpJunkYardDriveThruAction->mbIsInJunkYard);  // :1716
                mBuzzBy.ClearCarsAwaitingCollection();                                       // :1717
                break;
            }

            // Only the drive-thru posts of this action reach the AI. When the drive-thru hands the car to the AI
            // module the car runs the DRIVE_THRU behaviour on a straight-line route; when it hands it back the car
            // returns to CRUISING and, if a mode is running, gets the player's default route style.
            case E_ACTION_SET_PLAYER_CAR_DRIVER:                                             // 7, 0x82792538
            {
                const SetPlayerCarDriverAction* lpPlayerCarDriverAction =
                    static_cast<const SetPlayerCarDriverAction*>(lpAction);                  // DWARF :1723

                if (lpPlayerCarDriverAction->mbIsDriveThru)                                  // :1725
                {
                    AICar* lpPlayerCar = GetPlayerCar();                                     // DWARF :1727
                    CGS_ASSERT_AT(lpPlayerCar != NULL, "lpPlayerCar", CGS_ARTIST_FILE, 1731);

                    if (lpPlayerCarDriverAction->meCarControl == BrnWorld::E_CAR_CONTROL_AI_MODULE)   // :1732
                    {
                        lpPlayerCar->SetBehaviour(E_AI_BEHAVIOUR_DRIVE_THRU);
                        lpPlayerCar->InvalidateRoute();                                      // :1737
                        lpPlayerCar->SetRouteFindingStyle(E_ROUTE_FINDING_ALWAYS_STRAIGHT);
                    }
                    else
                    {
                        lpPlayerCar->SetBehaviour(E_AI_BEHAVIOUR_CRUISING);

                        if (mbIsInGameMode)                                                  // :1744
                        {
                            lpPlayerCar->InvalidateRoute();                                  // :1747
                            lpPlayerCar->SetRouteFindingStyle(meDefaultPlayerRouteFindingStyle);   // :1748
                        }
                    }
                }
                break;
            }
        }

        liActionType = lpGameActionQueue->GetNextEvent(lpAction, &lpAction, &liActionSize);  // :1762
    }
}

// =================================================================================================
// HandleManagementEvents @0x82798620   (DWARF BrnAIModule.cpp:1774)
//
// int __fastcall (r3 = this, r4 = lpInputBuffer). Three non-gating null asserts, then the whole
// body is one GetFirstEvent/GetNextEvent walk over the RaceCarAIInterface's management queue with
// a dense 8-way switch on the event id.
//
// Register map: r28 = this, r27 = the event pointer, r29 = the event id, r24 = the baked source
// path, r26 = 0, r23 = 1, r21 = 0x4EBE2 (== &mBuzzBy.mbResetBuzzTimers), r30 = 0x4EB74
// (== &meDefaultAIRouteFindingStyle), r18..r14 = the hoisted assert strings.
// =================================================================================================
void AIModule::HandleManagementEvents(const AIModuleIO::InputBuffer* lpInputBuffer)
{
    CGS_ASSERT_AT(lpInputBuffer != NULL, "lpInputBuffer != NULL", CGS_ARTIST_FILE, 1784);

    const AIModuleIO::RaceCarAIInterface* lpCarInterface = lpInputBuffer->GetRaceCarAIInterface();   // DWARF :1776
    CGS_ASSERT_AT(lpCarInterface != NULL, "lpCarInterface != NULL", CGS_ARTIST_FILE, 1789);

    const CgsModule::VariableEventQueue<16384, 16>* lpManagementQueue = &lpCarInterface->mManagementQueue;   // DWARF :1777
    CGS_ASSERT_AT(lpManagementQueue != NULL, "lpManagementQueue != NULL", CGS_ARTIST_FILE, 1793);

    const CgsModule::Event* lpBaseEvent;                                                     // DWARF :1778
    s32 liEventSize;                                                                         // DWARF :1779
    AIModuleIO::EEvent leEventType =
        static_cast<AIModuleIO::EEvent>(lpManagementQueue->GetFirstEvent(&lpBaseEvent, &liEventSize));   // DWARF :1780

    while (lpBaseEvent != NULL)                                                              // PS3 :1796
    {
        switch (leEventType)                                                                 // :1798
        {
            // The car joins the AI module's roster: reset it to the event's personality and put it out of range.
            case AIModuleIO::E_EVENT_ATTACH_AI_CONTROL:                                      // 0x82798810
            {
                const AIModuleIO::AttachAIControlEvent* lpEvent =
                    static_cast<const AIModuleIO::AttachAIControlEvent*>(lpBaseEvent);       // DWARF :1802
                const EGlobalRaceCarIndex leGlobalRaceCarIndex = lpEvent->meGlobalRaceCarIndex;   // DWARF :1804
                CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
                              "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 1807);
                CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
                              "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 1808);

                AICar* lpCar = GetAICar(leGlobalRaceCarIndex);                               // DWARF :1808
                CGS_ASSERT_AT(!lpCar->IsActive(), "!lpCar->IsActive()", CGS_ARTIST_FILE, 1812);

                lpCar->Reset(static_cast<EPersonalityType>(lpEvent->mePersonalityType), lpEvent->mbKeepResetSection);   // :1813
                lpCar->SetState(E_AI_CAR_STATE_OUT_OF_RANGE);
                lpCar->SetCarAssetAttribKey(lpEvent->mCarAssetAttribKey);
                mBuzzBy.RequestResetBuzzTimers();
                break;
            }

            // Bind an out-of-range car to a free driver slot; AIDriver::SetAICar drops the car into range.
            case AIModuleIO::E_EVENT_ACTIVATE_RACE_CAR:                                      // 0x827988C8
            {
                const AIModuleIO::ActivateRaceCarEvent* lpEvent =
                    static_cast<const AIModuleIO::ActivateRaceCarEvent*>(lpBaseEvent);       // DWARF :1826
                const EGlobalRaceCarIndex leGlobalRaceCarIndex = lpEvent->meGlobalRaceCarIndex;   // DWARF :1828
                CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
                              "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 1831);
                CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
                              "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 1832);
                const EActiveRaceCarIndex leDriverActiveRaceCarIndex = lpEvent->meActiveRaceCarIndex;   // DWARF :1831
                CGS_ASSERT_AT(leDriverActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                              "leDriverActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 1834);
                CGS_ASSERT_AT(leDriverActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                              "leDriverActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 1835);

                AICar* lpCar = GetAICar(leGlobalRaceCarIndex);                               // DWARF :1835
                CGS_ASSERT_AT(lpCar->GetState() == E_AI_CAR_STATE_OUT_OF_RANGE,
                              "lpCar->GetState() == E_AI_CAR_STATE_OUT_OF_RANGE", CGS_ARTIST_FILE, 1838);
                AIDriver* lpDriver = GetAIDriver(leDriverActiveRaceCarIndex);                // DWARF :1838
                CGS_ASSERT_AT(!lpDriver->IsActive(), "!lpDriver->IsActive()", CGS_ARTIST_FILE, 1841);

                lpDriver->SetAICar(lpCar);                                                   // :1841
                break;
            }

            // The inverse: a car that is already out of range only logs a warning.
            case AIModuleIO::E_EVENT_DEACTIVATE_RACE_CAR:                                    // 0x827989C8
            {
                const AIModuleIO::DeactivateRaceCarEvent* lpEvent =
                    static_cast<const AIModuleIO::DeactivateRaceCarEvent*>(lpBaseEvent);     // DWARF :1847
                const EGlobalRaceCarIndex leGlobalRaceCarIndex = lpEvent->meGlobalRaceCarIndex;   // DWARF :1849
                CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
                              "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 1852);
                CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
                              "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 1853);

                AICar* lpCar = GetAICar(leGlobalRaceCarIndex);                               // DWARF :1853

                if (lpCar->GetState() == E_AI_CAR_STATE_OUT_OF_RANGE)                        // :1854
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)                    // :1856
                    {
                        *CgsDev::Log::gpDebugPrint << "WARNING: AI car " << static_cast<s32>(leGlobalRaceCarIndex)
                                                   << " deactivated when already out of range.\n";
                    }
                }
                else
                {
                    CGS_ASSERT_STREAM_AT(lpCar->GetState() == E_AI_CAR_STATE_IN_RANGE,       // :1860
                                         "AI car in unknown state " << static_cast<s32>(lpCar->GetState()) << "\n",
                                         CGS_ARTIST_FILE, 1862);

                    AIDriver* lpDriver = lpCar->GetDriver();                                 // DWARF :1862
                    CGS_ASSERT_AT(lpDriver != NULL, "lpDriver", CGS_ARTIST_FILE, 1865);
                    CGS_ASSERT_AT(lpDriver->IsActive(), "lpDriver->IsActive()", CGS_ARTIST_FILE, 1866);
                    CGS_ASSERT_AT(lpDriver->GetGlobalRaceCarIndex() == leGlobalRaceCarIndex,
                                  "lpDriver->GetGlobalRaceCarIndex() == leGlobalRaceCarIndex", CGS_ARTIST_FILE, 1867);

                    lpDriver->Deactiveate(lpEvent->mbIsInAMode);
                }
                break;
            }

            // The car leaves the mode and goes back to free-roam cruising.
            case AIModuleIO::E_EVENT_REMOVE_CAR_FROM_MODE:                                   // 0x82798B70
            {
                const AIModuleIO::RemoveCarFromCurrentModeEvent* lpEvent =
                    static_cast<const AIModuleIO::RemoveCarFromCurrentModeEvent*>(lpBaseEvent);   // DWARF :1874
                GetAICar(lpEvent->meGlobalRaceCarIndex)->OnModeEnd();                        // :1875
                break;
            }

            case AIModuleIO::E_EVENT_DETACH_AI_CONTROL:                                      // 0x82798BD0
            {
                const AIModuleIO::DetachAIControlEvent* lpEvent =
                    static_cast<const AIModuleIO::DetachAIControlEvent*>(lpBaseEvent);       // DWARF :1881
                const EGlobalRaceCarIndex leGlobalRaceCarIndex = lpEvent->meGlobalRaceCarIndex;   // DWARF :1883
                CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
                              "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 1886);
                CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
                              "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 1887);

                AICar* lpCar = GetAICar(leGlobalRaceCarIndex);                               // DWARF :1887
                CGS_ASSERT_AT(lpCar->GetState() == E_AI_CAR_STATE_OUT_OF_RANGE,
                              "lpCar->GetState() == E_AI_CAR_STATE_OUT_OF_RANGE", CGS_ARTIST_FILE, 1890);

                lpCar->SetState(E_AI_CAR_STATE_INACTIVE);
                mBuzzBy.RequestResetBuzzTimers();
                break;
            }

            // The player took the wheel back or handed it over: only while the player's own driver slot is active.
            case AIModuleIO::E_EVENT_PLAYER_TAKEN_OVER:                                      // 0x82798C58
            {
                const AIModuleIO::PlayerControlChangedEvent* lpEvent =
                    static_cast<const AIModuleIO::PlayerControlChangedEvent*>(lpBaseEvent);  // DWARF :1899

                if (GetPlayerDriver()->IsActive())                                           // :1902
                {
                    GetPlayerDriver()->ResetRacingLine();
                    GetPlayerCar()->SetCurrentlyDrivenByPlayer(lpEvent->mbPlayerIsInControl);   // :1905
                }
                break;
            }

            // The per-frame position and heading refresh for a car the AI is simulating out of range.
            case AIModuleIO::E_EVENT_SET_UP_OUT_OF_RANGE_RACE_CAR:                           // 0x82798CC0
            {
                const AIModuleIO::SetUpOutOfRangeRaceCarEvent* lpEvent =
                    static_cast<const AIModuleIO::SetUpOutOfRangeRaceCarEvent*>(lpBaseEvent);   // DWARF :1912
                CGS_ASSERT_AT(lpEvent->meGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0 && lpEvent->meGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
                              "lpEvent->meGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0 && lpEvent->meGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT",
                              CGS_ARTIST_FILE, 1917);

                AICar* lpCar = GetAICar(lpEvent->meGlobalRaceCarIndex);                      // DWARF :1918
                CGS_ASSERT_AT(lpCar->GetState() == E_AI_CAR_STATE_OUT_OF_RANGE,
                              "lpCar->GetState() == E_AI_CAR_STATE_OUT_OF_RANGE", CGS_ARTIST_FILE, 1921);
                CGS_ASSERT_AT(rw::math::vpu::IsValid(lpEvent->mPosition), "Invalid car position being passed", CGS_ARTIST_FILE, 1925);

                lpCar->UpdateOutOfRangeData(lpEvent->mPosition, lpEvent->mAt, lpEvent->muSection, lpEvent->muNumberOfMedalsToUnlock);   // :1925
                mBuzzBy.RequestResetBuzzTimers();
                break;
            }

            case AIModuleIO::E_EVENT_ADD_CAR_TO_MODE:                                        // 0x82798DCC
            {
                const AIModuleIO::AddCarToCurrentModeEvent* lpEvent =
                    static_cast<const AIModuleIO::AddCarToCurrentModeEvent*>(lpBaseEvent);   // DWARF :1935
                AICar* lpAICar = GetAICar(lpEvent->meGlobalRaceCarIndex);                    // DWARF :1936
                // DWARF :1937, deviating from the route is only permitted in a race.
                bool lbDeviateFromRoute = false;
                if (lpEvent->mbDeviateFromRoute && meDefaultAIRouteFindingStyle == E_ROUTE_FINDING_RACE)   // :1941
                {
                    lbDeviateFromRoute = true;
                }
                ERouteFindingStyle leRouteFindingStyle;                                      // DWARF :1938

                if (lpAICar->IsPlayerCar())                                                  // :1947
                {
                    leRouteFindingStyle = meDefaultPlayerRouteFindingStyle;
                }
                else
                {
                    leRouteFindingStyle = meDefaultAIRouteFindingStyle;
                }

                lpAICar->OnModeStart(meSpeedSelectionMethod, lpEvent->miOpponentIndex, leRouteFindingStyle, lbDeviateFromRoute,
                                     false, lpEvent->muDestinationAISection, lpEvent->mfProgressionRankAsRatio);   // :1963

                if (mbFullRollingStart)                                                      // :1966
                {
                    lpAICar->OnRollingStart();                                               // :1968
                }

                if (mbDonutStart)                                                            // :1972
                {
                    lpAICar->SetBehaviour(E_AI_BEHAVIOUR_DONUT);
                }
                break;
            }

            default:
                CGS_FAIL_STREAM_AT("Unknown RaceCar->AI management event: " << leEventType, CGS_ARTIST_FILE, 1983);
                break;
        }

        leEventType = static_cast<AIModuleIO::EEvent>(lpManagementQueue->GetNextEvent(lpBaseEvent, &lpBaseEvent, &liEventSize));   // :1987
    }
}

}

#undef CGS_ARTIST_FILE
