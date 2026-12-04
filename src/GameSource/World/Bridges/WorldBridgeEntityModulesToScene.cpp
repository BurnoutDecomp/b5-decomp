#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/World/BrnWorldModule.h"   // WorldModule: the bridges are its members
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\""../World/Bridges/WorldBridgeEntityModulesToScene.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                                // CGS_ASSERT
#include "GameSource/Physics/PropManager/SharedIO/BrnPropInputInterface.h"        // BrnPhysics::Props::PropInputInterface (Append)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                        // gpDebugPrint ([Q5-restage] diag only)

#include <stdlib.h>                                                               // getenv (BRN_PROP_DIAG, host only)

// WorldModule entity-modules -> scene/physics prepare-phase bridges, reconstructed store-for-store
// from BURNOUT_X360_ARTIST.XEX.
//
// The null tripwires are NON-gating (the X360 falls through after firing the assert). The
// X360-baked d:\p4 file/line pairs are intentionally not reproduced -- CGS_ASSERT stamps
// __FILE__/__LINE__; the X360 source line is noted in a trailing comment. Every function
// tail-forwards the merge call's result, but these bridges are logically void (the returned
// register is an artifact of the tail branch).
//
// FLAG cross-home casts -- ⚠️ NARROWED 2026-08-19 (wave Q5 cluster F3), because as written it
// was no longer true and was being used to justify a cast that is not safe.
// It IS still true for BridgePropModuleToPhysicsModule_Prepare's SOURCE: PropEntityIO::
// OutputBuffer_Prepare exposes its prop-input interface as opaque *Storage, so that merge is
// driven through the named PropInputInterface by reinterpret_cast.
// It is NOT true of the scene-input interfaces any more. RaceCarEntityModuleIO,
// PropEntityIO, WorldEntityIO and TriggerEntityModuleIO all now TYPEDEF their
// SceneInputInterface / SceneInputInterfaceStorage directly to
// CgsSceneManager::SceneManagerIO::InSceneUpdateInterface (BrnRaceCarEntityModuleIO.h:379,
// BrnPropEntityModuleIO.h:211/:334/:453, BrnWorldEntityModuleIO.h:60,
// BrnTriggerEntityModuleIO.h:41), so their getters already return the destination's own type
// and the casts on those legs were no-ops hiding behind a stale justification. They are gone.
// ⭐⭐ NARROWED AGAIN 2026-08-19 (wave Q6 cluster C3). The line that used to stand here said the
// ONE place the storage is really opaque is BrnTrafficIO's buffers, and that all three traffic
// legs must stay parked. That is no longer true either: BrnTrafficEntityModuleIO.h now models
// mSceneInputInterface as the real InSceneUpdateInterface in all three of its buffers -- at +16
// in OutputBuffer_Prepare and OutputBuffer_PreScene, at +11376 in OutputBuffer_PostPhysics --
// each X360-attested by that buffer's own Construct (0x82761740 / 0x82761790 / 0x82761908), each
// Constructed, so all three legs are same-type Appends with no cast. The three park banners are
// replaced by the derivations that unparked them.
// The GENERAL RULE the old text was protecting still stands and is the reason those legs waited:
// a 1-byte / 44-byte span reinterpreted as the 25-queue aggregate makes Append walk foreign
// memory as queue headers, which is the retired PhysicsModuleIO::mPropManagerInputInterface bug
// (below) in the opposite direction. Fix the layout in the owning header; never cast here.

// @ 0x827AB410
void WorldModule::BridgePropModuleToPhysicsModule_Prepare(
    BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
    const BrnWorld::PropEntityIO::OutputBuffer_Prepare* lpPropOutputBuffer_Prepare)
{
    // The X360 checks only the prop output buffer, firing the same tripwire twice (the
    // compiler CSE'd two identical consecutive null-asserts into a single branch on a3).
    CGS_ASSERT_AT(lpPropOutputBuffer_Prepare != 0, "lpPropOutputBuffer_Prepare != NULL", __FILE__, 76);   // :76
    CGS_ASSERT_AT(lpPropOutputBuffer_Prepare != 0, "lpPropOutputBuffer_Prepare != NULL", __FILE__, 77);   // :77

    // asm order: fetch the prop output's prop-input interface first, then the physics
    // prop-manager's, then merge source into destination.
    // ⭐ 2026-08-10 (root-cause wave): the DESTINATION cast is GONE. PhysicsModuleIO::
    // InputBuffer::mPropManagerInputInterface was an `unsigned char[1]` slice and this Append
    // wrote the real ~12 KB interface straight through it and out into mGameActionQueue --
    // latent only because no prop is physically registered yet. The member now holds the real
    // type, so the destination is same-type. (The SOURCE stays a documented cross-home cast:
    // PropEntityIO::OutputBuffer_Prepare still exposes its interface as opaque *Storage.)
    const BrnPhysics::Props::PropInputInterface* lpPropSource =
        reinterpret_cast<const BrnPhysics::Props::PropInputInterface*>(
            lpPropOutputBuffer_Prepare->GetPropInputInterface());
    lpPhysicsModuleInputBuffer->GetPropManagerInputInterface()->Append(lpPropSource);
}

