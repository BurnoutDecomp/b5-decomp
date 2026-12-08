#include "GameSource/World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO_OutputBuffer.h"
#include "GameSource/Physics/BrnPhysicsModuleIO.h"                    // PhysicsModuleIO::OutputBuffer::GetContactSpyInterface (BridgePhysicsToOutput leg 2)
#include "GameSource/World/BrnWorldModule.h"   // WorldModule (the bridges are its members)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"   // BrnGui::GuiTrafficCarInfoEvent / GuiRemovedTrafficEvent

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                    // CGS_ASSERT
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // CgsDev::PerfMonCpu::StartMonitor / StopMonitor
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"      // CgsModule::VariableEventQueue<N,16>
#include "GameShared/GameClasses/Development/Log/CgsLog.h"            // gpDebugPrint (PROPS-BOOT one-shot)
#include "GameSource/GameState/BrnGameEvents.h"                       // E_EVENT_RECORD_PROP_HIT (111)

#include <stdlib.h>                                                   // getenv ([DIAG] BRN_PROP_DIAG)
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/Bridges/WorldBridgeEntityModulesToOutput.cpp"

// WorldModule entity-modules -> update-output bridges, reconstructed store-for-store from
// BURNOUT_X360_ARTIST.XEX.
//
// The null tripwires are NON-gating (the X360 falls through after firing the assert). The
// X360-baked d:\p4 file/line pairs are intentionally not reproduced -- CGS_ASSERT stamps
// __FILE__/__LINE__; the X360 source line is noted in a trailing comment. Every function
// tail-forwards the last call's result, but these bridges are logically void (the returned
// register is an artifact of the tail branch).
//
// Resource-request appends (Prepare phase): the world side handle
// (UpdateOutputBuffer::GetResourceRequestResourceInterface -> RequestInterface<4096>) exposes
// its embedded VariableEventQueue<4096,16> as mRequestQueue. The race-car / prop module output
// buffers hand back their own resource-request interface as an opaque, still-un-homed byte span
// (RaceCarEntityModuleIO::ResourceRequestInterface == 8208 B, PropEntityIO ResourceRequest ==
// RequestInterface<1024>); both are layout-compatible with their embedded VariableEventQueue at
// offset 0 (the interface IS its queue), so the source is bound via a reference-cast -- matching
// the X360, which passes the interface pointer straight into
// VariableEventQueue<4096,16>::Append<SRC,16>.

// @ 0x827AD950
void WorldModule::BridgeRaceCarResourceRequestsToOutput_Prepare(
    BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_Prepare* lpRaceCarOutputBuffer_Prepare)
{
    CGS_ASSERT_AT(lpWorldOutput != 0, "lpWorldOutput != NULL", CGS_ARTIST_FILE, 169);                                   // :169
    CGS_ASSERT_AT(lpRaceCarOutputBuffer_Prepare != 0, "lpRaceCarOutputBuffer_Prepare != NULL", CGS_ARTIST_FILE, 170);   // :170

    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_Prepare::ResourceRequestInterface* lpSourceInterface = lpRaceCarOutputBuffer_Prepare->GetResourceRequestInterface();

    lpWorldOutput->GetResourceRequestResourceInterface()->mRequestQueue.Append<8192, 16>(
        lpSourceInterface->mRequestQueue);
}

// BridgeRaceCarResourceRequestsToOutput (asserts at). The PostPhysics race-car
// output hands back its resource-request interface (the read-locked const accessor), whose
// embedded VariableEventQueue<8192,16> is appended into the world's
// VariableEventQueue<4096,16>, bracketed by the world module's race-car bridge CPU monitor
// (WorldModule+6167720 == mGlobalCpuMonitors.miUT_RaceCar_Bridge, +0x90 into the block).
void WorldModule::BridgeRaceCarResourceRequestsToOutput(
    BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpRaceCarOutputBuffer_PostPhysics)
{
    CGS_ASSERT_AT(lpWorldOutput != 0, "lpWorldOutput != NULL", CGS_ARTIST_FILE, 148);
    CGS_ASSERT_AT(lpRaceCarOutputBuffer_PostPhysics != 0, "lpRaceCarOutputBuffer_PostPhysics != NULL", CGS_ARTIST_FILE, 149);

    // DWARF lists no local here (its two locals are the parameters): the monitor index is read straight off the member
    // (ARTIST 0x827AD914 `addi r31,r31,0x1ca8` is this + 0x5E1CA8, miUT_RaceCar_Bridge itself, read with `lwz r3,0(r31)`).
    CgsDev::PerfMonCpu::StartMonitor(mGlobalCpuMonitors.miUT_RaceCar_Bridge);

    lpWorldOutput->GetResourceRequestResourceInterface()->mRequestQueue.Append(
        lpRaceCarOutputBuffer_PostPhysics->GetResourceRequestInterface()->mRequestQueue);

    CgsDev::PerfMonCpu::StopMonitor(mGlobalCpuMonitors.miUT_RaceCar_Bridge);
}

// @ 0x827AF1D0
void WorldModule::BridgePropResourceRequestsToOutput_Prepare(
    BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
    const BrnWorld::PropEntityIO::OutputBuffer_Prepare* lpPropOutputBuffer_Prepare)
{
    CGS_ASSERT_AT(lpWorldOutput != 0, "lpWorldOutput != NULL", CGS_ARTIST_FILE, 247);                                 // :247
    CGS_ASSERT_AT(lpPropOutputBuffer_Prepare != 0, "lpPropOutputBuffer_Prepare != NULL", CGS_ARTIST_FILE, 248);       // :248

    const BrnWorld::PropEntityIO::OutputBuffer_Prepare::ResourceRequestInterfaceStorage* lpSourceInterface = lpPropOutputBuffer_Prepare->GetResourceRequestInterface();

    lpWorldOutput->GetResourceRequestResourceInterface()->mRequestQueue.Append<1024, 16>(
        lpSourceInterface->mRequestQueue);
}

// @ 0x827AEDE0
void WorldModule::BridgeEntityModulesToOutput_PrePhysics(
    BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpRaceCarOutput_PrePhysics,
    const BrnTraffic::BrnTrafficIO::OutputBuffer_PrePhysics* lpTrafficOutput_PrePhysics,
    const BrnWorld::TriggerEntityModuleIO::OutputBuffer_PrePhysics* lpTriggerOutput_PrePhysics)
{
    CGS_ASSERT_AT(lpOutputBuffer != 0, "lpOutputBuffer", CGS_ARTIST_FILE, 42);                          // :42
    CGS_ASSERT_AT(lpRaceCarOutput_PrePhysics != 0, "lpRaceCarOutput_PrePhysics", CGS_ARTIST_FILE, 43);  // :43
    CGS_ASSERT_AT(lpTriggerOutput_PrePhysics != 0, "lpTriggerOutput_PrePhysics", CGS_ARTIST_FILE, 44);  // :44

    BridgeRaceCarEntityInfoToOutput_PrePhysics(lpOutputBuffer, lpRaceCarOutput_PrePhysics);
    BridgeTrafficCarEntityInfoToOutput_PrePhysics(lpOutputBuffer, lpTrafficOutput_PrePhysics);

    lpOutputBuffer->SetTriggerEntityOutputInterface(lpTriggerOutput_PrePhysics->GetOutputInterface());
}

