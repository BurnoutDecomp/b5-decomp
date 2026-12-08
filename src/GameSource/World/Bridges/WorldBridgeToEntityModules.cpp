
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameSource/GameState/BrnGameActions.h"

// ---- BridgeWorldModuleToEntityModules_Render (@0x827ABE28) only ---------------------
// That bridge is a BrnWorld::WorldModule METHOD (it reads the module's own mShadowMap), so
// unlike the four game-action bridges below it needs the module's complete type. The header
// also transitively supplies BrnWorldIO::DispatchInputBuffer and the prop-entity IO buffer.
#include "GameSource/World/BrnWorldModule.h"
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropEntityModuleIO.h"  // PropEntityIO::InputBuffer_Dispatch
#include "GameSource/Graphics/BrnCoronaManager.h"        // BrnCoronaManager::BrnSubmissionInterface (pointer pass-through)
#include "GameSource/Graphics/BrnBlobbyShadowManager.h"  // BrnBlobbyShadowManager::BrnBlobbyShadowBuffer (pointer pass-through)
#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcher.h"  // CgsGraphics::DispatchFrame (pointer pass-through)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // [DIAG] CgsDev::Log::gpDebugPrint

#include <stdlib.h>   // getenv -- BRN_PROP_DIAG only, host-side diagnostic (see the [DIAG] block)
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/Bridges/WorldBridgeToEntityModules.cpp"

// WorldModule game-action -> physics / traffic module bridges. Reconstructed from
// BURNOUT_X360_ARTIST.XEX. Each bridge walks the world Update input buffer's game-action
// queue and forwards the events its destination module cares about (a fixed type-id
// allowlist, the X360 switch jump table) verbatim into that module's own queue.
//
// This TU also homes the render-phase fan-out bridge (DWARF WorldBridgeToEntityModules.cpp:47,
// i.e. the FIRST function of the console TU) -- see the banner at the bottom of the file.

// @ 0x827AC568 -- WorldBridgeToEntityModules.cpp:222. Forward the physics-relevant
// game actions from the world Update input buffer's GameActionQueue into the physics
// module input buffer's GameActionQueue. Both null tripwires are NON-gating (the X360
// fires the assert and falls through). The X360 tail leaves the last GetNextEvent
// result in r3 as a register artifact; the logical return type is void.
void WorldModule::BridgeActionsToPhysicsModule(
    BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
    const BrnWorldIO::UpdateInputBuffer* lpWorldInput)
{
    // Source: the world input buffer's game-action queue (IDA truncated the read-lock
    // GetGameActionQueue accessor's name to "UpdateInputBuffer", BrnWorldModuleIO.h:321).
    const BrnWorldIO::GameActionQueue* lpInQueue = lpWorldInput->GetGameActionQueue();
    // Destination: the physics module input buffer's game-action queue (DWARF :225,
    // `InputBuffer::GameActionQueue *`: GameActionQueueStorage is BaseGameActionQueue<13312>, a
    // VariableEventQueue<13312,16>, BrnPhysicsModuleIO.h:393).
    BrnPhysics::PhysicsModuleIO::InputBuffer::GameActionQueueStorage* lpOutQueue =
        lpPhysicsModuleInputBuffer->GetGameActionQueue();

    CGS_ASSERT_AT(lpInQueue != 0, "lpInQueue", CGS_ARTIST_FILE, 226);     // :226 (non-gating)
    CGS_ASSERT_AT(lpOutQueue != 0, "lpOutQueue", CGS_ARTIST_FILE, 227);   // :227 (non-gating)

    // DWARF WorldBridgeToEntityModules.cpp:230 .. :232: three plain locals; GetFirstEvent writes both outputs, so
    // ARTIST stores nothing into them first.
    const CgsModule::Event* lpAction;
    s32 liActionSize;
    s32 liActionType = lpInQueue->GetFirstEvent(&lpAction, &liActionSize);
    while (lpAction)
    {
        switch (liActionType)
        {
        case 7:
        case 11:
        case 23:
        case 34:
        case 37:
        case 39:
        case 42:
        case 43:
        case 65:
        case 97:
        case 98:
        case 99:
        case 116:
        case 135:
        case 138:
        case 146:
        case 176:
        case 198:
            // Forward the event verbatim (same payload pointer, type id, size).
            lpOutQueue->AddEvent(lpAction, liActionType, liActionSize);
            break;
        default:
            break;
        }
        liActionType = lpInQueue->GetNextEvent(lpAction, &lpAction, &liActionSize);
    }
}