// @ 0x827AB388
void WorldModule::BridgePropModuleToSceneModule_Prepare(
    CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
    const BrnWorld::PropEntityIO::OutputBuffer_Prepare* lpPropOutputBuffer_Prepare)
{
    CGS_ASSERT_AT(lpSceneInputBuffer != 0, "lpSceneInputBuffer != NULL", __FILE__, 58);                   // :58
    CGS_ASSERT_AT(lpPropOutputBuffer_Prepare != 0, "lpPropOutputBuffer_Prepare != NULL", __FILE__, 59);   // :59

    // asm order: fetch the prop output's scene-input interface first, then the scene manager's
    // in-scene-update aggregate, then merge source into destination.
    // (The reinterpret_cast this leg used to carry is dropped: PropEntityIO::
    // OutputBuffer_Prepare::SceneInputInterfaceStorage is a typedef OF
    // CgsSceneManager::SceneManagerIO::InSceneUpdateInterface (BrnPropEntityModuleIO.h:334)
    // and OutputBuffer_Prepare::Construct really Constructs + Clears it
    // (BrnPropEntityModuleIO_OutputBuffer_Prepare.cpp:90), so source and destination are the
    // same type and the cast was a no-op. Behaviour unchanged.)
    lpSceneInputBuffer->GetInSceneUpdateInterface()->Append(
        *lpPropOutputBuffer_Prepare->GetSceneInputInterface());
}