// ----------------------------------------------------------------------------
// BridgePropToOutput_PreScene  @ 0x827AF258   (47 instructions)
//
// ⭐ WHY IT MATTERS: this is the PRE-SCENE half of the prop module's resource pipe (its
// Prepare-phase twin is BridgePropResourceRequestsToOutput_Prepare, above).
// PropEntityModule::PreSceneUpdate -> UpdateStreaming is where the prop streamer raises its
// GetPropInstances / prop-graphics requests, into the PRE-SCENE output buffer. This bridge
// carries them on to UpdateOutputBuffer, so LoadingScriptedState::UpdateWorldModule /
// BridgeWorldToResource hand them to the GameData module. Without it those requests are thrown
// away when the buffer is recycled and no prop bundle is ever loaded.
//
// The console body, statement for statement (asserts at the X360's own
// ../World/Bridges/WorldBridgeEntityModulesToOutput.cpp:268/269, local at :273):
//     assert lpWorldOutput != NULL                                              (:268)
//     assert lpPropOutputBuffer_PreScene != NULL                                (:269)
//     v5 = PropEntityIO::OutputBuffer_PreScene::GetResourceRequestInterface() const
//                                                     (0x827A1A18, read-lock, src+4)
//     VariableEventQueue<4096,16>::Append<1024,16>(
//         UpdateOutputBuffer::GetResourceRequestResourceInterface(out), v5 )
//     GuiOverheadSignInfoEvent lGuiInfo;                                        (:273)
//     lGuiInfo.<array>.Construct()                    ; `li r11,0 ; stw r11, sp+0x450`
//     Array<BrnGui::OverheadSignScore,32>::AppendArray<32>(
//         &lGuiInfo, PropEntityIO::OutputBuffer_PreScene::GetVisibleOverheadSignArray() const )
//     VariableEventQueue<32768,16>::AddEvent(
//         UpdateOutputBuffer::GetGuiEventQueue(out), &lGuiInfo, 210, 1040 )
// (1040 == sizeof(Array<OverheadSignScore,32>) rounded to the type's 16-byte alignment:
//  32 * 0x20 elements + the trailing count word; the `stw 0` at sp+0x400 IS that count word,
//  which is what identifies the event's payload as the bare array.)
//
// The tail forwards AddEvent's result in r3 as a register artifact; the logical return type
// is void (DWARF unity :9723).
//
// Both output legs are required. In particular, an empty sign list still publishes
// a constructed event so the GUI never retains its pre-Construct array sentinel.
// ----------------------------------------------------------------------------
void WorldModule::BridgePropToOutput_PreScene(
    BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
    const BrnWorld::PropEntityIO::OutputBuffer_PreScene* lpPropOutputBuffer_PreScene)
{
    CGS_ASSERT_AT(lpWorldOutput != 0, "lpWorldOutput != NULL", CGS_ARTIST_FILE, 268);                            // :268
    CGS_ASSERT_AT(lpPropOutputBuffer_PreScene != 0, "lpPropOutputBuffer_PreScene != NULL", CGS_ARTIST_FILE, 269);       // :269

    // DWARF's one local is lGuiInfo (:273); the prop module's resource requests append straight from its getter (the
    // call list names UpdateOutputBuffer's getter first, then the prop buffer's).
    lpWorldOutput->GetResourceRequestResourceInterface()->mRequestQueue.Append<1024, 16>(
        lpPropOutputBuffer_PreScene->GetResourceRequestInterface()->mRequestQueue);

    // ARTIST827AF2D8..308: publish a constructed array even when no sign is visible.
    BrnGui::GuiOverheadSignInfoEvent lGuiInfo;
    lGuiInfo.mVisibleOverheadSignArray.Construct();
    lGuiInfo.mVisibleOverheadSignArray.AppendArray(*lpPropOutputBuffer_PreScene->GetVisibleOverheadSignArray());
    lpWorldOutput->GetGuiEventQueue()->AddEvent(
        // ARTIST 0x827AF2F4..0x827AF308 (`addi r4,r1,0x50 ; li r5,210 ; li r6,0x410`) hands the queue the address of the
        // local event record: the queue stores a record as bytes, so the event reaches AddEvent as a CgsModule::Event
        // pointer (DWARF: BrnWorldIO::UpdateOutputBuffer::GetGuiEventQueue, a VariableEventQueue<32768,16>).
        reinterpret_cast<const CgsModule::Event*>(&lGuiInfo),
        lGuiInfo.GetEventType(), static_cast<s32>(sizeof(lGuiInfo)));
}