// @ 0x827ABFF0 -- WorldBridgeToEntityModules.cpp:107. Forward the traffic-relevant game
// actions from the world Update input buffer's GameActionQueue into the traffic module
// input buffer's GameActionQueue. Both null tripwires are NON-gating. The X360 tail
// leaves the last GetNextEvent result in r3 as a register artifact; logical return void.
void WorldModule::BridgeActionsToTrafficModule(
    BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics* lpTrafficModuleInputBuffer,
    const BrnWorldIO::UpdateInputBuffer* lpWorldInput)
{
    const BrnWorldIO::GameActionQueue* lpInQueue = lpWorldInput->GetGameActionQueue();
    // The traffic buffer's game-action slot, typed as it declares it (GameActionQueueStorage is a
    // VariableEventQueue<13312,16> derivative): no cast.
    BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics::GameActionQueueStorage* lpOutQueue =
        lpTrafficModuleInputBuffer->GetGameActionQueue();

    CGS_ASSERT_AT(lpInQueue != 0, "lpInQueue", CGS_ARTIST_FILE, 111);     // :111 (non-gating)
    CGS_ASSERT_AT(lpOutQueue != 0, "lpOutQueue", CGS_ARTIST_FILE, 112);   // :112 (non-gating)

    // The same three plain locals as the physics bridge; GetFirstEvent writes both outputs.
    const CgsModule::Event* lpAction;
    s32 liActionSize;
    s32 liActionType = lpInQueue->GetFirstEvent(&lpAction, &liActionSize);
    while (lpAction)
    {
        switch (liActionType)
        {
        case 13:
        case 23:
        case 28:
        case 29:
        case 30:
        case 34:
        case 39:
        case 47:
        case 73:
        case 75:
        case 77:
        case 97:
        case 98:
        case 99:
        case 100:
        case 110:
        case 143:
        case 192:
        case 225:
        case 226:
        case 236:
        case 244:
            // Forward the event verbatim (same payload pointer, type id, size).
            lpOutQueue->AddEvent(lpAction, liActionType, liActionSize);
            break;
        default:
            break;
        }
        liActionType = lpInQueue->GetNextEvent(lpAction, &lpAction, &liActionSize);
    }
}