// @ 0x827AB300
void WorldModule::BridgeTrafficModuleToSceneModule_Prepare(
    CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
    const BrnTraffic::BrnTrafficIO::OutputBuffer_Prepare* lpTrafficOutputBuffer_Prepare)
{
    CGS_ASSERT_AT(lpSceneInputBuffer != 0,
        "lpSceneInputBuffer != NULL",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../World/Bridges/WorldBridgeEntityModulesToScene.cpp", 40 /* ARTIST 0x827AB32C */);
    CGS_ASSERT_AT(lpTrafficOutputBuffer_Prepare != 0,
        "lpTrafficOutputBuffer_Prepare != NULL",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../World/Bridges/WorldBridgeEntityModulesToScene.cpp", 41 /* ARTIST 0x827AB350 */);

    // asm order: fetch the traffic output's scene-input interface first, then the scene manager's
    // in-scene-update aggregate, then merge source into destination.
    //
    // ⭐⭐ RESTORED 2026-08-19 (wave Q6 cluster C3), on exactly the terms wave Q5/F3 wrote when it
    // DISARMED this leg. The park read: "RESTORE IN ONE LINE once BrnTrafficEntityModuleIO.h
    // models mSceneInputInterface at +16 as the real InSceneUpdateInterface and
    // OutputBuffer_Prepare::Construct constructs it." Both are done in that header's own TU:
    //   * `typedef CgsSceneManager::SceneManagerIO::InSceneUpdateInterface SceneInputInterface;`
    //     -- X360-attested, not inferred: OutputBuffer_Prepare::Construct @0x82761740 runs
    //     `InSceneUpdateInterface::Construct(this+0x10)` and 16 + 818768 == 818784 == the next
    //     member (mResourceRequestInterface) exactly;
    //   * OutputBuffer_Prepare::Construct is bodied from that same asm and runs the aggregate's
    //     Construct plus the console's paired VariableEventQueue<4096,16> Construct+Clear.
    // So the reinterpret_cast that made this a landmine is GONE -- source and destination are the
    // same type -- and the 25 embedded queue headers are Constructed rather than inherited from
    // the IO stack's previous tenant.
    lpSceneInputBuffer->GetInSceneUpdateInterface()->Append(
        *lpTrafficOutputBuffer_Prepare->GetSceneInputInterface());
}

// @ 0x827AB490 -- the PER-FRAME pre-scene merge: every entity module's staged scene
// updates (adds / removes / position + radius updates) go into the scene manager's
// update input buffer, which SceneManagerModule::UpdateScene then fans out to the
// spatial partition and the overlap generator. This is the hop that puts the world's
// streamed instances into the broad-phase, so the frustum query has something to
// return.
//
// The X360 merge ORDER is traffic -> race car -> world entity -> prop -> trigger.
// ⚠️ CITATION CORRECTED 2026-08-19 (wave Q5 cluster F3): the range this banner used to
// cite for that order, "@0x827AB4F4..0x827AB584", is inside the FIVE null-assert blocks,
// not the merges. The five Append legs are at 0x827AB570 / 0x827AB58C / 0x827AB5A8 /
// 0x827AB5C4 / 0x827AB5E0, each `mr r3,<src> ; bl <src GetSceneInputInterface const> ;
// mr r30,r3 ; mr r3,r31 ; bl InputBuffer_Update::GetInSceneUpdateInterface ; mr r4,r30 ;
// bl InSceneUpdateInterface::Append`, running to the epilogue at 0x827AB5FC.
// The order is reproduced, though the merges are independent per-queue appends.
void WorldModule::BridgeEntityModulesToSceneModule_PreScene(
    CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
    const BrnWorld::TriggerEntityModuleIO::OutputBuffer_PreScene* lpTriggerOutputBuffer_PreScene,
    const BrnTraffic::BrnTrafficIO::OutputBuffer_PreScene* lpTrafficOutputBuffer_PreScene,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PreScene* lpRaceCarOutputBuffer_PreScene,
    const BrnWorld::PropEntityIO::OutputBuffer_PreScene* lpPropOutputBuffer_PreScene,
    const BrnWorld::WorldEntityIO::OutputBuffer_PreScene* lpWorldEntityOutputBuffer_PreScene)
{
    CGS_ASSERT_AT(lpSceneInputBuffer != 0, "lpSceneModuleInputBuffer != NULL", __FILE__, 98);                       // :98
    CGS_ASSERT_AT(lpTriggerOutputBuffer_PreScene != 0, "lpTriggerOutputBuffer_PreScene != NULL", __FILE__, 99);     // :99
    CGS_ASSERT_AT(lpRaceCarOutputBuffer_PreScene != 0, "lpRaceCarOutputBuffer_PreScene != NULL", __FILE__, 100);     // :100
    CGS_ASSERT_AT(lpPropOutputBuffer_PreScene != 0, "lpPropOutputBuffer_PreScene != NULL", __FILE__, 101);           // :101
    CGS_ASSERT_AT(lpWorldEntityOutputBuffer_PreScene != 0, "lpWorldOutputBuffer_PreScene != NULL", __FILE__, 102);   // :102

    typedef CgsSceneManager::SceneManagerIO::InSceneUpdateInterface InSceneUpdateInterface;
    InSceneUpdateInterface* lpScene = lpSceneInputBuffer->GetInSceneUpdateInterface();

    // ---- LEG 1/5: TRAFFIC (0x827AB570, `mr r3,r25 ; bl sub_8279FD58`) -------------------
    // The getter is BrnTrafficIO::OutputBuffer_PreScene::GetSceneInputInterface() const
    // (read-lock, baked BrnTrafficEntityModuleIO.h line 186, returns this+16).
    // mSceneInputInterface is the real InSceneUpdateInterface at +16 (X360-attested by
    // OutputBuffer_PreScene::Construct @0x82761790's `InSceneUpdateInterface::Construct(this+0x10)`
    // leg), the 544-byte traffic->race-car block follows at +818784 == 16 + 818768, and the
    // +63424 accessor 0x827A00B0 was re-homed to OutputBuffer_PostScene where its baked line
    // (262) says it belongs. Source and destination are the same type: no cast in this leg.
    // Producer side: TrafficEntityModule::PreSceneUpdate (BrnTrafficEntityModule.cpp).
    lpScene->Append(*lpTrafficOutputBuffer_PreScene->GetSceneInputInterface());

    // ---- LEG 2/5: RACE CAR (0x827AB58C, `mr r3,r28 ; bl sub_8279D458`) ------------------
    // OutputBuffer_PreScene::mSceneInputInterface is the real InSceneUpdateInterface, it IS
    // Constructed (the +142192 leg of OutputBuffer_PreScene::Construct), and the const
    // read-lock accessor is bodied in BrnRaceCarEntityModuleIO.cpp.
    // ActiveRaceCar::RemoveFromScene posts into this copy of the interface, so the ghost-car
    // removals only reach the broad phase through this leg.
    lpScene->Append(*lpRaceCarOutputBuffer_PreScene->GetSceneInputInterface());

    // ---- LEG 3/5: WORLD ENTITY (0x827AB5A8, `mr r3,r26 ; bl 0x827A2938`) ---------------
    // (The reinterpret_cast this leg used to carry is gone: WorldEntityIO::SceneInputInterface
    // is a typedef OF CgsSceneManager::SceneManagerIO::InSceneUpdateInterface
    // (BrnWorldEntityModuleIO.h:60), so the getter already returns the destination's own type
    // and the cast was a no-op whose banner justification -- "exposed as opaque *Storage by
    // its own home" -- had gone stale.)
    lpScene->Append(*lpWorldEntityOutputBuffer_PreScene->GetSceneInputInterface());

    // ---- LEG 4/5: PROP (0x827AB5C4, `mr r3,r27 ; bl sub_827A18C8`) ---------------------
    // PropZoneManager::LoadProp -> PropCellManager::AddPropToScene stages a real
    // AddEntity/AddDynamicVolume per spawned prop into this very interface; the interface is
    // the real InSceneUpdateInterface, Constructed by OutputBuffer_PreScene::Construct, and its
    // const read-lock getter is bodied. Without this leg nothing the prop module stages
    // reaches the broad phase, so the frustum query can never return a prop entity for the
    // render list ("[props-gdl] visible=0").
    // (Cast dropped for the same reason as the world-entity leg: PropEntityIO::
    // OutputBuffer_PreScene::SceneInputInterfaceStorage is a typedef of the real aggregate,
    // BrnPropEntityModuleIO.h:211.)
    lpScene->Append(*lpPropOutputBuffer_PreScene->GetSceneInputInterface());

    // ---- LEG 5/5: TRIGGER (0x827AB5E0, `mr r3,r29 ; bl 0x827A31C8`) --------------------
    // TriggerEntityModuleIO::OutputBuffer_PreScene::mSceneInputInterface is the real
    // aggregate (BrnTriggerEntityModuleIO.h:41 typedef), OutputBuffer_PreScene::Construct
    // Constructs it (BrnTriggerEntityModuleIO.cpp:29), and the const read-lock accessor is
    // bodied in BrnTriggerEntityModuleIO_Accessors.cpp.
    // Producer: TriggerEntityModule::PreSceneUpdate -> ProcessAddTriggerEvents stages
    // AddDynamicVolume + AddEntity + AddVolumeInstance per trigger, bounded by
    // KU_MAX_TRIGGERS == 512 (well inside mAddEntityQueue's 5120 / mAddDynamicVolumeQueue's
    // 1280).
    lpScene->Append(*lpTriggerOutputBuffer_PreScene->GetSceneInputInterface());
}

// @ 0x827AB608 -- the post-physics restage (traffic -> race car -> prop -> world
// entity): the position/radius updates the physics step produced, merged into the
// same scene update input.
//
// ⭐⭐ THIS IS THE HOP THE PLAYER'S CAR REACHES THE BROAD PHASE THROUGH.
// ActiveRaceCar::AddToScene / AddToCollision / RaceCarEntityModule::GenerateSceneUpdateEvents
// stage AddEntity / AddDynamicVolume / AddVolumeInstance / AddForCollision /
// SetVolumeInstanceTransform into RaceCarEntityModuleIO::OutputBuffer_PostPhysics::
// mSceneInputInterface every frame, and only this bridge appends them into
// SceneManagerIO::InputBuffer_Update -- without it the car has no volume instance, so no
// car-vs-prop pair can exist however good the sweeper is.
//
// The four merges are at 0x827AB6C0 (traffic) / 0x827AB6DC (race car) / 0x827AB6F8 (prop) /
// 0x827AB714 (world entity), each the same seven-instruction shape as the pre-scene bridge's,
// running to the epilogue at 0x827AB730. Note the console asserts only FOUR of the five
// pointers (:243/:244/:245/:246) -- there is no world-entity tripwire -- which is reproduced.
void WorldModule::BridgeEntityModulesToScene_PostPhysics(
    CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer,
    const BrnTraffic::BrnTrafficIO::OutputBuffer_PostPhysics* lpTrafficOutputBuffer_PostPhysics,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostPhysics* lpRaceCarOutputBuffer_PostPhysics,
    const BrnWorld::PropEntityIO::OutputBuffer_PostPhysics* lpPropOutputBuffer_PostPhysics,
    const BrnWorld::WorldEntityIO::OutputBuffer_PostPhysics* lpWorldEntityOutputBuffer_PostPhysics)
{
    CGS_ASSERT_AT(lpSceneInputBuffer != 0, "lpSceneModuleInputBuffer != NULL", __FILE__, 243);                            // :243
    CGS_ASSERT_AT(lpTrafficOutputBuffer_PostPhysics != 0, "lpTrafficOutputBuffer_PostPhysics != NULL", __FILE__, 244);    // :244
    CGS_ASSERT_AT(lpRaceCarOutputBuffer_PostPhysics != 0, "lpRaceCarOutputBuffer_PostPhysics != NULL", __FILE__, 245);    // :245
    CGS_ASSERT_AT(lpPropOutputBuffer_PostPhysics != 0, "lpPropOutputBuffer_PostPhysics != NULL", __FILE__, 246);          // :246

    typedef CgsSceneManager::SceneManagerIO::InSceneUpdateInterface InSceneUpdateInterface;
    InSceneUpdateInterface* lpScene = lpSceneInputBuffer->GetInSceneUpdateInterface();

    // ---- LEG 1/4: TRAFFIC (0x827AB6C0, `mr r3,r29 ; bl sub_827A0C20`) ------------------
    // ⭐⭐ RESTORED 2026-08-19 (wave Q6 cluster C3), on the exact terms wave Q5/F3's park set out.
    // sub_827A0C20 is BrnTrafficIO::OutputBuffer_PostPhysics::GetSceneInputInterface() const --
    // read-lock, baked BrnTrafficEntityModuleIO.h line 0x199 == 409, epilogue
    // `addi r3,r28,0x2C70` == this + 11376. The tree modelled mSceneInputInterface at +834784 as
    // a 44-byte span (from 0x827A0B78, baked 406) because DecFIGS declares GetSceneInputInterface
    // at :402 and this header runs a uniform +4 line skew. The X360 header carries one accessor
    // pair DecFIGS lacks, which displaces every later slot by one; the buffer's own
    // Construct @0x82761908 (recovered this cluster by targeted headless IDA -- 0x82761908 has no
    // per-address JSON) settles it by calling InSceneUpdateInterface::Construct(this+0x2C70), and
    // 11376 + 818768 == 830144 == the next member EXACTLY.
    // The buffer is relaid out from that Construct in its own header, so this is now a same-type
    // Append over a Constructed aggregate -- no cast, no 44-byte reinterpretation.
    // STILL A NO-OP TODAY (nothing traffic-side stages scene updates on this build), but LIVE.
    lpScene->Append(*lpTrafficOutputBuffer_PostPhysics->GetSceneInputInterface());

    // ---- LEG 2/4: RACE CAR (0x827AB6DC, `mr r3,r28 ; bl sub_8279E5D0`) -----------------
    // ⭐ THE LEG THIS WHOLE CLUSTER EXISTS FOR. The const read-lock accessor is bodied this
    // cluster (BrnRaceCarEntityModuleIO.cpp, from sub_8279E5D0's own asm: read-lock bit 4,
    // baked line 575, returns this+8224 == the offset OutputBuffer_PostPhysics::Construct
    // names for its InSceneUpdateInterface::Construct leg).
    {
        const InSceneUpdateInterface& lrRaceCarScene =
            *lpRaceCarOutputBuffer_PostPhysics->GetSceneInputInterface();

        // [DIAG] NOT IN THE X360 BINARY. Opt-in wave-Q5 bring-up probe: set BRN_PROP_DIAG to
        // answer "does the player's car actually reach the scene's update input, and with
        // what?". Read off the SOURCE interface immediately before the Append, so the numbers
        // are exactly what this leg is about to hand the scene manager.
        // Fires at most TWICE: once on the very first restage (which proves the leg runs at
        // all -- expect all zeros) and once on the first restage carrying a non-empty payload
        // (which proves ActiveRaceCar::AddToScene's four posts arrived). If the second line
        // never appears, the fault is upstream in the car's own registration, NOT here.
        // The getenv latch is evaluated once: a per-frame getenv would be a per-frame syscall.
        {
            static bool       sbLoggedAny = false;
            static bool       sbLoggedNonEmpty = false;
        }

        lpScene->Append( lrRaceCarScene );
    }

    // ---- LEG 3/4: PROP (0x827AB6F8, `mr r3,r27 ; bl sub_827A1CB8`) ---------------------
    // RESTORED 2026-09-07 (b5-decomp#2, props sent flying). The park that stood here waited
    // for the const read-lock accessor PropEntityIO::OutputBuffer_PostPhysics::
    // GetSceneInputInterface() const; it has since been declared and bodied
    // (BrnPropEntityModuleIO_OutputBuffer_PostPhysics.cpp), and Construct builds the interface,
    // so the leg is the same one-line merge as its three siblings.
    //
    // WHY IT WAS LOAD-BEARING: this is the ONLY route by which a prop that the physics step
    // moved reaches the scene. PropZoneManager::UpdateInstance stages SetEntityPosition and,
    // for props in contact generation, one SetVolumeInstanceTransform per volume into THIS
    // buffer's scene interface every frame the prop is updated. With the leg dropped, every
    // physical prop's collision volume stayed at its spawn pose while its rigid body moved
    // away, so a car resting against a lamppost kept 'penetrating' the stale volume and the
    // solver's positional correction shoved the body out by the full penetration again every
    // frame (measured: two contacts, 0.31 m each, identical contact points frame after frame
    // while the centre of mass had already moved 2 m) -- a prop pushed at walking pace at
    // ~15 m/s, and a prop hit at speed carried until it left at the 27 m/s clamp.
    lpScene->Append( *lpPropOutputBuffer_PostPhysics->GetSceneInputInterface() );

    // ---- LEG 4/4: WORLD ENTITY (0x827AB714, `mr r3,r26 ; bl sub_827A2F20`) -------------
    // ⭐ RESTORED 2026-08-19 (wave Q5 cluster F3), and the FLAG that parked it was WRONG,
    // not merely stale. It said this getter "guards on the WRITE lock and this bridge runs
    // with the buffer read-locked (the X360 orders its locks differently across the
    // post-physics spine)". The console emits BOTH overloads for this member -- the writer
    // 0x822BA960 (bit 3) and the reader sub_827A2F20 (bit 4, baked BrnWorldEntityModuleIO.h
    // line 251, returns this+0x1020 == 4128) -- and the bridge calls the reader. Only the writer had
    // ever been modelled; there is no lock-order divergence. The const overload is added +
    // bodied this cluster in the world-entity IO TU.
    lpScene->Append( *lpWorldEntityOutputBuffer_PostPhysics->GetSceneInputInterface() );
}


#undef CGS_ARTIST_FILE

// ---------------------------------------------------------------------------
// WorldModule::BridgeTriggerModuleToSceneModule_PostScene
//
// The trigger module's post-scene query staging. The trigger module posts its
// line queries into a VARIABLE event queue (heterogeneous, records tagged with a
// type id); the scene manager wants them in its TYPED fine-line-test queue. So
// this bridge cannot be a queue Append -- it walks the source record by record
// and re-adds each one.
//
// The loop guard is the record POINTER, not the type id: a type id of 0 still
// iterates, a null record ends the walk. Both asserts, and the "Invalid event type."
// arm, are non-gating -- the walk continues either way.
//
// The record is reinterpreted rather than cast through a hierarchy: the variable
// queue hands back a pointer into its own packed byte buffer and the scene-manager
// query element is an unrelated type -- the sanctioned external-byte-stream case.
// The literal 5 is the console's compare immediate, left a literal on purpose: it is
// the record id the trigger producer stamps, and the scene manager's query-result
// enumeration's 5 is a COUNT, so naming it after that would be invention.
// ---------------------------------------------------------------------------
void WorldModule::BridgeTriggerModuleToSceneModule_PostScene(
    CgsSceneManager::SceneManagerIO::InputBuffer_Query* lpSceneQueryInput,
    const BrnWorld::TriggerEntityModuleIO::OutputBuffer_PostScene* lpTriggerOutputBuffer_PostScene)
{
    CGS_ASSERT(lpSceneQueryInput != 0, "lpSceneModuleInputBuffer != NULL");
    CGS_ASSERT(lpTriggerOutputBuffer_PostScene != 0, "lpTriggerOutput_PostScene != NULL");

    const BrnWorld::TriggerEntityModuleIO::SceneFineQueryQueue* lpTriggerQueries =
        lpTriggerOutputBuffer_PostScene->GetSceneFineQueryQueue();

    const CgsModule::Event* lpEvent = 0;
    s32                     liSize  = 0;

    s32 liType = lpTriggerQueries->GetFirstEvent(&lpEvent, &liSize);
    while (lpEvent != 0)
    {
        if (liType == 5)   // the trigger module's fine line-test record id
        {
            const CgsSceneManager::SceneManagerIO::InEventLineTestFine* lpQuery =
                reinterpret_cast<const CgsSceneManager::SceneManagerIO::InEventLineTestFine*>(lpEvent);

            lpSceneQueryInput->GetFineLineTestQueue()->AddEvent(*lpQuery);
        }
        else
        {
            // Non-gating on the console: it fires and then falls into the next step.
            CGS_FAIL("Invalid event type.");
        }

        liType = lpTriggerQueries->GetNextEvent(lpEvent, &lpEvent, &liSize);
    }
}

// ---------------------------------------------------------------------------
// WorldModule::BridgeRaceCarModuleToSceneModule_PostScene
//
// Two merges, in the console's order: the race car's coarse query queue into the
// scene query input buffer's coarse queue, then its fine line-test queue into the
// matching typed fine queue. Each leg is source getter (read-lock) then destination
// getter (write-lock) then the queue's own Append -- the coarse pair are the same
// variable-event-queue instantiation, the fine pair the same typed event queue.
//
// Both null tripwires are the console's and both are NON-gating: it fires and falls
// through into the transfer.
//
// The coarse source DERIVES from the shared variable-event-queue instantiation
// (InCoarseQueryQueue<16384> adds only enqueue helpers), so it is bound to the base
// reference explicitly rather than deduced through the derived type -- the same
// binding the landed BridgeRaceCarEntityInfoToOutput_PrePhysics needs.
// ---------------------------------------------------------------------------
void WorldModule::BridgeRaceCarModuleToSceneModule_PostScene(
    CgsSceneManager::SceneManagerIO::InputBuffer_Query* lpSceneQueryInput,
    const BrnWorld::RaceCarEntityModuleIO::OutputBuffer_PostScene* lpRaceCarOutputBuffer_PostScene)
{
    CGS_ASSERT_AT(lpSceneQueryInput != 0, "lpSceneModuleInputBuffer != NULL", __FILE__, 123);                    // :123
    CGS_ASSERT_AT(lpRaceCarOutputBuffer_PostScene != 0, "lpRaceCarOutputBuffer_PostScene != NULL", __FILE__, 124); // :124

    const CgsModule::VariableEventQueue<16384, 16>& lrCoarseSource =
        *lpRaceCarOutputBuffer_PostScene->GetSceneCoarseQueryQueue();
    lpSceneQueryInput->GetCoarseQueryQueue()->Append(lrCoarseSource);

    lpSceneQueryInput->GetFineLineTestQueue()->Append(
        *lpRaceCarOutputBuffer_PostScene->GetSceneFineLineTestQueue());
}

// ---------------------------------------------------------------------------
// WorldModule::BridgeTrafficModuleToSceneModule_PostScene
//
// The traffic module's half of the same staging, coarse queue only: its post-scene
// output buffer carries no fine line-test queue, so there is one merge and one
// tripwire. The console asserts the DESTINATION only -- there is no compare on the
// traffic output buffer at all, and the assert that is there is non-gating.
// ---------------------------------------------------------------------------
void WorldModule::BridgeTrafficModuleToSceneModule_PostScene(
    CgsSceneManager::SceneManagerIO::InputBuffer_Query* lpSceneQueryInput,
    const BrnTraffic::BrnTrafficIO::OutputBuffer_PostScene* lpTrafficOutputBuffer_PostScene)
{
    CGS_ASSERT_AT(lpSceneQueryInput != 0, "lpSceneModuleInputBuffer != NULL", __FILE__, 144);   // :144

    const CgsModule::VariableEventQueue<16384, 16>& lrCoarseSource =
        *lpTrafficOutputBuffer_PostScene->GetSceneCoarseQueryQueue();

    lpSceneQueryInput->GetCoarseQueryQueue()->Append(lrCoarseSource);
}