// ----------------------------------------------------------------------------
// BridgeEntityModulesToOutput_PostPhysics  @ 0x827AEEB0   (200 instructions)
//
// ⭐⭐ THE EXPORT HOLE IS CLOSED (2026-08-20, gateui wave, owner `wire`). Every earlier
// revision of this banner said "@0x827AEEB0 is one of the holes in the JSON export set", and
// the leg placement below was therefore GUESSED. It has now been dumped in full (pseudocode
// + all 200 instructions) from a private BURNOUT_X360_ARTIST.XEX.i64 copy. The console body,
// in ITS OWN ORDER, is:
//
//    :74/:75/:76/:77   the four null tripwires (world out / traffic / race car / prop)
//     1  BridgeRaceCarResourceRequestsToOutput(a1, out, raceCarOut)          @0x827AEF78
//     2  Append<4096,16>( out->GetResourceRequestResourceInterface(),
//                         worldEntityOut->GetResourceRequestInterface() )     @0x827AEF94
//     3  [PerfMon a1+6167724]  Append<4096,16>( out->…RequestResourceInterface(),
//                         trafficOut->GetResourceRequestInterface() )         @0x827AEFC0
//     4  Append<32768,16>( out->sub_827A4E08(), trafficOut->…G() )            @0x827AEFE4
//     5  BridgeRaceCarEntityInfoToOutput_PostPhysics(a1, out, raceCarOut)     @0x827AEFF4
//     6  [PerfMon] Append<1536,16>( out->GetGameEventQueue(),
//                         trafficOut->GetGameEventQueue() )                   @0x827AF018
//     7  out->AppendTrafficTypeResponseQueue( trafficOut->… )                 @0x827AF02C
//   ⭐8  out->AppendPropBecamePhysicalEventQueue( propOut->GetPropBecamePhysicalEventQueue()
//                         const /*0x827A1F58, +0x10*/ )                       @0x827AF048
//   ⭐9  out->SetPropVFXLocatorQueue( propOut->GetPropVFXLocatorQueue()
//                         const /*0x827A1E08, +0xCB2C0*/ )                    @0x827AF05C
//  ⭐10  Append<RecordPropHitEvent,50>( out->GetGameEventQueue(),
//                         propOut->GetRecordHitPropQueue() const
//                         /*0x827A1EB0, +0x160*/, 111 )                       @0x827AF07C
//                         (`li r5, 0x6F` == 111 == E_EVENT_RECORD_PROP_HIT @0x827AF078)
//  ⭐11  Append<HitOverheadSignEvent,100>( out->GetGameEventQueue(),
//                         propOut->GetHitOverheadSignQueue() const
//                         /*0x827A1D60, +0x7B0*/, 118 )                       @0x827AF09C
//                         (`li r5, 0x76` == 118 == E_EVENT_OVERHEAD_SIGN_HIT @0x827AF098)
//  ⭐12  if ( propOut->mbShouldRequestProgression /*lbzx at +0xCB61C @0x827AF0A8*/ )
//            out->GetGameEventQueue()->AddEvent(&lEvent, 112, 1)              @0x827AF0C8
//                         (112 == E_EVENT_REQUEST_PROP_PROGRESSION, DWARF
//                          GameSource/GameState/BrnGameEvents.h:122; the payload is the EMPTY
//                          struct RequestPropProgression, DWARF :442 -- `li r6,1` is its
//                          sizeof, and r4 points at an UNINITIALISED 1-byte stack slot)
//    13  [PerfMon] SetTrafficNetworkOutputInterface / SetTrafficSoundOutputInterface /
//                  SetTrafficDirectorOutputInterface                          @0x827AF0E4..
//    14  [PerfMon a1+6167720] SetDirectorVehicleInputInterface( raceCarOut->… ) @0x827AF158
//    15  SetWorldEntityStatusInterface( worldEntityOut->… )                   @0x827AF174
//    16  AppendReplayRequestInterface × 3 (race car, PROP, traffic)           @0x827AF190..
//
// The sole caller is WorldModule::Update @0x827D8218 -- which is the committed
// BrnWorldModule.cpp call site that already brackets it with
// LockBuffersForIO(lpUpdateOutputBuffer, …four source buffers), i.e. **destination
// write-locked, every source READ-locked** (CgsModuleUtils.h). That is why legs 8-12 go
// through the buffer's const accessors; the non-const twins would fire "Not locked for
// writing". (See the read-lock twin table in BrnPropEntityModuleIO.h -- those six symbols are
// real but IDA-unnamed, which is why an export-set grep previously concluded they don't exist.)
//
// Leg 10, the RecordPropHitEvent transfer, is the ONLY world-side hop on the smash-gate /
// billboard UI chain. PropEntityModule::ProcessContacts fills the
// source queue at run time (PropEntityModule_wQ2_03.cpp :: ProcessContacts, the `lbRecord`
// block) and the source queue IS Constructed (BrnPropEntityModuleIO_OutputBuffer_PostPhysics.cpp
// :: Construct -- the never-Constructed-queue trap does not apply here), as is the destination
// (BrnWorldModuleIO_UpdateOutputBuffer.cpp :: Construct, `mGameEventQueue.Construct()`).
//
// All sixteen legs are in the body below, in the console's order (ARTIST has no null guard on the
// optional-looking sources: the :74..:77 tripwires are non-gating and the body dereferences every
// buffer). The monitors are DWARF-silent plain Start / Stop calls on the world module's CPU monitor
// indices (this + 0x5E1CAC = miUT_Traffic_Bridge, this + 0x5E1CA8 = miUT_RaceCar_Bridge).
// ----------------------------------------------------------------------------
void WorldModule::BridgeEntityModulesToOutput_PostPhysics(
    BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
    const BrnTraffic::BrnTrafficIO::OutputBuffer_PostPhysics* lpTrafficOutputBuffer_PostPhysics,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpRaceCarOutputBuffer_PostPhysics,
    const BrnWorld::PropEntityIO::OutputBuffer_PostPhysics* lpPropOutputBuffer_PostPhysics,
    const BrnWorld::WorldEntityIO::OutputBuffer_PostPhysics* lpWorldOutputBuffer_PostPhysics)
{
    CGS_ASSERT_AT(lpWorldOutput != 0, "lpWorldOutput != NULL", CGS_ARTIST_FILE, 74);                                       // :74
    CGS_ASSERT_AT(lpTrafficOutputBuffer_PostPhysics != 0, "lpTrafficOutputBuffer_PostPhysics != NULL", CGS_ARTIST_FILE, 75);  // :75
    CGS_ASSERT_AT(lpRaceCarOutputBuffer_PostPhysics != 0, "lpRaceCarOutputBuffer_PostPhysics != NULL", CGS_ARTIST_FILE, 76);  // :76
    CGS_ASSERT_AT(lpPropOutputBuffer_PostPhysics != 0, "lpPropOutputBuffer_PostPhysics != NULL", CGS_ARTIST_FILE, 77);        // :77

    // Legs 1 and 2 (0x827AEF78, 0x827AEF94): the race car and world-entity resource-request flushes.
    BridgeRaceCarResourceRequestsToOutput(lpWorldOutput, lpRaceCarOutputBuffer_PostPhysics);

    lpWorldOutput->GetResourceRequestResourceInterface()->mRequestQueue.Append(
        lpWorldOutputBuffer_PostPhysics->GetResourceRequestInterface()->mRequestQueue);

    // Leg 3 (0x827AEFA4..0x827AEFC8): the traffic resource-request flush in its monitor bracket.
    CgsDev::PerfMonCpu::StartMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);   // this + 0x5E1CAC
    lpWorldOutput->GetResourceRequestResourceInterface()->mRequestQueue.Append(
        lpTrafficOutputBuffer_PostPhysics->GetResourceRequestInterface()->mRequestQueue);
    CgsDev::PerfMonCpu::StopMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);

    // Leg 4 (0x827AEFE4): the traffic GUI events, VariableEventQueue<32768,16>::Append.
    lpWorldOutput->GetGuiEventQueue()->Append(*lpTrafficOutputBuffer_PostPhysics->GetGuiEventQueue());

    // Leg 5 (0x827AEFF4): the race car output interfaces.
    BridgeRaceCarEntityInfoToOutput_PostPhysics(lpWorldOutput, lpRaceCarOutputBuffer_PostPhysics);

    // Legs 6 and 7 (0x827AF018, 0x827AF02C), bracketed by the traffic monitor: the traffic module's game
    // replies, then the traffic-type responses.
    CgsDev::PerfMonCpu::StartMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);
    lpWorldOutput->GetGameEventQueue()->Append(*lpTrafficOutputBuffer_PostPhysics->GetGameEventQueue());
    lpWorldOutput->AppendTrafficTypeResponseQueue(lpTrafficOutputBuffer_PostPhysics->GetTrafficTypeResponseQueue());
    CgsDev::PerfMonCpu::StopMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);

    // Legs 8..12 (0x827AF048..0x827AF0C8): the prop module's three queues and its progression request.
    lpWorldOutput->AppendPropBecamePhysicalEventQueue(lpPropOutputBuffer_PostPhysics->GetPropBecamePhysicalEventQueue());
    lpWorldOutput->SetPropVFXLocatorQueue(lpPropOutputBuffer_PostPhysics->GetPropVFXLocatorQueue());
    lpWorldOutput->GetGameEventQueue()->Append(
        *lpPropOutputBuffer_PostPhysics->GetRecordHitPropQueue(),
        BrnGameState::GameStateModuleIO::E_EVENT_RECORD_PROP_HIT);
    lpWorldOutput->GetGameEventQueue()->Append(
        *lpPropOutputBuffer_PostPhysics->GetHitOverheadSignQueue(),
        BrnGameState::GameStateModuleIO::E_EVENT_OVERHEAD_SIGN_HIT);

    if (lpPropOutputBuffer_PostPhysics->ShouldRequestPropProgression())
    {
        // DWARF WorldBridgeEntityModulesToOutput.cpp:99; the empty marker record is never written
        // (ARTIST passes the address of an uninitialised one-byte stack slot, li r6,1).
        BrnGameState::GameStateModuleIO::RequestPropProgression lRequestPropProgressionEvent;
        // STUCK 81.7 (log world r31): ARTIST computes `addi r4,r1,0x50` after GetGameEventQueue, our XDK keeps it
        // in a saved register before the call, which also permutes r24..r27 of the whole function. The
        // AddEvent<T>(const T&, id) wrapper (header, DWARF's AddEvent<> family) is not inlined by our XDK, so the
        // three-argument call stays (the wrapper form changes the callee).
        lpWorldOutput->GetGameEventQueue()->AddEvent(
            &lRequestPropProgressionEvent,
            BrnGameState::GameStateModuleIO::E_EVENT_REQUEST_PROP_PROGRESSION,
            static_cast<s32>(sizeof(lRequestPropProgressionEvent)));
    }

    // Leg 13 (0x827AF0E4, 0x827AF108, 0x827AF12C): the traffic network, sound and director records, each
    // in its own traffic-monitor bracket.
    CgsDev::PerfMonCpu::StartMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);
    lpWorldOutput->SetTrafficNetworkOutputInterface(lpTrafficOutputBuffer_PostPhysics->GetNetworkInterface());
    CgsDev::PerfMonCpu::StopMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);

    CgsDev::PerfMonCpu::StartMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);
    lpWorldOutput->SetTrafficSoundOutputInterface(lpTrafficOutputBuffer_PostPhysics->GetTrafficSoundOutputInterface());
    CgsDev::PerfMonCpu::StopMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);

    CgsDev::PerfMonCpu::StartMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);
    lpWorldOutput->SetTrafficDirectorOutputInterface(lpTrafficOutputBuffer_PostPhysics->GetTrafficDirectorOutputInterface());
    CgsDev::PerfMonCpu::StopMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);

    // Leg 14 (0x827AF158): the new-vehicle queue transfer in the race car monitor bracket.
    CgsDev::PerfMonCpu::StartMonitor(mGlobalCpuMonitors.miUT_RaceCar_Bridge);   // this + 0x5E1CA8
    lpWorldOutput->SetDirectorVehicleInputInterface(lpRaceCarOutputBuffer_PostPhysics->GetDirectorVehicleInputInterface());
    CgsDev::PerfMonCpu::StopMonitor(mGlobalCpuMonitors.miUT_RaceCar_Bridge);

    // Leg 15 (0x827AF174): the world-entity status bytes.
    lpWorldOutput->SetWorldEntityStatusInterface(lpWorldOutputBuffer_PostPhysics->GetStatusInterface());

    // Leg 16 (0x827AF190, 0x827AF1A4, 0x827AF1B8): the three replay request interfaces, race car first.
    CgsDev::PerfMonCpu::StartMonitor(mGlobalCpuMonitors.miUT_RaceCar_Bridge);
    lpWorldOutput->AppendReplayRequestInterface(lpRaceCarOutputBuffer_PostPhysics->GetReplayRequestInterface());
    lpWorldOutput->AppendReplayRequestInterface(lpPropOutputBuffer_PostPhysics->GetReplayRequestInterface());
    lpWorldOutput->AppendReplayRequestInterface(lpTrafficOutputBuffer_PostPhysics->GetReplayRequestInterface());
    CgsDev::PerfMonCpu::StopMonitor(mGlobalCpuMonitors.miUT_RaceCar_Bridge);
}