// ============================================================================
// @ 0x827ABF40 -- WorldBridgeToEntityModules.cpp:86/:87. The RACE-CAR leg of the
// game-action fan-out, run by WorldModule::Update in the pre-scene input staging block
// (BrnWorldModule.cpp).
//
// ⭐ THIS BRIDGE IS THE ONLY PRODUCER OF THE RACE-CAR MODULE'S GAME-ACTION QUEUE in the
// whole image (0x8279D060, InputBuffer_PreScene::GetGameActionQueue, is called from here
// and nowhere else). RaceCarEntityModule::HandleGameActions @0x8230BE08 drains that queue,
// and its case 0 is HandleResetPlayerCarAction -- the record that places the player's car
// at a junkyard spawn. Without this bridge that queue is always empty.
//
// ⚠️ UNLIKE the physics/traffic/world-entity siblings above there is NO ALLOWLIST and no
// per-event walk: the console Appends the WHOLE queue (the mangled callee at 0x827ABFC4 is
// CgsModule::VariableEventQueue<13312,16>::Append<13312,16>(const VariableEventQueue&)),
// so the race-car module sees every game action the world saw. The second half appends the
// world input's audio-car-data-loaded queue into the race-car input's own.
// Both null tripwires are NON-gating (the X360 fires the assert and falls through); the
// X360 tail leaves Append's result in r3 as a register artifact, logical return void.
void WorldModule::BridgeActionsToRaceCarModule(
    BrnWorld::RaceCarEntityModuleIO::InputBuffer_PreScene* lpRaceCarModuleInputBuffer,
    const BrnWorldIO::UpdateInputBuffer* lpWorldInput)
{
    const BrnWorldIO::GameActionQueue* lpInQueue = lpWorldInput->GetGameActionQueue();
    BrnWorld::RaceCarEntityModuleIO::InputBuffer_PreScene::GameActionQueue* lpOutQueue =
        lpRaceCarModuleInputBuffer->GetGameActionQueue();

    CGS_ASSERT_AT(lpInQueue != 0, "lpInQueue", CGS_ARTIST_FILE, 86);     // :86 (non-gating)
    CGS_ASSERT_AT(lpOutQueue != 0, "lpOutQueue", CGS_ARTIST_FILE, 87);   // :87 (non-gating)

    // ARTIST 0x827ABFC4: Append runs unguarded after the two non-gating asserts (r3 = lpOutQueue, r4 = lpInQueue).
    lpOutQueue->Append(*lpInQueue);

    // The audio-car-data-loaded queue leg (X360 sub_827A4040 -> sub_8279D308 ->
    // EventQueue<AudioCarDataLoadedEvent,16>::Append). RaceCarAudioStreamer::Update is the
    // consumer on the race-car side. DWARF lists no local for it: the world buffer's getter (0x827ABFCC) is
    // evaluated first, the race-car buffer's (0x827ABFD8) is the receiver.
    lpRaceCarModuleInputBuffer->GetAudioCarLoadedDataQueue()->Append(*lpWorldInput->GetAudioCarDataLoadedQueue());
}

// @ 0x827AC488 -- WorldBridgeToEntityModules.cpp:178. The WORLD-ENTITY leg of the
// game-action fan-out, run by WorldModule::Update @0x827D63E8 just before the
// post-physics spine: CLEAR the world-entity module's post-physics game-action queue
// (this destination is rebuilt every frame, unlike the physics/traffic ones), then
// forward every type-192 game action verbatim. Type 192 is the world/streamer action
// the world-entity module consumes in its post-physics update -- this is the last hop
// before the streamer's own request machine sees the frame's world actions.
// Both null tripwires are NON-gating; the X360 tail leaves the last GetNextEvent
// result in r3 as a register artifact (logical return type void).
#define KAC_ARTIST_ACTIONS_TO_WORLD_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/Bridges/WorldBridgeToEntityModules.cpp"

void WorldModule::BridgeActionsToWorldModule(
    BrnWorld::WorldEntityIO::InputBuffer_PostPhysics* lpWorldEntityInputBuffer_PostPhysics,
    const BrnWorldIO::UpdateInputBuffer* lpWorldInput)
{
    const BrnWorldIO::GameActionQueue* lpInQueue = lpWorldInput->GetGameActionQueue();
    BrnWorld::WorldEntityIO::InputBuffer_PostPhysics::GameActionQueue* lpOutQueue =
        lpWorldEntityInputBuffer_PostPhysics->GetGameActionQueue();

    CGS_ASSERT_AT(lpInQueue != 0, "lpInQueue", KAC_ARTIST_ACTIONS_TO_WORLD_FILE, 178);     // :178 (non-gating)
    CGS_ASSERT_AT(lpOutQueue != 0, "lpOutQueue", KAC_ARTIST_ACTIONS_TO_WORLD_FILE, 179);   // :179 (non-gating)

    lpOutQueue->Clear();

    // GetFirstEvent writes both outputs, including on an empty queue (ARTIST 0x821FC16C).
    const CgsModule::Event* lpEvent;
    s32 liSize;
    s32 liType = lpInQueue->GetFirstEvent(&lpEvent, &liSize);
    while (lpEvent)
    {
        if (liType == BrnGameState::GameStateModuleIO::E_ACTION_WAIT_FOR_STREAMING)
        {
            lpOutQueue->AddEvent(lpEvent, BrnGameState::GameStateModuleIO::E_ACTION_WAIT_FOR_STREAMING, liSize);
        }
        liType = lpInQueue->GetNextEvent(lpEvent, &lpEvent, &liSize);
    }
}