// ----------------------------------------------------------------------------
// BridgeRaceCarEntityInfoToOutput_PostPhysics  @ 0x827ADC38
//
// The console body, statement for statement:
//     assert lpWorldOutput != NULL                                   (:402)
//     assert lpRaceCarOutputBuffer_PostPhysics != NULL               (:403)
//     StartMonitor(worldModule + 6167720);
//     SetActiveRaceCarOutputInterface      ( out, in->GetActiveRaceCarOutputInterface() );
//     SetReplayActiveRaceCarOutputInterface( out, in->GetReplayActiveRaceCarOutputInterface() );
//     SetRaceCarGlobalOutputInterface      ( out, in->GetGlobalRaceCarOutputInterface() );
//     VariableEventQueue<1536,16>::Append<1536,16>( out->GetGameEventQueue(),
//                                                   in->GetGameEventQueue() );
//     StopMonitor(...);
//
// ⭐ WHY THIS MATTERS: RaceCarEntityModule::UpdateOutputInterfaces is the only producer of
// RCEntityActiveRaceCarOutputInterface, and THIS is the only thing that carries its answer
// out of the race-car module. Everything downstream -- WorldModule::Update's own player
// position/speed latch, the scoring system, and BrnGameModule::BridgeWorldToDirector's
// per-car VehicleInfo publish -- reads the world update-output copy this writes.
//
void WorldModule::BridgeRaceCarEntityInfoToOutput_PostPhysics(
    BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpRaceCarOutput_PostPhysics)
{
    CGS_ASSERT_AT(lpOutputBuffer != 0, "lpWorldOutput != NULL", CGS_ARTIST_FILE, 402);                                  // :402
    CGS_ASSERT_AT(lpRaceCarOutput_PostPhysics != 0, "lpRaceCarOutputBuffer_PostPhysics != NULL", CGS_ARTIST_FILE, 403); // :403

    CgsDev::PerfMonCpu::StartMonitor(mGlobalCpuMonitors.miUT_RaceCar_Bridge);   // this + 0x5E1CA8, 0x827ADCAC

    lpOutputBuffer->SetActiveRaceCarOutputInterface(
        lpRaceCarOutput_PostPhysics->GetActiveRaceCarOutputInterface());
    lpOutputBuffer->SetReplayActiveRaceCarOutputInterface(
        lpRaceCarOutput_PostPhysics->GetReplayActiveRaceCarOutputInterface());
    lpOutputBuffer->SetRaceCarGlobalOutputInterface(
        lpRaceCarOutput_PostPhysics->GetGlobalRaceCarOutputInterface());

    // ⭐ [tut-ticker] the console's fourth statement -- LANDED 2026-08-24 with its producer
    // (RaceCarEntityModule::SendGameEvents, which now drains the training-request ring as game
    // event 113 into the source queue):
    //     VariableEventQueue<1536,16>::Append<1536,16>( out->GetGameEventQueue(),
    //                                                   in->GetGameEventQueue() );
    // (the old FLAG above -- "the transfer lands with them" -- is paid.)
    lpOutputBuffer->GetGameEventQueue()->Append(
        *lpRaceCarOutput_PostPhysics->GetGameEventQueue());

    CgsDev::PerfMonCpu::StopMonitor(mGlobalCpuMonitors.miUT_RaceCar_Bridge);
}

// ----------------------------------------------------------------------------
// BridgeRaceCarEntityInfoToOutput_PreScene  @ 0x827AF318
//
// The race-car audio streamer publishes load/unload requests into its pre-scene
// output queue. The console appends that queue to the world output here; the
// subsequent World-to-Sound bridge carries it into VehicleStateManager.
//
// The original also posts a one-byte game event when a rival update is requested.
// Its final loop posts per-car event 592 from eight trailing bools which are not yet
// represented in OutputBuffer_PreScene's host layout, so that independent leg remains
// parked rather than reaching through the object by a console offset.
// [FLAG] the console CPU monitor surrounding this bridge is not modelled.
// ----------------------------------------------------------------------------
void WorldModule::BridgeRaceCarEntityInfoToOutput_PreScene(
    BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutput_PreScene)
{
    // ARTIST has no entry asserts and brackets the body with the race-car bridge CPU monitor
    // (`addis r23,r3,0x5e ; addi 0x1ca8` == mGlobalCpuMonitors.miUT_RaceCar_Bridge, 0x827AF334 / 0x827AF454).
    CgsDev::PerfMonCpu::StartMonitor(mGlobalCpuMonitors.miUT_RaceCar_Bridge);

    if (lpRaceCarOutput_PreScene->IsRequestingRivalUpdate())
    {
        BrnGameState::GameStateModuleIO::RivalUpdateRequestedEvent lRivalUpdateRequestedEvent;
        lpOutputBuffer->GetGameEventQueue()->AddGameEvent(lRivalUpdateRequestedEvent);
    }

    lpOutputBuffer->GetAudioCarLoadedDataQueue()->Append(
        *lpRaceCarOutput_PreScene->GetAudioCarLoadedDataQueue());

    // ARTIST 0x827AF384..0x827AF450 posts the active index of each rendered replay car (X360 only: the PS3
    // DWARF of this bridge has no such loop, hence no DWARF local for the queue pointer, which the console
    // fetches once before the loop). The loop counter steps with BurnoutConstants.h's own `++`, whose assert
    // (line 39) the XDK inlines into the loop (the postfix form: its out-of-line copy 0x821F1DB8 is the one
    // this object emits and keeps exact, and an unused result compiles to the same loop as the prefix form).
    BrnWorldIO::UpdateOutputBuffer::GuiEventInputQueue* lpGuiEvents = lpOutputBuffer->GetGuiEventQueue();
    for (EActiveRaceCarIndex leIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leIndex++)
    {
        if (lpRaceCarOutput_PreScene->IsReplayRaceCarRendered(leIndex))
        {
            const s32 liIndex = leIndex;
            lpGuiEvents->AddEvent(reinterpret_cast<const CgsModule::Event*>(&liIndex),
                                  592, sizeof(liIndex));
        }
    }

    CgsDev::PerfMonCpu::StopMonitor(mGlobalCpuMonitors.miUT_RaceCar_Bridge);
}

// ----------------------------------------------------------------------------
// BridgeWorldResourceRequestsToOutput_Prepare  @ 0x827ADA28
//   Append the world-entity prepare output's staged resource requests into the
//   world update-output request interface. (Ledger-'reviewed' phantom made real
//   2026-07-24 -- no body had ever been committed.)
// ----------------------------------------------------------------------------
void WorldModule::BridgeWorldResourceRequestsToOutput_Prepare(
    BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
    const BrnWorld::WorldEntityIO::OutputBuffer_Prepare* lpWorldEntityOutputBuffer_Prepare)
{
    // The source buffer is READ-locked by the caller's LockBuffersForIO bracket
    // (dest write / source read -- CgsModuleUtils.h), so the read side must go
    // through the CONST accessor (@0x827A2728, the read-lock tripwire); the old
    // const_cast into the write accessor tripped "Not locked for writing".
    lpWorldOutput->GetResourceRequestResourceInterface()->Append(
        *lpWorldEntityOutputBuffer_Prepare->GetResourceRequestInterface() );
}

// ----------------------------------------------------------------------------
// BridgeTrafficResourceRequestsToOutput  @ 0x827AD9D8
//   Same append for the traffic prepare output. (Phantom made real 2026-07-24.)
// ----------------------------------------------------------------------------
void WorldModule::BridgeTrafficResourceRequestsToOutput(
    BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
    const BrnTraffic::BrnTrafficIO::OutputBuffer_Prepare* lpTrafficOutputBuffer_Prepare)
{
    lpWorldOutput->GetResourceRequestResourceInterface()->Append(
        *lpTrafficOutputBuffer_Prepare->GetResourceRequestInterface() );
}