// ============================================================================
// @ 0x827ABE28 -- WorldBridgeToEntityModules.cpp:47. THE RENDER-PHASE FAN-OUT.
// ============================================================================
// Reconstructed 2026-08-19 (wave Q6, cluster C2) from the X360 assembly recovered by a
// targeted headless `idat` run on a private copy of BURNOUT_X360_ARTIST.XEX.i64 --
// 0x827ABE28..0x827ABF3C, 70 instructions, `__savegprlr_25` frame. The per-address JSON for
// this address is a HOLE in `.ida-exports/BURNOUT_X360_ARTIST.XEX/` and the symbol is absent
// from `progress/identity.json`; the address itself comes from the xref table of the two
// callers (WorldModule::GenerateDispatchLists @0x827D1CE8 and
// WorldModule::GenerateShadowMapDispatchLists @0x827C96D8 -- the ONLY two xrefs).
// Dump + Hex-Rays output: scratchpad/waveQ6/ida_rdisp/out.json.
//
// UNLIKE the four game-action bridges above this one is a real BrnWorld::WorldModule METHOD
// (X360 r3 == `this`, and it is read: `addis r27,r25,0x5E ; addi r27,r27,0x26E0` == r25 +
// 0x5E26E0 == 6170336 == &WorldModule::mShadowMap, BrnWorldModule.h:739). It takes no locks
// and reads no queues: it is 21 straight-line calls -- 7 source getters and 14 destination
// setters -- publishing the frame's five render-side globals (dispatch frame, shadow map,
// blobby-shadow buffer, corona-submission interface, camera input) into the four entity
// modules' dispatch input buffers. Both callers bracket it with LockForWrite/UnlockForWrite
// on all four destination buffers (BrnWorldModule.cpp:3965-3975 and :4309-4319), which is what
// satisfies every setter's "Not locked for writing" assert.
//
// STORE-FOR-STORE ORDER (the asm's, which the DecFIGS DWARF call list at
// _compile/BrnWorldBridgesUnity.cpp:2587 reproduces exactly). Note that the four destinations
// do NOT get the same set -- this asymmetry is the console's, not an omission:
//   world entity : dispatch frame, shadow map
//   traffic      : dispatch frame, blobby-shadow buffer, corona interface, shadow map
//   prop         : dispatch frame, shadow map, corona interface        (no blobby, no camera)
//   race car     : dispatch frame, camera input, blobby-shadow buffer, corona interface,
//                  shadow map
// The dispatch frame is fetched ONCE into r28 and reused; the blobby buffer and the corona
// interface are RE-FETCHED per destination (the console does not cache them -- three separate
// `GetCoronaSubmissionIn` calls at 0x827ABE9C / 0x827ABED4 / 0x827ABF1C, two separate
// `GetBlobbyShadowB` calls at 0x827ABE88 / 0x827ABF08). Reproduced as written: each getter
// asserts the source buffer's read lock, so collapsing them would drop three assert sites.
//
// The X360 tail leaves the last setter's r3 as a register artifact; the logical return is void
// (DWARF BrnWorldModule.h:608 declares it `void`).
void WorldModule::BridgeWorldModuleToEntityModules_Render(
    BrnTraffic::BrnTrafficIO::InputBuffer_Dispatch*                    lpTrafficInputBuffer_Dispatch,
    BrnWorld::RaceCarEntityModuleIO::InputBuffer_GenerateDispatchLists* lpRaceCarInputBuffer,
    BrnWorld::WorldEntityIO::InputBuffer_GenerateDispatchLists*         lpWorldEntityInputBuffer,
    BrnWorld::PropEntityIO::InputBuffer_Dispatch*                       lpPropEntityInputBuffer,
    const BrnWorldIO::DispatchInputBuffer*                      lpWorldInputBuffer)
{
    // @0x827ABE50 -- fetched once into r28 and handed to all four destinations.
    CgsGraphics::DispatchFrame* const lpDispatchFrame = lpWorldInputBuffer->GetDispatchFrame();

    // ---- the world-entity module (@0x827ABE60, @0x827ABE74) ----------------
    lpWorldEntityInputBuffer->SetDispatchFrame(lpDispatchFrame);
    lpWorldEntityInputBuffer->SetShadowMap(&mShadowMap);

    // ---- the traffic module (@0x827ABE80..@0x827ABEB4) ---------------------
    lpTrafficInputBuffer_Dispatch->SetDispatchFrame(lpDispatchFrame);
    lpTrafficInputBuffer_Dispatch->SetBlobbyShadowBuffer(lpWorldInputBuffer->GetBlobbyShadowBuffer());
    lpTrafficInputBuffer_Dispatch->SetCoronaSubmissionInterface(
        lpWorldInputBuffer->GetCoronaSubmissionInterface());
    lpTrafficInputBuffer_Dispatch->SetShadowMap(&mShadowMap);

    // ---- the prop module (@0x827ABEC0..@0x827ABEE0) ------------------------
    // ⭐ This is the leg that seeds BrnWorld::PropEntityModule::GenerateDispatchLists'
    // input: the dispatch frame it draws every prop model into, the shadow map it reads the
    // z-only path from, and the corona interface RenderPropAndCoronas submits prop coronas
    // through. Nothing else in the image writes this buffer.
    lpPropEntityInputBuffer->SetDispatchFrame(lpDispatchFrame);
    lpPropEntityInputBuffer->SetShadowMap(&mShadowMap);
    lpPropEntityInputBuffer->SetCoronaSubmissionInterface(
        lpWorldInputBuffer->GetCoronaSubmissionInterface());

    // [DIAG] NOT IN THE X360 BINARY. Opt-in one-shot (set BRN_PROP_DIAG): the first frame the
    // prop dispatch input is actually seeded by the console producer. Its absence from a
    // BRN_PROP_DIAG run means this bridge never ran -- which is the state of the tree at the
    // time of writing, because the live frame producer is the PC-local
    // WorldModule::GenerateDispatchListsBringUp (BrnWorldModule.cpp:5167), not the console's
    // WorldModule::GenerateDispatchLists @0x827D1CE8 (BrnWorldModule.cpp:3748, no callers).
    // The getenv latch is evaluated once; a per-frame getenv would be a syscall.
    {
        static bool       sbLoggedSeeded = false;
    }

    // ---- the race-car module (@0x827ABEEC..@0x827ABF34) --------------------
    lpRaceCarInputBuffer->SetDispatchFrame(lpDispatchFrame);
    lpRaceCarInputBuffer->SetCameraInput(lpWorldInputBuffer->GetCameraInput());
    lpRaceCarInputBuffer->SetBlobbyShadowBuffer(lpWorldInputBuffer->GetBlobbyShadowBuffer());
    lpRaceCarInputBuffer->SetCoronaSubmissionInterface(
        lpWorldInputBuffer->GetCoronaSubmissionInterface());
    lpRaceCarInputBuffer->SetShadowMap(&mShadowMap);
}

#undef CGS_ARTIST_FILE

#undef KAC_ARTIST_ACTIONS_TO_WORLD_FILE