// ----------------------------------------------------------------------------
// BridgeAIModuleToOutput  @ 0x827AD480
//   Forward the AI prepare/update output into the world update-output buffer:
//   resource requests, route responses, the AI car-output interface, and the
//   AI-raised game events. (Phantom made real 2026-07-24.)
// ----------------------------------------------------------------------------
#define KAC_ARTIST_AI_TO_OUTPUT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/Bridges/WorldBridgeAIToOutput.cpp"

void WorldModule::BridgeAIModuleToOutput(
    BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
    const BrnAI::AIModuleIO::OutputBuffer* lpAIOutputBuffer)
{
    CGS_ASSERT_AT(lpWorldOutput != 0,
        "lpWorldOutput != NULL", KAC_ARTIST_AI_TO_OUTPUT_FILE, 40);
    CGS_ASSERT_AT(lpAIOutputBuffer != 0,
        "lpAIOutputBuffer != NULL", KAC_ARTIST_AI_TO_OUTPUT_FILE, 41);

    // ⭐ GUARDS DELETED 2026-08-25 (aimodule wave), exactly as the note they replaced asked
    // ("delete the guards when the AI output buffer's members land"). The four const getters
    // were inert gates returning NULL; they now return the addresses of real typed members of
    // BrnAI::AIModuleIO::OutputBuffer, so all four transfers run unconditionally as the X360's
    // do. ⭐ THE FIRST ONE IS THE WHOLE POINT OF THIS WAVE: it is how AIModule::LoadMapData's
    // LoadBundle("AI.dat") and AcquireResource("WorldMapData") requests leave the AI module and
    // reach the resource module. WorldModule::Prepare's stage-11 NOT-DONE arm calls this bridge
    // on every re-entry, which is the pump that carries the request out and lets the reply come
    // back on the AI module's own receiver queue.
    lpWorldOutput->AppendResourceRequestInterface(
        lpAIOutputBuffer->GetAIResourceRequestInterface() );
    lpWorldOutput->AppendRouteResponseQueue( lpAIOutputBuffer->GetRouteMapResponseQueue() );
    lpWorldOutput->SetAICarOutputInterface( lpAIOutputBuffer->GetAICarOutputInterface() );
    lpWorldOutput->AppendGameEventQueue( lpAIOutputBuffer->GetGameEventQueue() );
}

// ----------------------------------------------------------------------------
// BridgeWorldEntityInfoToOutput  @ 0x827ADD78
//   The pre-scene WORLD-ENTITY flush -- the leg the world streamer's per-frame
//   traffic rides out of the world module. Two forwards, exactly as the X360:
//     * the world-entity pre-scene out-event queue (VariableEventQueue<1536,16>,
//       read through OutputBuffer_PreScene::GetGameEventQueue() const @0x827A29E0)
//       is appended into the update output's game-event queue
//       (UpdateOutputBuffer::GetGameEventQueue() @0x827A4B30, then
//       VariableEventQueue<1536,16>::Append<1536,16>);
//     * the world-entity sound world-load events (GetSoundWorldLoadInterface()
//       const @0x827A2C80) are appended through
//       UpdateOutputBuffer::AppendSoundWorldLoadInterface @0x827AA7C8.
//   Both buffers are locked by the CALLER (WorldModule::Update brackets the whole
//   pre-scene output bridge set with LockBuffersForIO), so no locking here.
//   The X360 tail returns the AppendSoundWorldLoadInterface result in r3; the
//   logical return type is void.
// ----------------------------------------------------------------------------
void WorldModule::BridgeWorldEntityInfoToOutput(
    BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
    const BrnWorld::WorldEntityIO::OutputBuffer_PreScene* lpWorldEntityOutput_PreScene)
{
    lpOutputBuffer->GetGameEventQueue()->Append(
        *lpWorldEntityOutput_PreScene->GetGameEventQueue() );

    lpOutputBuffer->AppendSoundWorldLoadInterface(
        lpWorldEntityOutput_PreScene->GetSoundWorldLoadInterface() );
}

// ----------------------------------------------------------------------------
// BridgePhysicsToOutput  @ 0x827AEB18
//
// The caller already exists and already brackets it
// correctly: BrnWorldModule.cpp:3183 runs it every frame inside
// LockBuffersForIO(lpUpdateOutputBuffer, lpPhysicsOutput).
//
// THE CONSOLE'S SEVEN LEGS, in body order (asm @0x827AEB18):
//    1  vehicle-output-interface fan-in: OutputBuffer::Ge(phys) -> UpdateOutputBuffer::
//       GetVehicleOutputInt(out), then PhysicalTrafficState_::Append(+1220),
//       ImpactEvent_::Append(+1122), VariableEventQueue<1536,16>::Append(+3262),
//       `*dst = *src` and memcpy(dst+2, src+2, 8960)
//  ⭐2  *UpdateOutputBuffer::GetContactSpyInterface(out) =
//         *PhysicsModuleIO::OutputBuffer::GetContactSpyInterface(phys)   (0x8279F8E0)
//    3  VehicleManagerOutputInt( UpdateOutputBuffer::GetVehicleMa(out), sub_8279F4F0(phys) )
//    4  UpdateOutputBuffer::SetDeformationOutputInterface(out, OutputBu(phys))
//    5  UpdateOutputBuffer::AppendGameEventQueue(out, OutputBuffer::Ge(phys) + 26096)
//    6  UpdateOutputBuffer::AppendPropUpdateNotificationQueue(out, GetProp(phys) + 64048)
//
// ⭐ ALL SIX LEGS ARE LANDED (legs 4-6 on 2026-09-22, crash-parity campaign: the banner that
// parked them said their sources were opaque spans; BrnPhysicsModuleIO.h had long since typed
// all three, so the park was stale). Leg 2 is a whole-object copy of a one-pointer handle
// (ContactSpyInterface is `ContactSpyData* mpData`), so it is host-safe as written.
//
// ⚠️ WHY THIS MATTERS BEYOND THIS WAVE. Nothing else in the tree writes
// UpdateOutputBuffer::mContactSpyInterface, so before this the world's published contact
// spy was UNBOUND (mpData == NULL) on every frame of every run -- i.e. IsEmpty() was
// trivially true for every game-state-side reader. The physics side was never the
// problem: PhysicsModule::BridgeSimulationToOutput has bound the PHYSICS output buffer's
// interface for months (BrnPhysicsModuleBridgeFunctions.cpp:566), which is why the
// world-side PropEntityModule::ProcessContacts works -- it reads the physics buffer
// through the prop bridge, not this one.
// ----------------------------------------------------------------------------
void WorldModule::BridgePhysicsToOutput(
    BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
    const BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsOutputBuffer)
{
    // ARTIST 0x827AEB18 has no pointer tripwires: the body starts with the first copy.
    // ---- leg 1: the VEHICLE-OUTPUT-INTERFACE fan-in --------------------------------------
    // The console's first act, five statements over the two interfaces:
    //     PhysicalTrafficState<20>::Append( dst +0x2620, src +0x2620 )
    //     ImpactEvent<16>::Append         ( dst +0x2310, src +0x2310 )
    //     VariableEventQueue<1536,16>::Append( dst +0x65F0, src +0x65F0 )
    //     dst->mUsedRaceCars = src->mUsedRaceCars        (one 8-byte load/store at +0)
    //     memcpy( dst +0x10, src +0x10, <the eight RaceCarStates> )
    // That IS VehicleOutputInterface::Append (DWARF BrnVehicleOutputInterface.h:61, header-inline, no
    // out-of-line ARTIST copy): the three queues are appended without clearing the destination and
    // mAggressiveDrivingFlags (+0x6C00) is left at its constructed zero, as the console does.
    // DWARF's call list for this function names Append, not operator=.
    //
    // ⚠️ ITS PRECONDITION, which was NOT met until this change: the destination's three interior
    // queues have to be Constructed before the first Append, or the merge writes through a null
    // event pointer. UpdateOutputBuffer::Construct now runs mVehicleOutputInterface.Construct()
    // as its first member construct, exactly where the console emits it.
    //
    // ⭐⭐ WHY IT MATTERS: nothing else in the tree ever wrote
    // UpdateOutputBuffer::mVehicleOutputInterface, so the world module published a
    // freshly-constructed, no-slot-in-use interface every frame of every run. The physics side was
    // never the problem -- VehicleManager::WriteOutVehicleStats fills the PHYSICS buffer's copy
    // each frame. Downstream of this leg the whole organic-takedown chain was reading that empty
    // publication: BrnGameModule hands the world copy to
    // GameStateModule::PostWorldUpdate, CacheTakedownManagerPostWorldInputData copies
    // it into the game-state takedown cache, and the pre-world leg builds its crashing-race-car
    // scratch from that cache -- so CrashingRaceCarInterface::SetFromVehicleOutputInterface wrote
    // all-false every frame and no organic takedown could ever be detected.
    lpOutputBuffer->GetVehicleOutputInterface()->Append(lpPhysicsOutputBuffer->GetVehicleOutputInterface());

    // ---- leg 2: publish the frame's contact spy (0x827AEB68..0x827AEB78) ---------------
    *lpOutputBuffer->GetContactSpyInterface() =
        *lpPhysicsOutputBuffer->GetContactSpyInterface();

    // ---- leg 3: the vehicle-manager output interface (0x827AEB9C..0x827AEBB8) ------------
    // [road-rage wave 2026-09-02] LANDED. `sub_8279F4F0` == PhysicsModuleIO::OutputBuffer::
    // GetVehicleManagerOutputInterface() const (+41952), `GetVehicleMa` == the world output's write
    // half, and `VehicleManagerOutputInt` == VehicleManagerOutputInterface::operator= @0x827A9B20
    // (the tree's body: clear + Append each of the eight queues, copy the three GUI bools and the
    // two FF-spring floats). This is what carries the RaceCarCrashEvent queue (+0x3A0) that
    // SetRaceCarCrashing posts into out of the physics buffer, so ModeManager::ProcessPlayerCrashes
    // (via the game-state post-world seam) can see a player wreck.
    *lpOutputBuffer->GetVehicleManagerOutputInterface() =
        *lpPhysicsOutputBuffer->GetVehicleManagerOutputInterface();

    // ---- leg 4: the deformation output (0x827AEBBC..0x827AEBCC) ---------------------------
    // `bl 0x8279F6E8` (PhysicsModuleIO::OutputBuffer::GetDeformationOutputInterface const) ->
    // `bl 0x827AA658` UpdateOutputBuffer::SetDeformationOutputInterface, i.e.
    // DeformationOutputInterface::operator= @0x823C8900 onto the world copy (+158080). That copy
    // is what BridgeWorldToDirector (0x823E403C), the effects module's vehicle-locator lookup and
    // the sound module's deformation interface read. Its five queues are bound by
    // UpdateOutputBuffer::Construct (0x827CA2C4), so the operator='s Appends have somewhere to go.
    lpOutputBuffer->SetDeformationOutputInterface(lpPhysicsOutputBuffer->GetDeformationOutputInterface());

    // ---- leg 5: the physics game events into the WORLD game-event queue (0x827AEBD0..0x827AEBE4)
    // `bl 0x8279F598` (GetVehicleOutputInterface const) ; `addi r4, r11, 0x65F0` ;
    // `bl 0x827AD3C8` UpdateOutputBuffer::AppendGameEventQueue. This is a DIFFERENT queue from the
    // one leg 1 copies (that is the world's VehicleOutputInterface copy): the world main
    // VariableEventQueue<1536,16> (+216116) is what BridgeWorldToGameState hands to
    // GameStateModule::ProcessGameEvents and what BridgeWorldImpactInformationToGui reads. It is
    // the only route by which VehicleManager::HandleRaceCarRaceCarContact's world event 31
    // (VEHICLE_IMPACT, AddEventSafe @0x82643808 / AddEvent @0x82643B58 onto physics +0x65F0)
    // reaches SendVehicleImpactMessages (the aggressor's boost award, action 53, and the
    // victim's action 54), GUI event 365 (the TRADING PAINT / NUDGE / SLAM / SHUNT hint) and the
    // impact rumble. Without it none of those ever fired.
    lpOutputBuffer->AppendGameEventQueue(lpPhysicsOutputBuffer->GetVehicleOutputInterface()->GetGameEventQueue());

    // ---- leg 6: prop update notifications (0x827AEBE8..0x827AEC00) --------------------------
    // `bl 0x8279F640` (GetPropManagerOutputInterface const) ; `addis r4,r11,1 ; addi r4,r4,-0x5D0`
    // (+0xFA30, PropOutputInterface::mPropUpdateNotificationQueue) ;
    // `bl 0x827AA9F0` UpdateOutputBuffer::AppendPropUpdateNotificationQueue.
    lpOutputBuffer->AppendPropUpdateNotificationQueue(
        &lpPhysicsOutputBuffer->GetPropManagerOutputInterface()->GetUpdatePropNotifications());
}

// ---------------------------------------------------------------------------
// WorldModule::BridgeRaceCarEntityInfoToOutput_PrePhysics
//
// The race car's pre-physics game-event flush: append the race-car module's own
// game-event queue into the world update-output buffer's game-event queue, which
// the game-state module drains.
// Both asserts are the console's and both are NON-gating -- it fires and falls
// through into the transfer. The strings are verbatim ("lpOutputBuffer" carries no
// "!= NULL" tail; not a typo).
// The source queue DERIVES from the shared variable-event-queue instantiation while
// the destination is a direct alias of it, so the source is bound to the base
// reference explicitly rather than deduced through the derived type.
// ---------------------------------------------------------------------------
void WorldModule::BridgeRaceCarEntityInfoToOutput_PrePhysics(
    BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpRaceCarOutput_PrePhysics)
{
    CGS_ASSERT_AT(lpOutputBuffer != 0, "lpOutputBuffer", CGS_ARTIST_FILE, 333);                                  // :333
    CGS_ASSERT_AT(lpRaceCarOutput_PrePhysics != 0, "lpRaceCarOutputBuffer_PrePhysics", CGS_ARTIST_FILE, 334);    // :334

    CgsDev::PerfMonCpu::StartMonitor(mGlobalCpuMonitors.miUT_RaceCar_Bridge);   // this + 0x5E1CA8, 0x827ADAEC

    // Source getter (read-lock) first, destination getter (write-lock) second -- the
    // console's order, and both are lock tripwires.
    const CgsModule::VariableEventQueue<1536, 16>& lrSourceEvents =
        *lpRaceCarOutput_PrePhysics->GetGameEventQueue();

    lpOutputBuffer->GetGameEventQueue()->Append(lrSourceEvents);

    CgsDev::PerfMonCpu::StopMonitor(mGlobalCpuMonitors.miUT_RaceCar_Bridge);
}

// ---------------------------------------------------------------------------
// WorldModule::BridgeTrafficEntityInfoToOutput_PreScene
//
// Copy the traffic module's score-target array out of its pre-scene output buffer
// (a bare-displacement read on the console, no lock check) into a local, then post
// the local as one GUI traffic-car-info event on the update output buffer's GUI event
// queue (write-lock getter). The event carries no header: the payload IS the array,
// and the console's byte count is the array's size (656).
// The record id 208 is the console's immediate; the same event type in the
// bare-array form the GUI cache reads its score targets from.
// ---------------------------------------------------------------------------
void WorldModule::BridgeTrafficEntityInfoToOutput_PreScene(
    BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
    const BrnTraffic::BrnTrafficIO::OutputBuffer_PreScene* lpTrafficOutput_PreScene)
{
    CgsDev::PerfMonCpu::StartMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);   // this + 0x5E1CAC, 0x827ADD38

    BrnGui::GuiTrafficCarInfoEvent lTrafficCarInfoEvent;       // DWARF WorldBridgeEntityModulesToOutput.cpp:417
    lTrafficCarInfoEvent.mScoreTargets = *lpTrafficOutput_PreScene->GetPotentialScorees();

    lpOutputBuffer->GetGuiEventQueue()->AddGuiEvent(lTrafficCarInfoEvent);

    CgsDev::PerfMonCpu::StopMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);
}

// ---------------------------------------------------------------------------
// WorldModule::BridgeTrafficCarEntityInfoToOutput_PrePhysics
//
// The only bridge in this TU that BUILDS a record instead of merging a queue: it
// walks the traffic module's remove-crashed-traffic request queue, pulls the 14-bit
// entity index out of each request's volume-instance handle, and posts the whole
// list to the GUI as one event on the world update-output buffer's GUI event queue.
//
// The whole body is gated on the pre-physics output buffer's showtime flag -- when it
// is clear nothing is read and nothing is posted (this IS a gate, unlike the asserts).
//
// Both null tripwires are the console's and both are NON-gating; the strings are
// verbatim ("lpOutputBuffer" carries no "!= NULL" tail, as on its pre-physics sibling).
//
// The record is an Array<short,25> by its own byte image: the console Clears the count
// word, Appends one short per request through Array<short,25>::Append, and passes 56 --
// sizeof(Array<short,25>) -- as the event size. The record id 209 is the console's
// immediate, kept a literal exactly as its 208 sibling
// (BridgeTrafficEntityInfoToOutput_PreScene) keeps its own.
//
// The loop re-reads the queue length each iteration, as the console does; the guard is
// a separate ">0" test before the first pass (a do/while walk under an if).
// ---------------------------------------------------------------------------
void WorldModule::BridgeTrafficCarEntityInfoToOutput_PrePhysics(
    BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
    const BrnTraffic::BrnTrafficIO::OutputBuffer_PrePhysics* lpTrafficOutput_PrePhysics)
{
    CGS_ASSERT_AT(lpOutputBuffer != 0, "lpOutputBuffer", CGS_ARTIST_FILE, 355);                              // :355
    CGS_ASSERT_AT(lpTrafficOutput_PrePhysics != 0, "lpTrafficOutput_PrePhysics", CGS_ARTIST_FILE, 356);      // :356

    if (!lpTrafficOutput_PrePhysics->GetPlayingShowtime())
        return;

    CgsDev::PerfMonCpu::StartMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);   // this + 0x5E1CAC, 0x827ADBA8

    // DWARF WorldBridgeEntityModulesToOutput.cpp:351 lpQueue, :353 lGuiEvent, :356 liIndex,
    // :357 luTrafficEntityIndex, :362 lTrafficEvent.
    const BrnPhysics::Vehicle::VehicleInputInterface::RemoveTrafficEventQueue* lpQueue =
        lpTrafficOutput_PrePhysics->GetVehicleInputInterface()->GetRemoveTrafficEvents();

    BrnGui::GuiRemovedTrafficEvent lGuiEvent;
    lGuiEvent.Construct();

    if (lpQueue->GetLength() > 0)
    {
        s32 liIndex = 0;
        do
        {
            const BrnPhysics::Vehicle::RemoveTrafficEvent& lTrafficEvent = lpQueue->GetEvent(liIndex);
            const u16 luTrafficEntityIndex = lTrafficEvent.mVolumeInstanceID.GetEntityIDEntityIndex();
            lGuiEvent.mRemovedTrafficArray.Append(luTrafficEntityIndex);
            ++liIndex;
        }
        while (liIndex < lpQueue->GetLength());
    }

    lpOutputBuffer->GetGuiEventQueue()->AddGuiEvent(lGuiEvent);

    CgsDev::PerfMonCpu::StopMonitor(mGlobalCpuMonitors.miUT_Traffic_Bridge);
}

#undef CGS_ARTIST_FILE

#undef KAC_ARTIST_AI_TO_OUTPUT_FILE
