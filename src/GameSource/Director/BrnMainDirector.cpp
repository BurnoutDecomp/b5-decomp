// ============================================================================
// GameSource/Director/BrnMainDirector.cpp
//
// BrnDirector::MainDirector -- the top-level cinematic camera director. Compilation
// home for the 21-function MainDirector class TU. The ENGINE source path the X360
// asserts quote is "..\..\..\GameSource\Director/BrnMainDirector.cpp", so this file
// mirrors it.
//
// ⚠️ LAYOUT: this TU was rewritten by the BehaviourManager wave together with its header.
// MainDirector is NO LONGER a console-sized opaque buffer addressed at CONSOLE byte offsets
// through a char* view -- that model could not host x64-width sub-objects (see the header's
// LAYOUT MODEL banner) and is what forced the previous wave to hold ICEWrapper::Construct
// and Arbitrator::Construct back. Every field is now a NAMED member; the `+0xNNNNN` console
// offsets quoted throughout are PROVENANCE for the member's identity, never an index.
//
// BODIED here (faithfully reconstructed from the X360 asm):
//   * MainDirector()  -- ctor
//   * Construct()     -- the runtime build, incl. the BehaviourManager + Arbitrator that the
//                        previous wave had to hold back
//   * Prepare()       -- the staged PREPARE machine, incl. the BehaviourManager stage
//   * Release()       -- the staged RELEASE machine
//   * Destruct()      -- the four pool resets + the collision-generator / ICE teardown
//   * GetLivePlayerCarIndex() -- the shared player-car predicate both entry points inline
//   * PreSceneQueryUpdate()   -- the whole-body guard (its guarded steps stay gated)
//   * Update()        -- the prologue, the no-player path, the arbitrator leg of the
//                        gameplay middle, and the whole publish tail
//   * UpdateArbitrator() + BuildArbStateSharedInfo() -- the per-frame arbitrator context
//   * ProcessInputQueue()     -- the game-action queue drain (junkyard/car-select arms plus
//                                the mode-lifecycle arms that drive the event-state journal)
//   * PostGuiUpdate()         -- every leg whose destination is a GameState field
//   * HandlePrepareForModeAction() -- the event-entry push (PRE_INTRO + meEventType)
//
// DECLARATION-ONLY + FLAGGED (in the header): UpdateICE / UpdateAttribSys /
// UpdateCameraBehaviours* / ProcessNewVehicleEvents / CalcTrafficLightSpace.
// UpdateDebugPrinters, UpdateDebugInfo, and DebugDisplayCurrentCamera are bodied below.
// Each indexes a NOT-HOMED aggregate, paraphrases a VMX pipeline, or depends on un-dumped
// rodata.
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/BrnMainDirector.cpp"
#include "GameSource/Director/BrnMainDirector.h"
#include "SDKs/EA/GameTalk/GameTalk.h"                              // EA::GameTalk::GameTalkManager (Prepare stage 0)
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h" // CgsCore::SPrintf
#include "GameSource/Director/Camera/Behaviours/Behaviour.h" // Camera behavior debug names
#include "GameSource/Director/Camera/BrnCollisionPolicy.h"          // Camera::CollisionPolicySharedInfo (the scene-query pair)
#include "GameSource/Gui/Events/BrnGuiPFXEvents.h"                  // BrnGui::GuiPFXHookEnumeration (the 501 record PostGuiUpdate consumes)

#include "GameSource/Director/DirectorModule/BrnDirectorInputOutput.h" // BrnDirector::DirectorInputOutput
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIO.h"    // DirectorIO::InputBuffer
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIOOutputBuffer.hpp" // DirectorIO::OutputBuffer
#include "GameSource/Director/DirectorModule/BrnDirectorModuleDebugCompononent.h" // BrnDirector::DebugComponent
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorState.h" // ArbStateSharedInfo
#include "GameSource/Director/BrnDirectorResourceManager.h"            // BrnDirector::DirectorResourceManager
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h" // CgsSystem::TimerStatus
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                     // CGS_ASSERT
#include "SDKs/Packages/ICE/ICECameraSpaceHandler.hpp"                 // ICE::CameraSpaceHandler
                                                                       //   (UpdateCameraBehavioursPostScene
                                                                       //    stages one per frame)
// -- ProcessNewVehicleEvents / UpdateAttribSys: the car's authored camera attribs ----------
#include "GameSource/Director/SharedIO/BrnDirectorVehicleInputInterface.h"   // NewVehicleEvent queue
#include "GameSource/Director/MomentController/BrnMomentSharedInfo.h"      // MomentSharedInfo (UpdateMoments)
#include "GameSource/AttribSys/Generated/classes/burnoutcarasset.h"          // Attrib::Gen::burnoutcarasset
#include "GameSource/AttribSys/Generated/classes/camerabumperbehaviour.h"    // Attrib::Gen::camerabumperbehaviour
#include "GameSource/AttribSys/Generated/classes/cameraexternalbehaviour.h"  // Attrib::Gen::cameraexternalbehaviour

// -- the event-state journal legs: the game-action records they read, and the traffic-light
//    lookup the prepare-for-mode arm resolves the event's junction logic box through ----------
#include "GameSource/GameState/BrnGameActions.h"                   // the mode-lifecycle records
#include "GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoring.h" // BrnGameState::StuntInfo (case 132's record)
#include <cstddef>   // offsetof (the alignas(16) records read by console offset)
#include "GameSource/Director/Utils/BrnDirectorWorldMap.h"         // WorldMap::GetTrafficData
#include "SharedClasses/Traffic/BrnTrafficDataResourceType.h"      // GetJunctionLogicBoxForTrafficLight
#include "SharedClasses/Traffic/Junctions/BrnJunctionLogicBox.h"   // JunctionLogicBox::GetNumLights / GetLight (CalcTrafficLightSpace)

#include <cmath>
#include <cfloat>
#include <cstring>   // std::memcpy (the game actions' packed CgsID / word payloads)

// FLAG: CgsSceneManager::CgsCollision::BaseCollisionGenerator has no reconstructed home
//   layout yet (the committed CgsSceneManagerModule.h forward-declares it only). Destruct /
//   Release / Prepare call its Destruct() on the embedded CgsGraphics::Camera / collision-
//   generator object; declared here as a minimal external with just that member so the call
//   compiles. Replace with the real home when the collision-generator TU lands.
namespace CgsSceneManager { namespace CgsCollision {
    struct BaseCollisionGenerator { void Destruct(); };
} }

namespace BrnDirector
{
    namespace
    {

        // ⭐ The FLOOR MainDirector::Update clamps the camera's requested sim time scale to
        // before publishing it as the sim timer's multiplier (`fsel f1, f13, f31, f0` with
        // f0 == flt_8200CE04, @0x8227513C..0x82275144). A camera may not slow the simulation
        // below 1/200 of real time.
        // ⚠️ THIS IS A READ VALUE, NOT A PLACEHOLDER. Hex-Rays renders it 0.0049999999, which
        // is the exact decimal expansion of the IEEE-754 f32 0x3BA3D70A -- i.e. it is the
        // literal that is in .rdata, printed at double precision, not a decompiler guess.
        const f32 KF_MINIMUM_SIM_TIME_SCALE = 0.005f;   // flt_8200CE04

        // The game-camera blend's gate (Update @0x822749D8: `fcmpu f0, f29` with f29 = flt_82001CC0 ==
        // 0x00000000, loaded @0x822743B4): a blend above it runs the interpolation controller.
        const f32 KF_GAME_CAMERA_BLEND_OFF = 0.0f;

        // The event-win screen effect (Update @0x82274524..0x82274554): a frame camera whose requested
        // post-FX id is 578869 (`lis r11, 8 ; ori r11, r11, 0xD535 ; cmplw`) asks for this GUI hook
        // ("Event_Win(50)", the image string at 0x8200401C) at this blend (flt_82004018 == 0x3F400000).
        const u32   KU_EVENT_WIN_POSTFX_ID  = 0x8D535u;
        const char* const KPC_EVENT_WIN_HOOK = "Event_Win(50)";
        const f32   KF_EVENT_WIN_HOOK_BLEND = 0.75f;

        // The crash window ProcessInputQueue reloads GameState::mfCrashTimeRemaining to on
        // every frame the player's car is NOT crashing (X360 @0x822372F8, the `else` of the
        // mbCrashActive leg). ArbStateCrashing::Update compares what is left of it against 1.0
        // to decide whether the director may still cut to a different camera, so it is the
        // "how long a crash is allowed to run before we stop re-framing it" budget.
        const f32 KF_CRASH_TIME_WINDOW = 6.0f;

        // The record ProcessInputQueue case 42 (E_ACTION_IMPACT_TIME_START) reads: DWARF
        // BrnGameActions.h:1662 ImpactTimeStartAction {f32 mfTimestepMultiplier; bool
        // mbDoForceAdditiveAftertouch; bool mbEnteringShowtime;}, 8 bytes on the wire (the
        // producer, GameStateModule::UpdateRoadRulesManager, posts `li r6,8` @0x823814FC).
        // TU-LOCAL MIRROR: the record's home is GameSource/GameState/BrnGameActions.h, which this
        // lane does not own and which carries no ImpactTimeStartAction yet (the producer keeps
        // its own TU-local ImpactTimeStartActionRecord, GameStateModule_RoadRules.cpp:72, the same
        // 8 bytes under provisional names). The director reads ONE field: `lfs f0, 0(r30)`
        // @0x82237E68. Replace with the header's type when it lands there.
        struct ImpactTimeStartActionRecord
        {
            f32  mfTimestepMultiplier;          // +0x00  DWARF :1665
            bool mbDoForceAdditiveAftertouch;   // +0x04  DWARF :1666
            bool mbEnteringShowtime;            // +0x05  DWARF :1667
        };
        CGS_STATIC_ASSERT((sizeof(ImpactTimeStartActionRecord) == 8),
                      "X360 UpdateRoadRulesManager posts action 42 with size 8");

        // Action 223's record, E_ACTION_CAR_ADDITION_PRESENTATION_START (DWARF 215): a TU-local
        // mirror of the DWARF's CarAdditionPresentationStartAction (BrnGameActions.h:4208..4220),
        // which this build's BrnGameActions.h (a GameState-side header) does not carry. The console
        // reads the three members ProcessInputQueue needs at +0x10 / +0x14 / +0x18 (0x82238278..
        // 0x822382A8), which the DWARF member order puts exactly there after the two CgsIDs.
        struct CarAdditionPresentationStartActionRecord
        {
            CgsID               mRivalID;                  // +0x00  DWARF :4212
            CgsID               mCarID;                    // +0x08  DWARF :4213
            EGlobalRaceCarIndex meAddedCarGlobalIndex;     // +0x10  DWARF :4214
            f32                 mfPresentationDuration;    // +0x14  DWARF :4217
            bool                mbDoCamera;                // +0x18  DWARF :4220
        };
        CGS_STATIC_ASSERT((offsetof(CarAdditionPresentationStartActionRecord, meAddedCarGlobalIndex) == 0x10 &&
                      offsetof(CarAdditionPresentationStartActionRecord, mfPresentationDuration) == 0x14 &&
                      offsetof(CarAdditionPresentationStartActionRecord, mbDoCamera) == 0x18),
                      "the console reads action 223's global index / duration / camera flag at +0x10 / +0x14 / +0x18");


        // The collision-generator view of an embedded aggregate. Takes a NAMED member's
        // address (never an offset into this class's storage) -- the X360 tears the embedded
        // CgsGraphics::Camera down through BaseCollisionGenerator::Destruct because on this
        // build they are one object.
        inline CgsSceneManager::CgsCollision::BaseCollisionGenerator* lpAsCollisionGenerator(void* lpObject)
        {
            return reinterpret_cast<CgsSceneManager::CgsCollision::BaseCollisionGenerator*>(lpObject);
        }
    }

    // ARTIST 0x827E4AB8 holds the members' own constructors only.
    MainDirector::MainDirector()
    {
    }

    // ------------------------------------------------------------------------
    // Construct (ARTIST 0x8225B448; PS3 DirectorModule::Construct, BrnDirectorModule.cpp:42)
    // ------------------------------------------------------------------------
    void MainDirector::Construct(DirectorResourceManager* lpDirectorResourceManager, f32 lDisplayAspectRatio)
    {
        miPrepareStage       = 0;
        miReleaseStage       = 5;
        mfDisplayAspectRatio = lDisplayAspectRatio;

        mDirectorDevTools.Construct(this, lpDirectorResourceManager);

        mCgsCamera.Construct();
        mCgsCamera.SetAspectRatio(mfDisplayAspectRatio);

        mLastCamera.Construct();
        mAllVehicleData.Construct();
        mEffectInterface.Construct();
        mBehaviourManager.Construct();
        mBehaviourManager.SetDirectorResourceManager(lpDirectorResourceManager);
        mMomentController.Construct();
        mArbitrator.Construct();
        mRandom.Construct();
        mRotationController.Construct();
        mSphericalRotationController.Construct();
        mCameraFinaliser.Construct(lpDirectorResourceManager);
        mShotSelector.Construct(lpDirectorResourceManager);
        mICEWrapper.Construct();
        maGameState.Clear();
        mCameraInterpolationController.Construct();
        mDebugLog.Construct();
        mDefaultDebugPrinter.Construct();
        mBehaviourDebugPrinter.Construct();
        mMomentDebugPrinter.Construct();
        mBehaviourDebugPrinter.SetDisabled();
        mDefaultDebugPrinter.SetDisabled();
        mMomentDebugPrinter.SetDisabled();

        mbDebugAssertNoIllegalSlomo          = false;
        mbShowDebugCameraNames               = true;
        miForcedCameraCarIndex               = -1;
        mbShowAllCameraNames                 = false;
        mbDisableAftertouchCamera            = false;
        mbAlwaysSuperWide                    = false;
        mbForceNextWorldCrashToBeFastTopDown = true;
        mbDisableDOF                         = false;
        mbForceSloMoNotAllowed               = false;
        mbForceSuperSloMoInCrashes           = false;
        mbShowWorldMapDebug                  = false;
        mbForceCutsceneBarsOn                = false;
        mbRequestEffectsEnumeration          = false;
        mbAllowJumpMoment                    = false;
        mbAllowStuntMoment                   = true;
        mbAllowHardStopMoment                = true;
        mbWaitingForOnlinePostEventFinish    = false;
        mbSavedPrepareForModeAction          = false;
        mbShowCameraStateFlags               = false;
        mfDisplayAspectRatio                 = lDisplayAspectRatio;
        mbDebugZeroTimestep                  = false;
        mbDebugSingleTimestep                = false;
        mbDebugTestFinishLines               = false;
        mbDebugForceEventStateToActive       = false;
        mbUseIceWrapperCamera                = false;
    }

    // ------------------------------------------------------------------------
    // Prepare  @ 0x8224FB38
    //
    // The staged PREPARE state machine DirectorModule::Prepare pumps at its own stage 4. The
    // stage word selects the entry case; the cases fall through, so one call advances as far
    // as it can:
    //
    //   0 -> tear the collision generator down, then register the dev-tools GameTalk message
    //        handler under the name "Camera", and zero the dev-tools head word
    //   1 -> zero the frame counter (+0x121A0-ish, inside the shot block)
    //   2 -> ICEWrapper::Prepare
    //   4 -> Camera::BehaviourManager::Prepare
    //   5 -> MomentController::Prepare (inlined): the moment pool's free queue refilled 19..0,
    //        count 20, occupancy word (+0x1CAB8) cleared
    //   6 -> (empty)
    //   7 -> done: clear the stage counter, report success
    // (there is deliberately NO case 3 in the X360 jump table -- reproduced.)
    //
    // Any sub-Prepare returning false reports false without advancing; the framework retries.
    // An out-of-range stage asserts (BrnMainDirector.cpp:224).
    //
    // ⭐ STAGE 4 IS NOW REAL. It was the wave-1 "THE blocker" gate on the (mistaken) grounds
    // that BehaviourManager had no layout; the layout has been committed since d5612215 and
    // BehaviourManager::Prepare @0x8223DBE0 is now bodied, so the three behaviour pools get
    // their free queues and the manager is genuinely ready to allocate behaviours.
    //
    // ⭐ STAGE 5 IS NOW REAL TOO, and it is NOT a behaviour-manager table. +117344/+117424/
    // +117432 sit BEFORE MomentParameterBank (+117440) and nowhere near the manager (+117520):
    // the 20-entry descending seed + count + head is a pool free-queue refill, i.e. the
    // moment-bucket pool's. Written through this class's three named fields.
    //
    // ⚠️ ONE DOCUMENTED QUIET GATE REMAINS: stage 0's GameTalk registration --
    //   EA::GameTalk::GameTalkManager has no reconstructed home. CONSEQUENCE: the "Camera"
    //   dev-tools commands (Start/StopRenderMetrics, the ICE editor hooks) are not reachable
    //   from GameTalk. Nothing in the game path uses them.
    //   DELETE-WHEN: the GameTalk manager is homed.
    // ------------------------------------------------------------------------
    bool MainDirector::Prepare(DirectorIO::OutputBuffer* lpOutputBuffer,
                               const BrnResource::GameDataIO::AllocatorList* lpAllocatorList,
                               const DirectorResourceManager* lpResourceManager)
    {
        switch (miPrepareStage)
        {
        case 0:
            lpAsCollisionGenerator(&mCgsCamera)->Destruct();
            mDirectorDevTools.Prepare();   // inlined, 0x8224FBB0..0x8224FBD0; it cannot fail
            // fall through
        case 1:
            miPrepareStage = 1;
            // The inlined ShotSelector::Prepare (PS3 @0x15000): `stwx r28(=0), r31, 0x12454`
            // @0x8224FBE4 -- the selector's use clock miCurrentTimeID, NOT a frame counter at +0x121A0
            // as this line used to say. The console ignores its `return true`.
            mShotSelector.Prepare();
            // fall through
        case 2:
            miPrepareStage = 2;
            // The wrapper pumps its own ICE resource acquisition through the director output
            // buffer, forwarding the prepare arg and the module's resource manager.
            if (!mICEWrapper.Prepare(lpOutputBuffer, lpAllocatorList, lpResourceManager))
                return false;
            // fall through
        case 4:
            miPrepareStage = 4;
            if (!mBehaviourManager.Prepare())
                return false;
            // fall through
        case 5:
            miPrepareStage = 5;
            // The inlined MomentController::Prepare -> AbstractPool::Prepare -> ObjectPool::Clear
            // (occupancy 0, free queue 19..0, count 20). It cannot fail; the console has no branch.
            mMomentController.Prepare();
            // fall through
        case 6:
            miPrepareStage = 6;
            // fall through
        case 7:
            miPrepareStage = 7;
            miReleaseStage = 0;   // asm: *(this+218148) = 0
            return true;

        default:
            CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 224);
            return false;
        }
    }

    // ------------------------------------------------------------------------
    // Release  @ X360 0x82236EB0
    //
    // The staged RELEASE state machine. The stage word selects the case; each case advances
    // it and the cases fall through (1->2->3->5). On the first (stage 0) it destructs the
    // object at the ICE-wrapper region; on the last (stage 5) it clears the stage counter and
    // reports completion. An out-of-range stage asserts and reports failure.
    // (The asm "case 4" is the default branch -- there is no case 4 in the jump table.)
    // ------------------------------------------------------------------------
    bool MainDirector::Release()
    {
        switch (miReleaseStage)
        {
        case 0:
            // asm 0x82236F0C `addi r3,r30,0x50` -> BaseCollisionGenerator::Destruct(this+0x50),
            // i.e. the ICE-wrapper region. (Destruct() below targets the +0x349D0 graphics
            // camera instead; these are different call sites and must not be conflated.)
            lpAsCollisionGenerator(&mICEWrapper)->Destruct();
            // fall through
        case 1:
            miReleaseStage = 1;
            // fall through
        case 2:
            miReleaseStage = 2;
            // fall through
        case 3:
            miReleaseStage = 3;
            // fall through
        case 5:
            miReleaseStage = 5;
            miPrepareStage = 0;   // asm: *(this+218144) = 0
            return true;

        default:
            CGS_FAIL_AT(
                "Invalid Stage\n",
                    CGS_ARTIST_FILE, 297 /* ARTIST 0x82236F54 */);

            return false;
        }
    }

    // ------------------------------------------------------------------------
    // Destruct  @ X360 0x8224FCC0
    //
    // The X360 body stores a 64-bit zero into four words, destructs the embedded
    // CgsGraphics::Camera / collision generator, then destructs the embedded ICE wrapper.
    //
    // ⭐ THE FOUR WORDS ARE POOL OCCUPANCY WORDS, not "list heads" as the previous wave
    // recorded them. Cross-checked against BehaviourManager::Prepare @0x8223DBE0's per-pool
    // free-queue layout:
    //     +0x1CAB8 (117432)  the moment-bucket pool's occupancy word
    //     +0x24848 (149576) == manager +32056  mLargeBehaviourPool's occupancy
    //     +0x2C5B8 (181688) == manager +64168  mSmallBehaviourPool's occupancy
    //     +0x2F038 (192568) == manager +75048  mBehaviourHelperPool's occupancy
    // So Destruct is "reset the four pools", and all four are now named operations.
    // ------------------------------------------------------------------------
    void MainDirector::Destruct()
    {
        mMomentController.Destruct();     // the moment pool's occupancy word (+0x1CAB8)
        mBehaviourManager.Destruct();     // the manager's three pools

        lpAsCollisionGenerator(&mCgsCamera)->Destruct();
        mICEWrapper.Destruct();
    }



    // ------------------------------------------------------------------------
    // UpdateArbitrator (ARTIST 0x82271120; PS3 DirectorModule::UpdateArbitrator, BrnDirectorModule.cpp:2363)
    // ------------------------------------------------------------------------
    // Stages the arbitrator states' shared context (the shared cameras and the state container are the arbitrator's own
    // to fill) and runs the arbitrator over this frame's camera.
    void MainDirector::UpdateArbitrator(const DirectorInputOutput* lpIO, Camera::Camera& lCamera,
                                        EActiveRaceCarIndex lePlayerCarIndex)
    {
        f32 lfGameTimestep = lpIO->mpInputBuffer->GetTimerStatusInterface()->GetGameTimerStatus()->GetCurrentTimeStep();
        f32 lfSimTimestep  = lpIO->mpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();
        if (mbDebugZeroTimestep)
        {
            lfGameTimestep = lfSimTimestep = 0.0f;
        }

        ArbStateSharedInfo lArbitratorSharedInfo;
        lArbitratorSharedInfo.mpDebugLog         = reinterpret_cast<DebugLog*>(&mDebugLog);
        lArbitratorSharedInfo.mpDebugPrinter     = &mDefaultDebugPrinter;
        lArbitratorSharedInfo.mpICEWrapper       = &mICEWrapper;
        lArbitratorSharedInfo.mpOutputInterface  =
            reinterpret_cast<DirectorOutputInterface*>(lpIO->mpOutputBuffer->GetDirectorOutputIn());
        lArbitratorSharedInfo.mpBehaviourManager = &mBehaviourManager;
        lArbitratorSharedInfo.mpNamedParameters  = &mBehaviourManager.GetBehaviourParameterBank().GetNamedParameters();
        lArbitratorSharedInfo.mpGameState        = &maGameState;
        lArbitratorSharedInfo.mpMomentController = &mMomentController;
        lArbitratorSharedInfo.mpRandom           = &mRandom;
        lArbitratorSharedInfo.mfTimestep         = lfGameTimestep;
        lArbitratorSharedInfo.mpControllerInfo   = lpIO->mpInputBuffer->GetControll();
        lArbitratorSharedInfo.mfSimTimestep      = lfSimTimestep;
        lArbitratorSharedInfo.mpDirectorResourceManager = lpIO->mpResourceManager;
        lArbitratorSharedInfo.mpEffectInterface  = &mEffectInterface;
        lArbitratorSharedInfo.mpPlayerCrashInfo  = lpIO->mpInputBuffer->GetPlayerCrashInfo();
        lArbitratorSharedInfo.mpAllVehicleData   = &mAllVehicleData;
        lArbitratorSharedInfo.mpPlayerTracker    = &mVehicleTracker;
        lArbitratorSharedInfo.mpRaceCars         = lpIO->mpInputBuffer->GetRaceCarInfo();
        lArbitratorSharedInfo.mePlayerActiveRaceCarIndex = lePlayerCarIndex;
        lArbitratorSharedInfo.mpPlayerCar        = &lArbitratorSharedInfo.mpRaceCars[lePlayerCarIndex];
        lArbitratorSharedInfo.mpPlayerCarTransform = &lArbitratorSharedInfo.mpPlayerCar->mRaceCarState.mTransform;
        lArbitratorSharedInfo.mpRotationController = reinterpret_cast<const Camera2DRotationController*>(&mRotationController);
        lArbitratorSharedInfo.mpSphericalRotationController =
            reinterpret_cast<const CameraSphericalRotationController*>(&mSphericalRotationController);

        mArbitrator.Update(lpIO->mpInputBuffer->IsSimPaused(), lCamera, lArbitratorSharedInfo,
                           lpIO->mpInputBuffer->GetControll()->mbCycleCameras,
                           lpIO->mpInputBuffer->GetControll()->mbCameraButtonHeldDown);
    }

    // ------------------------------------------------------------------------
    // PreSceneQueryUpdate (ARTIST 0x8225BA00; PS3 DirectorModule::PreSceneQueryUpdate, BrnDirectorModule.cpp:412)
    // ------------------------------------------------------------------------
    // The director's first pass of the frame. It runs only for a race car in use: the player's, or the forced camera car
    // when that slot is in use.
    void MainDirector::PreSceneQueryUpdate(const DirectorInputOutput* lpIO)
    {
        EActiveRaceCarIndex lePlayerCarIndex = lpIO->mpInputBuffer->GetPlayerCarIndex();

        if (mbDebugSingleTimestep)
        {
            mbDebugZeroTimestep = false;
        }

        if (miForcedCameraCarIndex > -1 && lpIO->mpInputBuffer->GetUsedRaceCars()->IsBitSet(miForcedCameraCarIndex))
        {
            lePlayerCarIndex = static_cast<EActiveRaceCarIndex>(miForcedCameraCarIndex);
        }

        if (lePlayerCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID &&
            lpIO->mpInputBuffer->GetUsedRaceCars()->IsBitSet(lePlayerCarIndex))
        {
            mAllVehicleData.Update(*lpIO->mpInputBuffer->GetUsedRaceCars(), lpIO->mpInputBuffer->GetRaceCarInfo(),
                                   lePlayerCarIndex,
                                   &lpIO->mpInputBuffer->GetTrafficOutputInterface()->GetTrafficDirectorEntityArray(),
                                   lpIO->mpInputBuffer->GetVehicleInfoArray());

            ProcessInputQueue(lpIO);

            if (!lpIO->mpInputBuffer->IsSimPaused())
            {
                mVehicleTracker.SetVehicleIndex(lePlayerCarIndex);
                mVehicleTracker.Update(&maGameState, lpIO->mpInputBuffer, lePlayerCarIndex,
                                       mbForceNextWorldCrashToBeFastTopDown);
            }

            mCrashAnalyser.Update(lpIO->mpInputBuffer, &maGameState, lePlayerCarIndex);

            mBehaviourManager.ReleaseBehaviours();

            if (mbDisableAftertouchCamera)
            {
                maGameState.mbImpactTimeActive = false;
            }

            UpdateCameraBehavioursPreScene(lpIO, lePlayerCarIndex);
        }
    }

    // ========================================================================================
    // THE GAMEPLAY-CAMERA ATTRIBUTE SEED  (camera parameter-chain wave, 2026-08-02)
    //
    // ⭐⭐ These two functions are the ONLY writers of BehaviourGameplayExternal::Parameters::
    // mbIsValid and BehaviourGameplayBumper::Parameters::mbIsValid anywhere on this build
    // (the third console writer, ReplayDirector::PreSceneQueryUpdate @0x8225BD28, is
    // declaration-only and the PC has no replay path). Both camera behaviours' whole Update
    // body sits inside `if (mpParameters->mbIsValid)`, so until one of these runs, the chase
    // and bumper cameras are structurally incapable of doing anything -- which is why
    // `sBringUpCamera` still draws the world after car select.
    //
    // Both seed the SAME two blocks, which live in the behaviour manager's parameter bank:
    //     bank + 0x2488  the external ("chase") block   == director + 0x314C8
    //     bank + 0x2538  the bumper ("in car") block    == director + 0x31578
    //     bank + 0x2480  the latched car attribs key    == director + 0x314C0
    // (the director-relative displacements are the ones these two functions inline; the
    // bank-relative ones are SharedCameraContainer::Prepare's. The bridge between them is
    // BehaviourManager == director + 0x1CB10, read off UpdateCameraBehavioursPreScene's own
    // `addis r26,r31,2 / addi r26,r26,-0x34F0`. See BrnBehaviourParameterBank.h.)
    //
    // The source of the tuning is the car's `burnoutcarasset` collection -- resolved by the
    // 64-bit key the world publishes -- and, inside it, the two RefSpecs at data +0x1A0
    // (cameraexternalbehaviour) and +0x1B8 (camerabumperbehaviour). Each resolved instance's
    // attribute data area IS Parameters::Source: Set re-loads `lwz r11, 4(source)` before
    // every field copy, and +0x04 of an Attrib::Instance is mpAttributeData.
    // ========================================================================================

    // ------------------------------------------------------------------------
    // ProcessNewVehicleEvents  @ 0x8221A6B0   -- ⭐⭐ THE ONLY PRIMARY SEED
    //
    // Console body, per event in lpInput->GetVehicleInputInterface()'s NewVehicleEvent queue:
    //     assert lEvent.mAttribsKey != 0                                         // .cpp:1783
    //     burnoutcarasset lCar( lEvent.mAttribsKey, 0 )    // FindCollection(class, key)
    //     assert lCar.IsValid()                                                  // .cpp:1787
    //     camerabumperbehaviour   lBumper  ( RefSpec(carData + 0x1B8).GetCollection(), 0 )
    //     cameraexternalbehaviour lExternal( RefSpec(carData + 0x1A0).GetCollection(), 0 )
    //     <lpcName = *(carData + 0x1E8), assert text only>
    //     assert lBumper.IsValid()                                               // .cpp:1795
    //     assert bumperData[0x18]   > 0.0f                                       // .cpp:1796
    //     assert lExternal.IsValid()                                             // .cpp:1797
    //     assert externalData[0x40] > 0.0f                                       // .cpp:1798
    //     BehaviourGameplayBumper  ::Parameters::Set( director + 0x31578, &lBumper   )
    //     BehaviourGameplayExternal::Parameters::Set( director + 0x314C8, &lExternal )
    //     std  lEvent.mAttribsKey, 0(director + 0x314C0)          <- latch, for UpdateAttribSys
    //
    // ⚠️ THE FIVE ASSERTS ARE NON-GATING, AND SO ARE THE TWO Set CALLS -- the console runs
    // both unconditionally, even when the collections did not resolve (in which case each
    // generated ctor has substituted Attrib::DefaultDataArea, i.e. zeros). That is
    // reproduced verbatim: an invalid car asset produces a VALID-but-zero parameter block on
    // the console too. UpdateAttribSys below is the one that gates its Sets on IsValid().
    // ------------------------------------------------------------------------
    void MainDirector::ProcessNewVehicleEvents(const DirectorIO::InputBuffer* lpInput)
    {
        const BrnDirectorVehicleInputInterface* lpVehicleInput = lpInput->GetVehicleInputInterface();
        const BrnDirectorVehicleInputInterface::NewVehicleEventQueue* lpQueue =
            lpVehicleInput->GetNewVehicleEventQueue();

        for (s32 liEvent = 0; liEvent < lpQueue->GetLength(); ++liEvent)
        {
            // ARTIST 0x8221A7B0..0x8221A7C4 copies the 16-byte event onto the stack before reading its key.
            const NewVehicleEvent lEvent = lpQueue->GetEvent(liEvent);

            CGS_ASSERT_AT(lEvent.mAttribsKey != 0, "lEvent.mAttribsKey!=0", CGS_ARTIST_FILE, 1783);            // :1783

            Attrib::Gen::burnoutcarasset lCarAsset(lEvent.mAttribsKey, 0);
            CGS_ASSERT_STREAM_AT(lCarAsset.IsValid(), "Invalid car asset, key:" << lEvent.mAttribsKey << ", model index:" << lEvent.miEntityIndex,
                                 CGS_ARTIST_FILE, 1787);                                                   // :1787

            Attrib::Gen::camerabumperbehaviour lBumperCam(
                lCarAsset.CameraBumperBehaviourAsset().GetCollection(), 0);
            Attrib::Gen::cameraexternalbehaviour lExternalCam(
                lCarAsset.CameraExternalBehaviourAsset().GetCollection(), 0);

            // The asset name feeds the four streamed asserts below.
            const char* lpName = lCarAsset.InGameName();

            CGS_ASSERT_STREAM_AT(lBumperCam.IsValid(),
                                 "Invalid bumpercam asset, key:" << lEvent.mAttribsKey << " name:" << lpName
                                     << ", model index:" << lEvent.miEntityIndex,
                                 CGS_ARTIST_FILE, 1795);                                                   // :1795
            CGS_ASSERT_STREAM_AT(lBumperCam.BoostFieldOfView() > 0.0f,
                                 "Invalid bumpercam Boost FOV, key:" << lEvent.mAttribsKey << " name:" << lpName
                                     << ", model index:" << lEvent.miEntityIndex,
                                 CGS_ARTIST_FILE, 1796);                                                   // :1796
            CGS_ASSERT_STREAM_AT(lExternalCam.IsValid(),
                                 "Invalid externalcam asset, key:" << lEvent.mAttribsKey << " name:" << lpName
                                     << ", model index:" << lEvent.miEntityIndex,
                                 CGS_ARTIST_FILE, 1797);                                                   // :1797
            CGS_ASSERT_STREAM_AT(lExternalCam.BoostFieldOfView() > 0.0f,
                                 "Invalid externalcam Boost FOV, key:" << lEvent.mAttribsKey << " name:" << lpName
                                     << ", model index:" << lEvent.miEntityIndex,
                                 CGS_ARTIST_FILE, 1798);                                                   // :1798

            mBehaviourManager.GetBehaviourParameterBank().GetGameplayBumperCameraParamsForCar().Set(lBumperCam);
            mBehaviourManager.GetBehaviourParameterBank().GetGameplayExternalCameraParamsForCar().Set(lExternalCam);

            mBehaviourManager.GetBehaviourParameterBank().SetGameplayCameraCarAttribsKey(lEvent.mAttribsKey);
        }
    }

    // ------------------------------------------------------------------------
    // UpdateAttribSys  @ 0x8221AFD0   -- the GameTalk live-tuning re-read (54 asm lines)
    //
    //     if ( !lpInput->GetControll()->mbGameTalkRefreshRequest )   return;   // controller +1
    //     burnoutcarasset lCar( bank.mxGameplayCameraCarAttribsKey, 0 );       // director+0x314C0
    //     camerabumperbehaviour   lBumper  ( RefSpec(carData + 0x1B8).GetCollection(), 0 );
    //     cameraexternalbehaviour lExternal( RefSpec(carData + 0x1A0).GetCollection(), 0 );
    //     if ( lBumper.IsValid()   )  bumperParams  .Set( &lBumper   );        // director+0x31578
    //     if ( lExternal.IsValid() )  externalParams.Set( &lExternal );        // director+0x314C8
    //
    // ⚠️⚠️ THIS IS NOT A PER-FRAME RE-SEED, and the camera-chain map carried into this wave
    // said it was. Its ONE gate is ControllerInfo +0x01, which the DecFIGS DWARF names
    // mbGameTalkRefreshRequest (BrnDirectorControllerInfo.h:49) -- the authoring tool's
    // "I changed a value, re-read it" pulse. Nothing on this build ever sets it, so this body
    // is inert here BY DESIGN, not by omission. It is transcribed anyway because it is cheap,
    // it is the console's, and it is the consumer that explains why the latched key exists at
    // all; but ProcessNewVehicleEvents above is the function that does the work.
    //
    // Unlike ProcessNewVehicleEvents this one GATES each Set on the resolve, and it carries
    // no asserts.
    // ------------------------------------------------------------------------
    void MainDirector::UpdateAttribSys(const DirectorIO::InputBuffer* lpInput)
    {
        const DirectorIO::ControlInput* lpControl = lpInput->GetControll();
        if (!lpControl->IsGameTalkRefreshRequested())
            return;

        Attrib::Gen::burnoutcarasset lCarAsset(mBehaviourManager.GetBehaviourParameterBank().GetGameplayCameraCarAttribsKey(), 0);

        // The two camera assets through DWARF's reference accessors (no null test: ARTIST 0x8221B010..0x8221B034
        // adds the layout offsets to the data pointer and calls RefSpec::GetCollection straight on them).
        Attrib::Gen::camerabumperbehaviour lBumperCam(
            lCarAsset.CameraBumperBehaviourAsset().GetCollection(), 0);
        Attrib::Gen::cameraexternalbehaviour lExternalCam(
            lCarAsset.CameraExternalBehaviourAsset().GetCollection(), 0);

        if (lBumperCam.IsValid())
        {
            mBehaviourManager.GetBehaviourParameterBank().GetGameplayBumperCameraParamsForCar().Set(lBumperCam);
        }
        if (lExternalCam.IsValid())
        {
            mBehaviourManager.GetBehaviourParameterBank().GetGameplayExternalCameraParamsForCar().Set(lExternalCam);
        }
    }


    // ------------------------------------------------------------------------
    // HandlePrepareForModeAction (ARTIST 0x8221B0B0; PS3 BrnDirectorModule.cpp:2679)
    // ------------------------------------------------------------------------
    // Only the first prepare stage of a mode counts. While the online post-event runs the action is saved for
    // PostGuiUpdate to replay; otherwise the mode's intro state, event values and traffic lights are taken from it.
    void MainDirector::HandlePrepareForModeAction(const BrnGameState::GameStateModuleIO::PrepareForModeAction* lpPrepareAction,
                                                  const DirectorInputOutput* lpIO)
    {
        if (lpPrepareAction->IsFirstPrepareForMode())
        {
            if (mbWaitingForOnlinePostEventFinish)
            {
                std::memcpy(&mSavedPrepareForModeAction, lpPrepareAction, sizeof(mSavedPrepareForModeAction));
                mbSavedPrepareForModeAction = true;
            }
            else
            {
                const BrnGameState::GameModeParams* lpGameModeParams = lpPrepareAction->GetGameModeParams();

                maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_PRE_INTRO);
                maGameState.meEventType = lpGameModeParams->GetGameModeType();
                maGameState.mbGoToCrashModeAfterIntro =
                    lpGameModeParams->GetFlag(BrnGameState::GameModeParams::KU_FLAG_SET_DIRECTOR_TO_CRASH_MODE_AFTER_INTRO);
                maGameState.mbCanUseSlomo                   = !lpGameModeParams->mbIsOnline;
                maGameState.miEventSpecificShotGroup        = lpPrepareAction->GetShotGroup();
                maGameState.mfHowCloseToTotalled            = 0.0f;
                maGameState.mbRoadRageOneMoreCrashToWrecked = false;
                maGameState.mbRoadRageTotalled              = false;
                maGameState.mShowTimeInfo.Clear();

                if (lpGameModeParams->GetTrafficLightTriggerId().IsValid())
                {
                    maGameState.mpEventJLBox = lpIO->mpWorldMap->GetTrafficData()->GetJunctionLogicBoxForTrafficLight(
                        lpGameModeParams->GetTrafficLightTriggerId());
                }
                else
                {
                    maGameState.mpEventJLBox = 0;
                }
            }
        }
    }

    // ------------------------------------------------------------------------
    // CalcTrafficLightSpace  @ 0x8221A3A8   (PS3 DWARF: DirectorModule::CalcTrafficLightSpace, BrnDirectorModule.cpp:1865)
    //
    // ⭐ BODIED 2026-09-27 (L3 RACEINTRO). THE RACE INTRO'S "CAMERA BELOW THE MAP". The ICE traffic-light reference
    // space (eICE_TRAFFIC_LIGHT_SPACE, 5) is GameState::mTrafficLightSpace, which BuildBehaviourSharedInfo stages into
    // every frame's CameraSpaceHandler::mTrafficLightToWorld. This function is its ONLY writer besides GameState::Clear
    // (identity), and nothing on the PC called it: ProcessInputQueue's countdown push carried it as a GATE comment. So
    // the countdown take of an offline race, Race_Event_Start (guid 574883, eye / look spaces [SCENE, TRAFFIC_LIGHT,
    // HEADING]), projected its TRAFFIC_LIGHT interval through the identity -- the published eye at (-0.7, -1.4, 4.0),
    // the world origin, 3398 m from the car and under the map, for the stretch of the countdown in which the console
    // frames the start light going red, amber, green (L3 A/B, exes 7fdddf649d45 and d65db9997047 alike:
    // scratch/bugtest/runs/l3_raceintro_cam_ab).
    //
    // The console, word for word (r24 = this, r29 = lpIO):
    //   0x8221A3D4..0x8221A3EC  lpJLBox = mGameState.mpEventJLBox (this+0x337E0); NULL -> return (nothing written)
    //   0x8221A3F4              liNumLightControllers = lpJLBox->GetNumLights() (lbz 0x35)
    //   0x8221A3F0..0x8221A410  lClosestLight = splat(flt_8200173C) = FLT_MAX (0x7F7FFFFF, x360rd)
    //   0x8221A414..0x8221A43C  lPlayerPos = GetPlayer().mRaceCarState.mTransform.wAxis (+0x1F0 +0x30, v126) and
    //                           lPlayerZ   = GetPlayer().mRaceCarState.mTransform.zAxis (+0x1F0 +0x20, v125) --
    //                           AllVehicleData::GetPlayer 0x82205C58, called once for each
    //   0x8221A430..0x8221A484  lTrafficLightCollection = lpIO->mpWorldMap (+0xC)->GetTrafficData()->mTrafficLights
    //                           (the inlined WorldMap::GetTrafficData: the h:90 LOADED tripwire, then GetMemoryImage
    //                           0x82211D00; the collection is TrafficData +0x3C)
    //   0x8221A48C / 0x8221A688 for liLoop in [0, liNumLightControllers)                       signed: cmpwi / cmpw
    //     0x8221A4CC..0x8221A500  the box RE-READ from the game state, GetLight(liLoop) (its h:181 tripwire), and
    //                             liNumLights = that controller's muNumTrafficLights (lbz 0x5B = 0x44 + 0x17); an
    //                             empty controller is skipped (`cmpwi 0 ; ble`)
    //     0x8221A50C..0x8221A678  for liLoop2 in [0, liNumLights) -- the count run down in r21, the id cursor r29 += 2:
    //       GetLight(liLoop) again (h:181); GetTrafficData() again (h:90 + GetMemoryImage);
    //       lLightPos = that collection's GetInstancePos(mauTrafficLightIds[liLoop2])   inlined: h:266 / h:267, lvx128
    //       lPlayerToLight   = lLightPos - lPlayerPos                     vsubfp128   0x8221A5C8
    //       lCurrentDistance = MagnitudeSquared(lPlayerToLight)           vmsum3fp128 0x8221A5CC  (ROUNDING_RULE 1)
    //       if (lCurrentDistance < lClosestLight)                         vcmpgtfp128. closest, current  0x8221A5D0
    //         if (Dot(lPlayerToLight, lPlayerZ) > 0)                      vmsum3fp128 0x8221A5E4 ; vcmpgtfp. vs 0
    //           lClosestLight = lCurrentDistance                          vmr128      0x8221A608
    //           GetLight(liLoop) (h:181);
    //           mGameState.mTrafficLightSpace =                           the four lvx128 / stvx128 rows -> +0x337F0
    //               lTrafficLightCollection.CalcArbitraryAmberCoronaTransform(mauTrafficLightIds[liLoop2])  0x82757478
    // Both compares are vector compares over splatted lanes whose all-true bit is read (mfocrf ; extrwi 1,24): an
    // unordered lane is false, so a NaN distance or dot never wins -- as the scalar < / > below. The first of two
    // equally near lights wins (strict <). vmsum3fp128 is the SDK's MagnitudeSquared / Dot (DWARF BrnDirectorModule.cpp:1865..1874). FLAG (model):
    // its f32-overflow-to-QNaN is not modelled (a light 1.8e19 m away), nor the VMX denormal flush (ROUNDING_RULE 6):
    // the differences of world positions and a unit forward cannot reach the denormal range.
    // ------------------------------------------------------------------------
    void MainDirector::CalcTrafficLightSpace(const DirectorInputOutput* lpIO)
    {
        if (maGameState.mpEventJLBox == 0)
        {
            return;
        }

        const s32 liNumLightControllers = maGameState.mpEventJLBox->GetNumLights();
        VecFloat lClosestLight(rw::math::fpu::MAX_FLOAT);   // 0x8200173C

        const Vector3 lPlayerPos = mAllVehicleData.GetPlayer().mRaceCarState.mTransform.GetW();
        const Vector3 lPlayerZ   = mAllVehicleData.GetPlayer().mRaceCarState.mTransform.GetZ();

        const BrnTraffic::TrafficLightCollection& lTrafficLightCollection =
            lpIO->mpWorldMap->GetTrafficData()->mTrafficLights;

        for (s32 liLoop = 0; liLoop < liNumLightControllers; ++liLoop)
        {
            const s32 liNumLights =
                maGameState.mpEventJLBox->GetLight(static_cast<u32>(liLoop))->muNumTrafficLights;

            for (s32 liLoop2 = 0; liLoop2 < liNumLights; ++liLoop2)
            {
                const Vector3 lLightPos =
                    lpIO->mpWorldMap->GetTrafficData()->mTrafficLights.GetInstancePos(
                        maGameState.mpEventJLBox->GetLight(static_cast<u32>(liLoop))->mauTrafficLightIds[liLoop2]);

                // vsubfp128: every lane (the w lane carries the instance's Y rotation minus the player's w; the
                // two vmsum3fp128 below never read it).
                const Vector3 lPlayerToLight = lLightPos - lPlayerPos;
                const VecFloat lCurrentDistance = rw::math::vpu::MagnitudeSquared(lPlayerToLight);

                if (lCurrentDistance < lClosestLight)
                {
                    if (rw::math::vpu::Dot(lPlayerToLight, lPlayerZ) > rw::math::vpu::GetVecFloat_Zero())
                    {
                        lClosestLight = lCurrentDistance;
                        maGameState.mTrafficLightSpace = lTrafficLightCollection.CalcArbitraryAmberCoronaTransform(
                            maGameState.mpEventJLBox->GetLight(static_cast<u32>(liLoop))->mauTrafficLightIds[liLoop2]);
                    }
                }
            }
        }

    }

    // ------------------------------------------------------------------------
    // ProcessInputQueue  @ 0x822372F8   -- ⭐⭐ THE GAME-ACTION -> GAMESTATE SEAM
    //
    // Drain the input buffer's game-action queue (DirectorIO::InputBuffer::GetGameActionQueue
    // @0x82206C50 == the buffer's embedded CgsModule::VariableEventQueue<13312,16>) and fold
    // each action into the director's GameState snapshot. The console's shape is:
    //
    //     lpQueue = lpIO->mpInputBuffer->GetGameActionQueue();
    //     mGameState.ResetPerFrameData();                       // inlined; see the GameState TU
    //     ProcessNewVehicleEvents( lpIO->mpInputBuffer );
    //     <the takedown pair + three straight copies out of the input buffer>
    //     for ( action = queue.GetFirstEvent(); action; action = queue.GetNextEvent(action) )
    //         switch ( action.type ) { ... 45 handled cases out of a 225-entry table ... }
    //     <the three waiting -> receivedThisFrame handshakes>
    //     <the slomo / crash / debug-render tail>
    //
    // ⚠️ WHAT IS BODIED HERE: the prologue, the walk, and the NINE junkyard / car-select cases
    // (62, 63, 64, 65, 73, 75, 76, 77, 85) plus the three handshakes. Those are the complete
    // set of arms that touch GameState +0x180..+0x1AC, i.e. the whole junkyard sub-machine.
    // ⭐⭐ [bugwave 2026-08-23] PLUS cases 56 and 58 -- THE STUNT/JUMP CAMERA ARMS. Both were
    // on the gated list below with the blanket reason "writes into a part of the GameState that
    // is still opaque". MEASURED AND FALSE for these two: both write ONLY
    // miThisFramesActionFlags (GameState +0x0E4 == MainDirector +211140) and
    // miActionRequestedCamera (+0x0E8 == +211144), and BOTH are real named members of
    // BrnDirector::GameState (BrnDirectorGameState.h:102/:105). Their consumers are already
    // mounted and already read those exact bits by name:
    //     flags 0x10 -> ArbStateRoaming::ProcessPossibleFX "Smash_Effect"
    //     flags 0x04 -> ArbStateRoaming::ProcessPossibleFX "Billboard_Effect"
    //     flags 0x08 -> MomentPlayerJumping::Update  (the plain airborne jump camera)
    //     flags 0x01 / 0x02 + miActionRequestedCamera
    //                 -> MomentPlayerStunt::Update   (the AUTHORED super-jump camera and its
    //                    first-time variant)
    // With these two arms gated, the smash/billboard camera post-FX never fired either, even
    // though the smash HUD banner chain has been proven end to end since the gateui wave -- so
    // this was a live defect for SMASHES today, not only for jumps.
    //
    // ⚠️ WHAT IS GATED, and why (each is a NO-OP here, never a wrong value):
    //   * 113 and 223 only -- both convert a global race-car index through the director input's
    //     global race-car interface (input + 0x10), which this build does not publish (see the
    //     gate at the foot of the switch).
    //     ⭐ 0 / 53 / 54 / 107 / 120 / 132 / 150 / 151 / 215 / 216 / 218 / 224 CAME OFF THIS LIST
    //     2026-09-24 (FX-DIRECTOR, crash-parity audit): the reason once given for all of them
    //     ("writes into a part of the GameState that is still opaque") was STALE -- every field
    //     they write is a named DWARF member. So did the tail's mbForceSloMoNotAllowed drop and
    //     the two inactivity clocks.
    //     ⭐ 42 / 43 / 140 / 144 / 145 / 146 (the Showtime arms) CAME OFF THIS LIST 2026-09-24
    //     (FX-DIRECTOR): every field they write is a named DWARF member (mbImpactTimeActive,
    //     mfImpactTimeSloMoFactor, GameState::ShowTimeInfo). Their absence floored Showtime's sim
    //     at 0.005x and left ArbStateCrashMode's close-ups and blurs with no request.
    //     ⭐ 205 is bodied (2026-09-17).
    //     ⭐ 24 (E_ACTION_BROADCAST_MODE_FINISH_LINES) CAME OFF THIS LIST 2026-09-24 (FX-FLOW,
    //     NEW-FINISHLINE): both fields it writes are named DWARF members (mFinishLineID,
    //     mFinishLineNorthmostDir) and its one call, BoxRegion::ComputeDirection, is bodied
    //     (SharedClasses/Trigger/BrnRegion.cpp). Its absence left mFinishLineID at 0 and fired
    //     "Unknown finish line" on every offline race finish.
    //     ⭐ 6 (E_ACTION_SET_TAKEDOWN_CAMERA_STATE) CAME OFF THIS LIST 2026-09-13. Its blanket
    //     reason -- "writes into a part of the GameState that is still opaque" -- had expired:
    //     all five fields the arm touches are named members of BrnDirector::GameState
    //     today (+0xDA mbTakedownActive, +0xDB mbIsRevengeTD, +0xDC mbIsShutdown,
    //     +0xDD mbIsSignatureTD, +0xE0 meTakedownVictimID). It is the ONLY writer of
    //     mbTakedownActive in the image, i.e. the takedown camera's entire gate
    //     (ArbStateRoaming takes its takedown edge on that flag).
    //     ⭐ 97 / 98 / 100 / 102 CAME OFF THIS LIST 2026-08-29 and are bodied below. The reason
    //     they were on it -- "an opaque GameState part / the un-homed VMX drive-thru transform
    //     pipeline" -- had expired: every field they touch is a named DWARF member today and the
    //     "pipeline" is two 64-byte matrix copies out of a serialised payload. They are the ONLY
    //     writers of mbDriveThruActive in the image, i.e. the drive-thru camera's entire gate.
    //   * the post-loop debug-render block (development drawing only).
    // The console's own default arm is a no-op `b def_...`, so an unhandled id costs nothing.
    //
    // ⚠️ ACTION IDs ARE X360 ids, which run +5 above the PS3 DecFIGS DWARF's E_ACTION_* enum
    // across this range. The shift is pinned at BOTH ends: case 77's own assert string is
    // "lpExitAction" (BrnMainDirector.cpp:1410) and DWARF 72 == E_ACTION_CAR_SELECT_EXIT.
    // ------------------------------------------------------------------------
    void MainDirector::ProcessInputQueue(const DirectorInputOutput* lpIO)
    {
        // 0x82237314 `lwz r30, 0(r4)` -- the console's FIRST act is to take the input buffer
        // out of the DirectorInputOutput. r4 being live is the whole reason this function's
        // declaration needed the argument back.
        const DirectorIO::InputBuffer* lpInput = lpIO->mpInputBuffer;
        const CgsModule::VariableEventQueue<13312, 16>* lpQueue = lpInput->GetGameActionQueue();

        // 0x82237350..0x822373AC -- the inlined GameState::ResetPerFrameData().
        maGameState.ResetPerFrameData();

        // ⭐⭐ REAL as of 2026-08-02 (camera parameter-chain wave), at the console's own
        // position (immediately after ResetPerFrameData). The gate this replaces read
        // "declaration-only (AllVehicleData un-homed)" -- both halves were wrong; see the
        // declaration in BrnMainDirector.h. This is the ONLY writer of the two shared gameplay
        // cameras' Parameters::mbIsValid on this build.
        ProcessNewVehicleEvents(lpInput);

        // 0x822373B0 -- the takedown pair. The console re-reads the flag to assert on it
        // ("mbPlayerTakenDown", BrnMainDirector.cpp:232) between the two stores.
        if (lpInput->GetPlayerTakenDown())
        {
            maGameState.mbPlayerWasTakenDown = true;                        // +0x1C3
            CGS_ASSERT_AT(lpInput->GetPlayerTakenDown(), "mbPlayerTakenDown", "..\\..\\..\\GameSource\\Director/DirectorModule/BrnDirectorModuleIO.h", 232);
            maGameState.mePlayerKillerIndex = lpInput->GetPlayerKillerCarIndex();  // +0x1C4
        }

        // 0x82237408..0x82237440 -- three straight copies out of the input buffer into the
        // GameState's three X360-only members (+0x1CC / +0x1D1 / +0x1D0 -- see the GameState
        // header: they sit BEFORE RankUpInfo, which is at +0x1D4).
        maGameState.miPlayerTeam = lpInput->GetPlayerTeam();                          // +0x1CC
        // ⭐ UN-GATED 2026-09-24 (crash parity FX-DIRECTOR) with its producer: the player's
        // end-of-event pair, which BridgeGameStateToDirector now publishes (0x823CD4DC /
        // 0x823CD510). `lbz 0x7AD6(r30)` -> `stbx 0x339B1` first, then `lbz 0x7AD5(r30)` ->
        // `stbx 0x339B0`; a plain copy every frame, no latch.
        maGameState.mbModeTimeExpired  = lpInput->GetModeTimeExpired();               // +0x1D1 (0x82237430 / 0x82237438)
        maGameState.mbPlayerEliminated = lpInput->GetPlayerEliminated();              // +0x1D0 (0x8223743C / 0x82237440)


        const CgsModule::Event* lpAction = 0;
        s32 liActionSize = 0;
        s32 liActionType = lpQueue->GetFirstEvent(&lpAction, &liActionSize);

        while (lpAction != 0)
        {
            // The console reads every payload as raw bytes off the record pointer (r30); the
            // per-action structs live in BrnGameActions.h, which is a GameState-side header
            // this TU does not own. Same access, named per case.
            const u8* lpacPayload = reinterpret_cast<const u8*>(lpAction);

            switch (liActionType)
            {
            // ---- 6  E_ACTION_SET_TAKEDOWN_CAMERA_STATE (8 bytes) ---------------------
            // ⭐⭐ THE TAKEDOWN CAMERA'S GATE. This arm is the ONLY writer of
            // GameState::mbTakedownActive in the whole image, and that flag is what
            // ArbStateRoaming takes its takedown edge on -- so with the arm absent the takedown
            // camera was unreachable no matter how complete the state below it was. Same shape
            // as the drive-thru break below: the state, its slot and its shot chain were all
            // there; nothing raised the flag the roaming state tests.
            //
            // The producer is TakedownManager::PostTakedownCameraState, which posts the 8-byte
            // SetTakedownCameraAction {victim index @+0x00, active @+0x04, signature @+0x05,
            // revenge @+0x06}: StartTakedownCamera posts {victim, 1, 0, isRevenge} and both
            // EndTakedownCamera and ClearAllTakedowns post {invalid, 0, 0, 0}. That second post
            // IS the clear -- the flag is not sticky and nothing in the arbitrator has to drop
            // it. Transcribed store-for-store:
            //     lbz  payload+0x04 -> mbTakedownActive            (+0xDA)
            //     lwz  payload+0x00 -> meTakedownVictimID          (+0xE0)
            //     re-read +0xDA; if set:
            //       lbz payload+0x05 -> mbIsSignatureTD            (+0xDD)
            //       lbz payload+0x06 -> mbIsRevengeTD              (+0xDB)
            //     else:  mbIsSignatureTD = mbIsShutdown = mbIsRevengeTD = 0
            // ⚠ The victim index is a full WORD at +0x00 while the three flags are BYTES at
            // +0x04..+0x06 -- read them at those widths, not as one packed word.
            // ⚠ mbIsShutdown (+0xDC) is cleared on the inactive arm only; the active arm never
            // writes it, exactly as here. Its producer is elsewhere.
            case 6:
            {
                s32 liFocusOnRaceCarIndex = 0;                       // payload +0x00
                std::memcpy(&liFocusOnRaceCarIndex, lpacPayload + 0x00, sizeof(s32));

                maGameState.mbTakedownActive   = (lpacPayload[0x04] != 0);
                maGameState.meTakedownVictimID =
                    static_cast<EActiveRaceCarIndex>(liFocusOnRaceCarIndex);

                if (maGameState.mbTakedownActive)
                {
                    maGameState.mbIsSignatureTD = (lpacPayload[0x05] != 0);
                    maGameState.mbIsRevengeTD   = (lpacPayload[0x06] != 0);
                }
                else
                {
                    maGameState.mbIsSignatureTD = false;
                    maGameState.mbIsShutdown    = false;
                    maGameState.mbIsRevengeTD   = false;
                }
                break;
            }

            // ---- 56  E_ACTION_ON_JUMP_START (24 bytes) -------------------------------
            // ⭐⭐ THE JUMP CAMERA REQUEST. Producer: StuntManager::UpdateJumps @0x8239D460
            // (`li r6,0x18 / li r5,0x38`), whose record the asm builds as
            //     std @+0x00 the stunt-element key (group id, or own id when grouped to 0)
            //     stw @+0x08 the camera CUT   (lbz region+0x34 forwards / +0x35 backwards, extsb)
            //     stw @+0x0C the camera TYPE  (lhz region+0x30 forwards / +0x32 backwards, extsh)
            //     stb @+0x10 the FIRST-TIME flag (a BYTE -- see the note below)
            // This arm, transcribed from 0x822381B4..0x82238230:
            //     lwz r11, 8(r30)        ; cut
            //     cmpwi r11, 1 ; bne ->  ; lwz r10, 0xC(r30) ; cmpwi r10,0 ; ble ->
            //     lbz r11, 0x10(r30)     ; first-time
            //     flags |= firstTime ? 2 : 1                   (stw  +0x338C4)
            //     miActionRequestedCamera = extsw(cameraType)  (stdx +0x338C8)
            //   else if (cut == 2 || cut == 0)  flags |= 8      (stw  +0x338C4)
            //
            // ⚠️ THE FIRST-TIME FIELD IS A BYTE AT +0x10, NOT A WORD. The console's consumer
            // reads it with `lbz 0x10(r30)`; on big-endian PPC that is the MOST-significant byte
            // of the word at +0x10, so a 0/1 stored there as an s32 would read as 0 on the
            // console every single time. The producer's `stb r30, 0xE0+var_80(r1)` @0x8239D6B4
            // proves the field really is a byte -- and the producer-side record in
            // BrnStuntManager.cpp is corrected to match in this same change. Read as a byte here
            // for the same reason.
            case 56:
            {
                // [bugwave 2026-08-23] NAMES CORRECTED (offsets unchanged, so behaviour here is
                // unchanged): +0x08 carries the StuntCameraType enum and +0x0C the authored camera
                // CUT index -- see the producer banner in BrnStuntManager.cpp, which had the two
                // values in each other's slots. The predicates below always tested the right
                // OFFSETS; only these local names were misleading.
                s32 liCameraType = 0;   // +0x08 -- E_STUNT_CAMERA_TYPE_{NO_CUTS,CUSTOM,NORMAL}
                s32 liCameraCut  = 0;   // +0x0C -- the authored camera index
                std::memcpy(&liCameraType, lpacPayload + 0x08, sizeof(s32));
                std::memcpy(&liCameraCut,  lpacPayload + 0x0C, sizeof(s32));
                const bool lbFirstTime = (lpacPayload[0x10] != 0);

                if (liCameraType == 1 && liCameraCut > 0)
                {
                    // An AUTHORED jump camera: raise the stunt-camera request bit
                    // (0x02 == "first time on this jump", 0x01 == a repeat) and publish which
                    // authored camera the region asks for. MomentPlayerStunt::Update reads both.
                    maGameState.miThisFramesActionFlags |= (lbFirstTime ? 0x2 : 0x1);
                    maGameState.miActionRequestedCamera  = static_cast<s64>(liCameraCut);
                }
                else if (liCameraType == 2 || liCameraType == 0)
                {
                    // No authored camera on this jump: raise the plain "player is jumping" bit
                    // MomentPlayerJumping::Update gates its attached-rig shot on.
                    maGameState.miThisFramesActionFlags |= 0x8;
                }

                break;
            }

            // ---- 97 / 98 / 100 / 102  THE DRIVE-THRU CAMERA'S GATE -----------------------
            // ⭐⭐⭐ [drive-thru camera wave 2026-08-29] THESE FOUR ARMS ARE THE ONLY WRITERS OF
            // GameState::mbDriveThruActive IN THE WHOLE X360 IMAGE, and that flag is the gate
            // on ArbStateRoaming::ProcessActiveDrivingTransitions -> E_STATE_DRIVETHRU
            // (BrnArbStateRoaming.cpp:1059). Structurally identical to the mbCrashActive break
            // the crash camera hit yesterday: the state, its container slot and its whole shot
            // chain can be perfect and the camera still never runs, because nothing raises the
            // flag the roaming state tests.
            //
            // ⛔ THE GATE THAT STOOD HERE SAID THESE CASES "write into a part of the GameState
            // that is still opaque, or call an un-homed aggregate (... the VMX drive-thru
            // transform pipeline ...)". BOTH HALVES ARE STALE. Every field these arms touch is
            // a NAMED DWARF member of BrnDirector::GameState today --
            //   +0x050 mBaseDriveThruTransform   +0x090 mDriveThruTransform
            //   +0x0D0 mbDriveThruActive         +0x0D4 meDriveThruType
            //   +0x1BC mfHowCloseToTotalled      +0x1C0 mbRoadRageOneMoreCrashToWrecked
            // -- and the "VMX pipeline" is four 16-byte row copies of a 64-byte matrix out of a
            // serialised action payload. Read from the ASM (0x82237EA4 / 0x82237FE8 /
            // 0x822380C8 / 0x822381A8), not the pseudocode, which renders the payload base as
            // `_R30 + 8` (it is `addi r11, r30, 0x40`) and gives cases 97 and 98 the same body.
            //
            // The 144-byte shop payload, from DriveThruManager::PostShopAction:
            //   +0x00  the drive-thru region's transform (Matrix44Affine, 64 bytes)
            //   +0x40  the identity block the producer builds inline (64 bytes)
            //   +0x80.. the per-action scalars, which differ per shop -- WHICH IS WHY THE
            //           "not online" BYTE IS AT A DIFFERENT OFFSET IN EVERY ARM
            //           (gas +0x80, body +0x84, paint +0x88). Do not fold these into one arm.
            //
            // ⚠️ THE HARDCODED BASE TRANSFORM IS THE CONSOLE'S, NOT AN INVENTION. All three
            // shop arms copy payload+0x40 into mBaseDriveThruTransform and then OVERWRITE all
            // four of its rows with a compile-time matrix (a Y-rotation plus a fixed world
            // position that sits within a few metres of one real shop bay: the body/paint pair
            // use (2915.99, 2.6198201, -1590.3199), the gas arm (2624.5, 2.99, -641.42999)).
            // It is a shipped dev leftover -- the copy it discards is dead in the console too.
            // Reproduced store for store, including the discarded copy, because "tidying" it
            // away would be a behaviour change and because nothing in this tree reads
            // mBaseDriveThruTransform yet, so nobody would notice if we got it wrong.
            case 97:   // E_ACTION_BODY_SHOP_DRIVE_THRU  @0x82237EA4
            case 98:   // E_ACTION_PAINT_SHOP_DRIVE_THRU @0x822380C8
            case 100:  // E_ACTION_GAS_STATION_DRIVE_THRU @0x82237FE8
            {
                // The type the ARBITRATOR STATE switches on. ⓘ Paint shop really does publish
                // BODY_SHOP (2): `li r4,2` in BOTH the 97 and the 98 arm, so the two shops share
                // one camera shot-group. Gas station is 3 (`li r4,3`).
                const bool lbGasStation = (liActionType == 100);
                maGameState.meDriveThruType =
                    lbGasStation ? GameState::E_DRIVETHRU_GAS_STATION
                                 : GameState::E_DRIVETHRU_BODY_SHOP;

                // The two 64-byte matrix copies out of the serialised payload (allowed raw
                // access: an external action blob, not a C++ object -- see the producer).
                std::memcpy(&maGameState.mBaseDriveThruTransform, lpacPayload + 0x40,
                            sizeof(Matrix44Affine));
                std::memcpy(&maGameState.mDriveThruTransform,     lpacPayload + 0x00,
                            sizeof(Matrix44Affine));

                // ...then the compile-time base transform that discards the copy above.
                Matrix44Affine& lrBase = maGameState.mBaseDriveThruTransform;
                if (lbGasStation)
                {
                    { const Vector3 lAxis( -0.24346f,    0.0f,  -0.96991098f); lrBase.Right() = lAxis; }
                    { const Vector3 lAxis(  0.0f,        1.0f,   0.0f); lrBase.Up() = lAxis; }
                    { const Vector3 lAxis(  0.96991098f, 0.0f,  -0.24346f); lrBase.At() = lAxis; }
                    { const Vector3 lAxis(  2624.5f,     2.99f, -641.42999f); lrBase.Pos() = lAxis; }
                }
                else
                {
                    { const Vector3 lAxis( 0.61846203f, 0.0f,       -0.785815f); lrBase.Right() = lAxis; }
                    { const Vector3 lAxis( 0.0f,        1.0f,        0.0f); lrBase.Up() = lAxis; }
                    { const Vector3 lAxis( 0.785815f,   0.0f,        0.61846203f); lrBase.At() = lAxis; }
                    { const Vector3 lAxis( 2915.99f,    2.6198201f, -1590.3199f); lrBase.Pos() = lAxis; }
                }

                if (liActionType == 100)
                {
                    // `lbz r10, 0x80(r30); stbx r10, r31, r14`
                    maGameState.mbDriveThruActive = (lpacPayload[0x80] != 0);
                }
                else if (liActionType == 98)
                {
                    // `lbz r10, 0x88(r30); stbx r10, r31, r14`
                    maGameState.mbDriveThruActive = (lpacPayload[0x88] != 0);
                }
                else
                {
                    // Body shop only: the flag is the AND of the not-online byte and the
                    // "the repair did something" byte (`lbz 0x84` / `lbz 0x85`, both tested).
                    maGameState.mbDriveThruActive =
                        (lpacPayload[0x84] != 0) && (lpacPayload[0x85] != 0);

                    // ...and the repair clears the road-rage damage book-keeping:
                    //   *(+0x1C0) = *(+0x1C0) && !payload[0x85]
                    //   if (payload[0x85]) *(f32*)(+0x1BC) = 0.0
                    // (payload+0x85 is a hardcoded 1 at the producer, so on this build both
                    //  always take their repaired arm -- see PostShopAction.)
                    maGameState.mbRoadRageOneMoreCrashToWrecked =
                        maGameState.mbRoadRageOneMoreCrashToWrecked && (lpacPayload[0x85] == 0);
                    if (lpacPayload[0x85] != 0)
                        maGameState.mfHowCloseToTotalled = 0.0f;
                }

                break;
            }

            // ---- 102  E_ACTION_STOPPED_DRIVE_THRU (1 byte) -------------------------------
            // @0x822381A8, two stores and nothing else: `stbx r29, r31, r14` /
            // `stwx r29, r31, r20` with r29 == 0. This is the EXIT edge -- without it
            // mbDriveThruActive would latch on and ArbStateRoaming would re-enter
            // E_STATE_DRIVETHRU on every update after the first shop.
            // ---- 205  E_ACTION_ROAD_RAGE_PLAYER_DAMAGE (8 bytes) ------------------------
            // X360 ProcessInputQueue @0x822372F8 pseudocode 782..786: the three stores off the
            // record ({f32 how close to totalled @+0, one-more-crash @+4, totalled @+5}, the
            // same RoadRagePlayerDamageAction the GUI sees as event 348). This is the ONLY
            // writer of mfHowCloseToTotalled / mbRoadRageOneMoreCrashToWrecked outside the
            // resets, and ArbStateRoaming::ProcessPossibleFX scales the Damage_Crit hook's
            // blend by it -- the screen desaturating a step per crash in Road Rage / Marked
            // Man. Missing until 2026-09-17, so the blend stayed 0 and the hook never showed.
            // [FX-FLOW 2026-09-24] read through the record's DWARF home (BrnGameActions.h
            // RoadRagePlayerDamageAction: f32 +0x00, bool +0x04, bool +0x05, size-pinned there)
            // instead of a raw payload offset; same three reads, same widths.
            case 205:
            {
                const BrnGameState::GameStateModuleIO::RoadRagePlayerDamageAction& lrDamageAction =
                    *reinterpret_cast<const BrnGameState::GameStateModuleIO::RoadRagePlayerDamageAction*>(lpacPayload);
                maGameState.mfHowCloseToTotalled            = lrDamageAction.mfHowCloseToTotalled;       // +0x1BC
                maGameState.mbRoadRageOneMoreCrashToWrecked = lrDamageAction.mbOneMoreCrashToTotalled;   // +0x1C0
                maGameState.mbRoadRageTotalled              = lrDamageAction.mbPlayerTotalled;           // +0x1C1
                break;
            }

            case 102:
            {
                maGameState.mbDriveThruActive = false;                       // +0x0D0 = 0
                maGameState.meDriveThruType   = GameState::E_DRIVETHRU_INVALID; // +0x0D4 = 0

                break;
            }

            // ---- 58  E_ACTION_ON_STUNT_ELEMENT_COMPLETE (24 bytes) -------------------
            // ⭐⭐ THE SMASH / BILLBOARD CAMERA POST-FX REQUEST. Producer:
            // StuntManager::ProcessStuntElement @0x8239CDB0, whose 24-byte
            // OnStuntElementCompleteAction is { mID @+0x00, meStuntElementType @+0x08,
            // miCurrentCount @+0x0C, miTotalCount @+0x10, meCurrentGameMode @+0x14 }.
            // This arm, transcribed from 0x82238234..0x82238274 -- it switches on the STUNT
            // ELEMENT TYPE word at +0x08 (0 JUMP / 1 SMASH / 2 BILLBOARD):
            //     type == 1 -> flags |= 0x10   (ArbStateRoaming: "Smash_Effect")
            //     type == 2 -> flags |= 0x04   (ArbStateRoaming: "Billboard_Effect")
            // JUMP (0) raises nothing here -- the jump's camera comes from case 56 above, which
            // fires at TAKE-OFF, not at the landing completion this action reports.
            case 58:
            {
                s32 liStuntElementType = 0;
                std::memcpy(&liStuntElementType, lpacPayload + 0x08, sizeof(s32));
                if (liStuntElementType == 1)
                {
                    maGameState.miThisFramesActionFlags |= 0x10;
                }
                else if (liStuntElementType == 2)
                {
                    maGameState.miThisFramesActionFlags |= 0x04;
                }
                break;
            }

            // ================= THE SHOWTIME ARMS (crash mode) ============================
            // ⭐⭐⭐ [FX-DIRECTOR 2026-09-24] Cases 42 / 43 / 140 / 144 / 145 / 146 were missing, and
            // with them every GameState field ArbStateCrashMode reads: its Update @0x82235488
            // requests the camera's sim time scale from mfImpactTimeSloMoFactor whenever no
            // close-up runs (`lfs f0, 0x108` -> `stfs f0, 0x114(camera)` @0x822356FC), so with no
            // case 42 that factor stayed 0 and MainDirector::Update floored the sim at
            // KF_MINIMUM_SIM_TIME_SCALE (0.005x) for the whole of Showtime -- the car barely moved
            // (FX-CAMRIG live log: `mfSimTimeScale=0.000000` -> `simScale=0.005000`). Its close-up
            // requests (+0x1EA / +0x1EB) and blur requests (+0x1E9 / +0x1EC) had no writer either.
            // All six are transcribed store for store from the ARTIST asm below; the GameState
            // fields are the DWARF names (BrnDirectorGameState.h:124/:125 and ShowTimeInfo :229..:237).

            // ---- 42  E_ACTION_IMPACT_TIME_START (8 bytes) @0x82237E54 -------------------
            //     stbx r23(=1), r31, 0x338E5   -> +0x105 mbImpactTimeActive = true
            //     lfs  f0, 0(r30) ; stfsx 0x338E8 -> +0x108 mfImpactTimeSloMoFactor = record +0x00
            // The only writer of +0x108 in the image (FX-CAMRIG's scan of every ARTIST export for
            // the director-relative 211176). Producer: UpdateRoadRulesManager, 1.0 (flt_82001C98).
            case 42:
            {
                const ImpactTimeStartActionRecord& lrImpactTimeStart =
                    *reinterpret_cast<const ImpactTimeStartActionRecord*>(lpacPayload);
                maGameState.mbImpactTimeActive      = true;                                        // +0x105
                maGameState.mfImpactTimeSloMoFactor = lrImpactTimeStart.mfTimestepMultiplier;      // +0x108

                break;
            }

            // ---- 43  E_ACTION_IMPACT_TIME_END (1 byte) @0x82237E74 ----------------------
            //     stbx r29(=0), r31, 0x338E5   -> +0x105 mbImpactTimeActive = false
            // The factor is NOT touched: it keeps the last start's value.
            case 43:
            {
                maGameState.mbImpactTimeActive = false;                                            // +0x105

                break;
            }

            // ---- 140  E_ACTION_VEHICLE_HIT (36 bytes) @0x822386CC -----------------------
            //     lwz r11, 0x1C(r30) ; cmpwi 0 ; bne default     -> a combo-bonus hit requests nothing
            //     lwz r11, 8(r30) ; (mulhw 0x66666667 ...) % 10 ; cntlzw/extrwi -> == 0
            //        stbx 0x339CA  -> +0x1EA mbCrushComboThisFrame = (total hit % 10 == 0)
            //     lwz r11, 0x14(r30) ; cmpwi 0 ; bgt -> 1 else 0
            //        stbx 0x339CB  -> +0x1EB mbEarntMultiplierThisFrame = (multiplier earned > 0)
            // (both signed, as the console's cmpwi / srawi+srwi-31 truncating division are).
            // ArbStateCrashMode starts its close-up on either bit and caches +0x1EA as the
            // super-slow-mo selector.
            case 140:
            {
                const BrnGameState::GameStateModuleIO::VehicleHitAction& lrVehicleHit =
                    *reinterpret_cast<const BrnGameState::GameStateModuleIO::VehicleHitAction*>(lpacPayload);
                if (lrVehicleHit.miComboBonusEarned != 0)
                    break;

                maGameState.mShowTimeInfo.mbCrushComboThisFrame      =
                    (lrVehicleHit.miTotalVehiclesCrashed % 10) == 0;                               // +0x1EA
                maGameState.mShowTimeInfo.mbEarntMultiplierThisFrame =
                    lrVehicleHit.miScoreMultiplierEarned > 0;                                      // +0x1EB

                break;
            }

            // ---- 144  E_ACTION_JUST_BOUNCED (48 bytes) @0x8223864C ----------------------
            //     lwz r11, 0x14(r30) ; lwz r9, +0x1E0 ; cmpw r9, r11 ; blt -> 1 else 0
            //        stbx 0x339C8  -> +0x1E8 mbComboLevelIncreasedThisFrame = (old level < record's)
            //     lwz 0x14 -> stw +0x1E0 miComboLevel ; lwz 0x18 -> stwx 0x339C4 +0x1E4 miTotalVehiclesHit
            //     lbz 0x21 ; beq -> 0 ; lbz 0x23 ; bne -> 1 else 0
            //        stbx 0x339C9  -> +0x1E9 mbVehicleImpactThisFrame = (+0x21 && +0x23)
            // Record fields by the PC's JustBouncedAction names (BrnGameActions.h): +0x14
            // miCurrentComboCount, +0x18 miTotalVehiclesCrashed, +0x21 mbOnCar, +0x23 mu8EventByte7
            // (the DWARF's fourth bool, mbGoodImpact, :3442 -- the GameState header's owner names it).
            case 144:
            {
                const BrnGameState::GameStateModuleIO::JustBouncedAction& lrJustBounced =
                    *reinterpret_cast<const BrnGameState::GameStateModuleIO::JustBouncedAction*>(lpacPayload);
                GameState::ShowTimeInfo& lrShowTime = maGameState.mShowTimeInfo;

                lrShowTime.mbComboLevelIncreasedThisFrame =
                    lrShowTime.miComboLevel < lrJustBounced.miCurrentComboCount;                   // +0x1E8
                lrShowTime.miComboLevel       = lrJustBounced.miCurrentComboCount;                 // +0x1E0
                lrShowTime.miTotalVehiclesHit = lrJustBounced.miTotalVehiclesCrashed;              // +0x1E4
                lrShowTime.mbVehicleImpactThisFrame =
                    lrJustBounced.mbOnCar && (lrJustBounced.mu8EventByte7 != 0);                   // +0x1E9

                break;
            }

            // ---- 145  E_ACTION_JUST_APPLIED_EXTRA_SPIN (1 byte) @0x822386BC ------------
            //     stbx r23(=1), r31, 0x339CC   -> +0x1EC mbExtraSpinThisFrame = true
            // (DWARF 137 + the +8 band; producer ProcessGameEvents case 53, `li r5,0x91` @0x823A3E14.)
            case 145:
            {
                maGameState.mShowTimeInfo.mbExtraSpinThisFrame = true;                             // +0x1EC

                break;
            }

            // ---- 146  E_ACTION_SHOWTIME_INTRO_START (32 bytes) @0x82238608 --------------
            //     lbz r11, 0x10(r30) ; stbx 0x339CD -> +0x1ED mbInIntro = record's mbStart
            // Posted twice by DetectModeStarts: mbStart 1 arms the intro, mbStart 0 cancels it.
            case 146:
            {
                const BrnGameState::GameStateModuleIO::ShowtimeIntroAction& lrShowtimeIntro =
                    *reinterpret_cast<const BrnGameState::GameStateModuleIO::ShowtimeIntroAction*>(lpacPayload);
                maGameState.mShowTimeInfo.mbInIntro = lrShowtimeIntro.mbStart;                     // +0x1ED

                break;
            }

            // ---- 62  E_ACTION_NEW_CAR_UNLOCKED (16 bytes) ----------------------------
            case 62:
                maGameState.meJunkyardState          = GameState::E_JY_CAR_UNLOCK;  // = 3
                maGameState.mbIsRivalUnlock          = true;
                maGameState.mbNewCarUnlockedThisFrame = true;
                maGameState.miJunkyardPosIndex       = 0;
                // `ld r10, 0(r30); stdx r10, r31, 0x33968` -- the unlocked vehicle's CgsID.
                std::memcpy(&maGameState.mUnlockedVehicleType, lpacPayload + 0, sizeof(CgsID));
                break;

            // ---- 63  E_ACTION_CAR_UNLOCK_END (1 byte) --------------------------------
            case 63:
                if (maGameState.meJunkyardState == GameState::E_JY_CAR_UNLOCK)
                    maGameState.meJunkyardState = GameState::E_JY_CAR_SELECT;
                break;

            // ---- 64  E_ACTION_CAR_SELECTION_CHANGED (0x40 bytes) ---------------------
            case 64:
                if (maGameState.meJunkyardState == GameState::E_JY_INACTIVE)
                    maGameState.meJunkyardState = GameState::E_JY_CAR_SELECT;
                maGameState.mbNewCarUnlockedThisFrame = false;
                maGameState.miJunkyardPosIndex        = 0;
                maGameState.mbJunkyardPosJustChanged  = true;
                // ⭐ the ONLY writer of mJunkyardId in the image (see the GameState header).
                std::memcpy(&maGameState.mJunkyardId, lpacPayload + 0, sizeof(CgsID));
                maGameState.mbJunkyardPosIsLeft = (lpacPayload[0x30] != 0);
                break;

            // ---- 65  E_ACTION_CAR_SELECTION_CHANGED_DROPIN (16 bytes) ----------------
            case 65:
                maGameState.mbJunkyardPlayerRespawnedThisFrame = true;
                maGameState.mbJunkyardPosIsLeft = (lpacPayload[0x08] != 0);
                break;

            // ---- 73  E_ACTION_CAR_SELECT_TRANSITION_IN (2 bytes) ---------------------
            // ⭐⭐ THE ENTRY ACTION. payload[0] is "this is the transition IN"; payload[1] is
            // "there are cars to unlock". A brand-new profile has one unlocked car, so
            // CarSelectManager::StartTransitionInState @0x823929D0 posts {1,0} == INTRO_NO_CARS
            // and its EndTransitionInState @0x82392B30 posts {0,x} == CAR_SELECT.
            case 73:
                if (lpacPayload[0] != 0)
                {
                    maGameState.meJunkyardState = (lpacPayload[1] != 0)
                        ? GameState::E_JY_INTRO_UNLOCKING_CARS     // = 1
                        : GameState::E_JY_INTRO_NO_CARS;           // = 2
                }
                else
                {
                    maGameState.meJunkyardState = GameState::E_JY_CAR_SELECT;   // = 4
                }
                maGameState.mbJunkyardCarModActive = false;
                break;

            // ---- 75  E_ACTION_CAR_SELECT_READY (4 bytes) -----------------------------
            case 75:
            {
                s32 liReadyMode = 0;
                std::memcpy(&liReadyMode, lpacPayload + 0, sizeof(s32));
                if (liReadyMode == 2)
                {
                    maGameState.mbIsOnlineCarSelectActive          = true;
                    maGameState.mbHasOnlineCarSelectBeenAborted    = false;
                    maGameState.mbOnlineCarSelectCanStartRaceIntro = false;
                    maGameState.mbOnlineCarSelectMustClampToCar    = false;
                }
                break;
            }

            // ---- 76  E_ACTION_CAR_SELECT_MODIFICATION_SCREEN (8 bytes) ---------------
            case 76:
                maGameState.mbJunkyardCarModActive = (lpacPayload[0x04] != 0);
                break;

            // ---- 77  E_ACTION_CAR_SELECT_EXIT (0x20 bytes) ---------------------------
            case 77:
                CGS_ASSERT_AT(lpAction != 0, "lpExitAction", CGS_ARTIST_FILE, 1410);   // BrnMainDirector.cpp:1410
                if (lpacPayload[0x10] != 0)
                {
                    maGameState.mbIsOnlineCarSelectActive = false;
                }
                else
                {
                    maGameState.meJunkyardState        = GameState::E_JY_INACTIVE;
                    maGameState.mbJunkyardCarModActive = false;
                }
                break;

            // ---- 85  (1 byte) --------------------------------------------------------
            case 85:
                maGameState.mbOnlineCarSelectCarIsShowable = (lpacPayload[0] != 0);
                break;

            // ================= THE EVENT-STATE JOURNAL ARMS ==============================
            // Every arm below pushes GameState::mEventState, GameState::meEventType, or both.
            // Together with HandlePrepareForModeAction they are the journal's ONLY producers;
            // with them gated, the journal never left the ACTIVE that GameState::Clear seeds,
            // so ArbStateRoaming's INTRO and POST_EVENT ladders could not fire and the race-
            // intro / post-event cameras were unreachable however well they worked.
            // The push itself is DataJournal<EEventState,2>::SetCurrent in every case (the
            // console open-codes `idx = (idx + 1) % 2; entries[idx] = v; if (size < 2) ++size`,
            // which is that member's body).

            // ---- 23  E_ACTION_PREPARE_FOR_MODE (0x8E0 bytes) -------------------------
            case 23:
                HandlePrepareForModeAction(
                    reinterpret_cast<const BrnGameState::GameStateModuleIO::PrepareForModeAction*>(lpacPayload), lpIO);
                break;

            // ---- 24  E_ACTION_BROADCAST_MODE_FINISH_LINES (48 bytes) --------------------
            // ⭐ [FX-FLOW 2026-09-24, NEW-FINISHLINE] THE ONLY RETAIL WRITER of
            // GameState::mFinishLineID (+0x160) and mFinishLineNorthmostDir (+0x170).
            // ModeManager::PrepareForMode posts the event's finish landmark -- its BoxRegion and
            // its id -- once per prepare, right after the action-23 post (so this arm always runs
            // after case 23 above in the same drain). The post-event camera keys its shot group
            // off the id: ArbStatePostEvent::Prepare `ld r5,0x160` @0x8226E268 ->
            // DirectorResourceManager::GetEventCompletionShots, and PickAppropriateShot @0x8221A34C.
            // With this arm absent the id kept GameState::Clear's 0, so every offline race finish
            // fired "Unknown finish line" (BrnDirectorResourceManager.cpp:325 -- a dev assert,
            // which PAUSES the PC build) and fell back to the plain race group.
            // Console @0x82238738..0x82238764, store for store:
            //     ld    r11, 0x28(r30)                  ; record->mFinishLineID
            //     stdx  r11, r31, 0x33940               ; GameState +0x160 (GameState @ +0x337E0)
            //     bl    BoxRegion::ComputeDirection     ; sret r3 = stack, r4 = r30 = &record->mBoxRegion
            //     stvx  v0, r31, 0x33950                ; GameState +0x170
            // No gate, no assert. The only other store to +0x160 in the image is the
            // mbDebugTestFinishLines debug-render walk at this function's tail (0x82238EC0) --
            // a DirectorModule debug toggle, not a retail path.
            case 24:
            {
                const BrnGameState::GameStateModuleIO::BroadcastModeFinishLinesAction& lrFinishLinesAction =
                    *reinterpret_cast<const BrnGameState::GameStateModuleIO::BroadcastModeFinishLinesAction*>(lpacPayload);

                maGameState.mFinishLineID           = lrFinishLinesAction.mFinishLineID;                // +0x160
                maGameState.mFinishLineNorthmostDir = lrFinishLinesAction.mBoxRegion.ComputeDirection(); // +0x170

                break;
            }

            // ---- 29  E_ACTION_START_MODE_INTRO (604 bytes) ---------------------------
            // ⭐ THE RACE-INTRO TRIGGER. mbDoIntro is the producer's own
            // `mfDurationSeconds > 0.0f`: an event WITH an intro goes to INTRO (which is what
            // ArbStateRoaming::ProcessActiveDrivingTransitions turns into ArbStateRaceIntro);
            // an event without one goes straight to ACTIVE.
            case 29:
            {
                const BrnGameState::GameStateModuleIO::StartModeIntroAction& lrIntroAction =
                    *reinterpret_cast<const BrnGameState::GameStateModuleIO::StartModeIntroAction*>(lpacPayload);

                if (!lrIntroAction.mbDoIntro)
                {
                    maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_ACTIVE);
                    maGameState.mbGoToCrashModeAfterIntro = false;          // +0x11C
                    break;
                }

                maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_INTRO);

                maGameState.muNumberOfCarsInIntro = static_cast<u32>(lrIntroAction.mFlybyData.miNumberOfCars);
                maGameState.mfStateTimeLeft       = lrIntroAction.mfDurationSeconds;   // +0x13C
                CGS_ASSERT_AT(maGameState.muNumberOfCarsInIntro <=
                               static_cast<u32>(BrnGameState::GameStateModuleIO::FlybyRivalData::KI_MAX_CARS_IN_FLYBY),
                           "mGameState.muNumberOfCarsInIntro <= (uint32_t)BrnGameState::GameStateModuleIO::FlybyRivalData::KI_MAX_CARS_IN_FLYBY", CGS_ARTIST_FILE, 1026);

                // The console walks the record through FlybyData's indexed accessor; that
                // accessor is non-const in this tree and the queue hands out a const record, so
                // the walk reads the (public) slot array directly. Same slots, same asserts.
                for (u32 luRivalIndex = 0; luRivalIndex < maGameState.muNumberOfCarsInIntro; ++luRivalIndex)
                {
                    const EActiveRaceCarIndex leRaceCarIndex =
                        lrIntroAction.mFlybyData.mRivalsToShow[luRivalIndex].meRaceCarIndex;
                    CGS_ASSERT_AT(leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                               "lpIntroAction->mFlybyData.GetCarFlybyData(luRivalIndex)->meRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 1030);
                    CGS_ASSERT_AT(leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                               "lpIntroAction->mFlybyData.GetCarFlybyData(luRivalIndex)->meRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 1031);
                    maGameState.maeIntroCarID[luRivalIndex] = leRaceCarIndex;          // +0x110
                }
                break;
            }

            // ---- 30  E_ACTION_STOP_MODE_INTRO / 47  E_ACTION_SET_COUNTDOWN -----------
            // The same COUNTDOWN push, split by mode: the intro's END starts the countdown for
            // every mode EXCEPT the four below, and for those four the explicit countdown
            // action does it instead. FLAG: the membership is the console's literal comparison
            // set; why those four and not the whole online range is not recovered.
            case 30:
            case 47:
            {
                const s32 leEventType = maGameState.meEventType;
                const bool lbCountdownComesFromCountdownAction =
                    (leEventType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE)     ||
                    (leEventType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE) ||
                    (leEventType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN)||
                    (leEventType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END);

                if (lbCountdownComesFromCountdownAction != (liActionType == 47))
                    break;

                maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_COUNTDOWN);

                // ⭐ (2026-09-27, L3 RACEINTRO) `mr r3, r31 ; lwz r4, 0x3B0+arg_1C(r1) ; bl 0x8221A3A8` right after
                // the push, in both arms (0x82237B00..0x82237B08 / 0x82237B90..0x82237B98): the countdown take's
                // TRAFFIC_LIGHT interval frames the start light through the space this computes. It was a GATE
                // comment, so that interval projected through GameState::Clear's identity -- under the map.
                CalcTrafficLightSpace(lpIO);
                break;
            }

            // ---- 12 / 33 / 34  the ACTIVE pushes ------------------------------------
            // 33 is E_ACTION_STOP_MODE_COUNTDOWN and 34 E_ACTION_START_PLAYING_MODE: the event
            // goes live. 12 is the online car-select ABORT (it clears the car-select latch and
            // raises the aborted one before making the same push). FLAG: 12 has no recovered
            // enumerator name.
            case 12:
                maGameState.mbIsOnlineCarSelectActive       = false;        // +0x1A5
                maGameState.mbHasOnlineCarSelectBeenAborted = true;         // +0x1A6
                maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_ACTIVE);
                break;

            case 33:
            case 34:
                maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_ACTIVE);
                break;

            // ---- 37  E_ACTION_SHOW_MODE_RESULTS (232 bytes) --------------------------
            // ⭐ THE POST-EVENT TRIGGER, and the only writer of mbWonLastEvent -- which is what
            // ArbStatePostEvent::PickAppropriateShot picks its take from, so this arm feeds both
            // halves of the post-event camera.
            case 37:
            {
                const BrnGameState::GameStateModuleIO::ShowModeResultsAction& lrResults =
                    *reinterpret_cast<const BrnGameState::GameStateModuleIO::ShowModeResultsAction*>(lpacPayload);

                maGameState.mbWonLastEvent =
                    (lrResults.mu8FieldE0 != 0) &&
                    (lrResults.mu8FieldE1 == 0) &&
                    (lrResults.mu8FieldE3 == 0) &&
                    ((lrResults.mu8FieldE2 == 0) ||
                     (lrResults.meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE));

                if (lrResults.mu8FieldE5 != 0)
                    maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_POST_EVENT);
                break;
            }

            // ---- 39  E_ACTION_STOP_MODE (24 bytes) ----------------------------------
            // The event teardown: back to ACTIVE (i.e. "no event state"), meEventType cleared to
            // E_MODE_NONE, and the per-event presentation block reset.
            case 39:
            {
                CGS_ASSERT_AT(lpAction != 0, "lpStopModeAction", CGS_ARTIST_FILE, 1116);
                const BrnGameState::GameStateModuleIO::StopModeAction& lrStopAction =
                    *reinterpret_cast<const BrnGameState::GameStateModuleIO::StopModeAction*>(lpacPayload);

                // Skipped while the online post-event owns the camera, so stopping the mode
                // behind the results screen does not cut the post-event take short.
                if (!mbWaitingForOnlinePostEventFinish)
                    maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_ACTIVE);

                maGameState.mbGoToCrashModeAfterIntro = false;              // +0x11C
                // Slow motion comes back offline, and online only once the last round is done.
                maGameState.mbCanUseSlomo = (lrStopAction.mu8Field10 == 0) ||
                                            (lrStopAction.mu8Field12 != 0);  // +0x100
                maGameState.meEventType   = BrnGameState::GameStateModuleIO::E_MODE_NONE;

                maGameState.mfHowCloseToTotalled            = 0.0f;          // +0x1BC
                maGameState.meTargetRaceCarIndex            = E_ACTIVE_RACE_CAR_INDEX_0;   // +0x140
                maGameState.meTargetVehicleRefType          = VehicleRef::E_PLAYER_CAR;    // +0x144
                maGameState.mbRoadRageOneMoreCrashToWrecked = false;         // +0x1C0
                maGameState.mbRoadRageTotalled              = false;         // +0x1C1
                maGameState.mShowTimeInfo.Clear();

                maGameState.mbStartingFreeburnDueToPlayerJoinThisFrame =
                    (lrStopAction.mu8Field15 != 0);                           // +0x1C8
                break;
            }

            // ================= THE REST OF THE CONSOLE'S ARMS (crash-parity audit) =========
            // [FX-DIRECTOR 2026-09-24] Every arm below was on the gated list with the blanket
            // reason "writes into a part of the GameState that is still opaque". MEASURED AND
            // STALE: every field they write is a named DWARF member of BrnDirector::GameState.
            // Transcribed store for store from the ARTIST asm (GameState = MainDirector + 0x337E0;
            // r23 = 1 and r29 = 0 for the whole function, 0x82237500 / 0x82237330).

            // ---- 0  E_ACTION_RESET_PLAYER_CAR (80 bytes) @0x82238478 -------------------
            //     lbz r11, 0x42(r30) ; stbx r11, 0x33931   -> +0x151 mbShouldResetPlayerCameraThisFrame
            // Record +0x42 is DWARF ResetPlayerCarAction::mbResetPlayerCamera (BrnGameActions.h:669;
            // HandleChangePlayerCarEvent posts it from
            // ChangePlayerCarEvent::mbResetPlayerCamera). Per-frame (ResetPerFrameData, 0x82237360).
            // Consumer: Arbitrator::Update @0x8226ADE0 -> SharedCameraContainer::mbUseGameplayExternal.
            // Read by offset: the record is alignas(16) and the queue does not align payloads.
            case 0:
            {
                CGS_STATIC_ASSERT((offsetof(BrnGameState::GameStateModuleIO::ResetPlayerCarAction, mbResetPlayerCamera) == 0x42),
                              "the console reads the reset-camera byte at record +0x42");
                maGameState.mbShouldResetPlayerCameraThisFrame =
                    (lpacPayload[offsetof(BrnGameState::GameStateModuleIO::ResetPlayerCarAction, mbResetPlayerCamera)] != 0);

                break;
            }

            // ---- 53  E_ACTION_PLAYER_HIT_RIVAL / 54  E_ACTION_RIVAL_HIT_PLAYER (12 bytes) ----
            //     53 @0x822384E8: stbx 1 -> 0x33991 (+0x1B1) ; stbx 1 -> 0x33992 (+0x1B2)
            //     54 @0x82238504: stbx 1 -> 0x33991 (+0x1B1) ; stbx 0 -> 0x33992 (+0x1B2)
            // No payload read. Both per-frame. Consumer: ArbStateRoaming::ProcessPossibleFX.
            case 53:
            {
                maGameState.mbPlayerAndRivalImpactOccured = true;                                  // +0x1B1
                maGameState.mbPlayerWonImpactAgainstRival = true;                                  // +0x1B2

                break;
            }
            case 54:
            {
                maGameState.mbPlayerAndRivalImpactOccured = true;                                  // +0x1B1
                maGameState.mbPlayerWonImpactAgainstRival = false;                                 // +0x1B2

                break;
            }

            // ---- 107  E_ACTION_ON_TRAFFIC_CHECKING (2 bytes) @0x82238520 ----------------
            //     stbx 1 -> 0x33993 (+0x1B3 mbPlayerCheckedTraffic). No payload read; per-frame.
            case 107:
            {
                maGameState.mbPlayerCheckedTraffic = true;                                         // +0x1B3

                break;
            }

            // ---- 120  E_ACTION_SHUTDOWN (24 bytes) @0x82237E44 -------------------------
            //     stbx 1 -> 0x338BC (+0xDC mbIsShutdown). No payload read. NOT per-frame: the
            //     inactive arm of case 6 (the takedown camera ending) is what clears it.
            // Consumer: ArbStateTakedown (the shutdown camera / its shot selection).
            case 120:
            {
                maGameState.mbIsShutdown = true;                                                   // +0xDC

                break;
            }

            // ---- 132  E_ACTION_HUD_MESSAGE_STUNT_PERFORMED (DWARF 242; 24 bytes) @0x82238530 --
            //     lwz r11, 0xC(r30) ; cmpwi 0 ; bgt -> 1 else 0 ; stbx 0x33995 (+0x1B5)
            // The record is DWARF HUDMessageStuntPerformed { StuntInfo mStuntInfo; } (h:4528);
            // +0xC is StuntInfo::miStuntMultiplier (StuntModeScoring stores it there, `stw r3,
            // 0xC(r31)`). Producer: HUDMessageLogic::GenerateStuntMessage (`li r5, 0x84`). Per-frame.
            case 132:
            {
                CGS_STATIC_ASSERT((offsetof(BrnGameState::StuntInfo, miStuntMultiplier) == 0x0C),
                              "the console reads the stunt multiplier at record +0x0C");
                const BrnGameState::StuntInfo& lrStunt =
                    *reinterpret_cast<const BrnGameState::StuntInfo*>(lpacPayload);
                maGameState.mbPlayerPerformedStunt = lrStunt.miStuntMultiplier > 0;               // +0x1B5

                break;
            }

            // ---- 150  E_ACTION_GAME_TRAINING_PAUSE / 151  ..._UNPAUSE (DWARF 142/143) ----
            //     150 @0x82237E84: stbx 1 -> 0x339A2 (+0x1C2 mbTrainingPause)
            //     151 @0x82237E94: stbx 0 -> 0x339A2
            // Producer: TrainingManager (0x96 / 0x97). Not per-frame.
            case 150:
            {
                maGameState.mbTrainingPause = true;                                                // +0x1C2

                break;
            }
            case 151:
            {
                maGameState.mbTrainingPause = false;                                               // +0x1C2

                break;
            }

            // ---- 215  E_ACTION_PAYBACK_ACTIVATED (12 bytes) @0x82238488 ----------------
            //     the console asserts the record ("lpAction", BrnMainDirector.cpp:1437, r5 0x59D)
            //     stbx 1 -> 0x338D0 (+0xF0 mbPaybackActive) ; lwz 0(r30) -> 0x338D4 (+0xF4)
            case 215:
            {
                CGS_ASSERT_AT(lpAction != 0, "lpAction", CGS_ARTIST_FILE, 1437);
                const BrnGameState::GameStateModuleIO::PaybackActivatedAction& lrPayback =
                    *reinterpret_cast<const BrnGameState::GameStateModuleIO::PaybackActivatedAction*>(lpacPayload);
                maGameState.mbPaybackActive     = true;                                            // +0xF0
                maGameState.meActivePaybackType = lrPayback.mePaybackType;                         // +0xF4

                break;
            }

            // ---- 216  E_ACTION_PAYBACK_OVER (1 byte) @0x822384C8 -----------------------
            //     stbx 0 -> 0x338D0 (+0xF0) ; li r11, 3 ; stwx -> 0x338D4 (+0xF4)
            // 3 is the "no payback" sentinel GameState::Clear also stores (E_PAYBACK_TYPE_COUNT, the one
            // value ArbStateRoaming asserts it never plays).
            case 216:
            {
                maGameState.mbPaybackActive     = false;                                           // +0xF0
                maGameState.meActivePaybackType = BrnNetwork::E_PAYBACK_TYPE_COUNT;    // +0xF4 = 3

                break;
            }

            // ---- 218  E_ACTION_SOUND_TRIGGER (32 bytes) @0x82238550 --------------------
            //     lwz r28, 0x10(r30)                     SoundTriggerAction::mEntityId
            //     AllVehicleData::GetPlayer(this + 0x12C80) ; lwz 0x3C8 ; cmplw ; bne -> skip
            //                                            the player's RaceCarState::mEntityId
            //     lwz 0x14(r30) ; cmpwi 1 ; bne -> skip  meResultType == E_TYPE_AT_ENTITY
            //     lwz 0x18(r30) ; six single-bit tests (bits 0..5, 0x8223857C..0x822385C0)
            //     any set -> stbx 1 -> 0x338D8 (+0xF8 mbPlayerInTunnel)
            // Per-frame. Producer: TriggerQueryManager::PreWorldUpdate's maSoundActions drain
            // (0x8239F848, `li r5, 0xDA`).
            case 218:
            {
                CGS_STATIC_ASSERT((offsetof(BrnGameState::GameStateModuleIO::SoundTriggerAction, mEntityId) == 0x10 &&
                              offsetof(BrnGameState::GameStateModuleIO::SoundTriggerAction, meResultType) == 0x14 &&
                              offsetof(BrnGameState::GameStateModuleIO::SoundTriggerAction, muActiveTriggers) == 0x18),
                              "the console reads the sound trigger's entity / type / bits at +0x10 / +0x14 / +0x18");
                const BrnGameState::GameStateModuleIO::SoundTriggerAction& lrTrigger =
                    *reinterpret_cast<const BrnGameState::GameStateModuleIO::SoundTriggerAction*>(lpacPayload);
                if (static_cast<u32>(lrTrigger.mEntityId) == static_cast<u32>(mAllVehicleData.GetPlayer().mRaceCarState.mEntityId) &&
                    lrTrigger.meResultType == BrnGameState::GameStateModuleIO::SoundTriggerAction::E_TYPE_AT_ENTITY)
                {
                    const u32 luActiveTriggers = lrTrigger.muActiveTriggers;
                    if ((luActiveTriggers & 0x01) != 0 || (luActiveTriggers & 0x02) != 0 ||
                        (luActiveTriggers & 0x04) != 0 || (luActiveTriggers & 0x08) != 0 ||
                        (luActiveTriggers & 0x10) != 0 || (luActiveTriggers & 0x20) != 0)
                    {
                        maGameState.mbPlayerInTunnel = true;                                       // +0xF8
                    }
                }

                break;
            }

            // ---- 224  E_ACTION_CAR_ADDITION_PRESENTATION_END (DWARF 216) @0x822382C0 ----
            //     stbx 0 -> 0x33932 (+0x152 mbNewCarAdded) ; stfsx f31 -> 0x33934 (+0x154)
            // f31 is flt_82001CC0 == 0.0 (0x82237340, the same register ResetPerFrameData stores).
            // meAddedCarID (+0x158) is not touched.
            case 224:
            {
                maGameState.mbNewCarAdded                       = false;                          // +0x152
                maGameState.mfCarAddedPresentationTimeRemaining = 0.0f;                           // +0x154

                break;
            }

            // ---- 113  E_ACTION_RACE_CAR_REACHED_CHECKPOINT (16 bytes) @0x822385D4 --------
            //     ⭐ UN-GATED 2026-09-24 (crash parity FX-DIRECTOR) with the input's global race-car
            //     table (BridgeWorldToDirector step 8 publishes it now).
            //     lwz r4, 4(r30)                          meGlobalRaceCarIndex
            //     addi r3, <input>, 0x10 ; bl 0x821F46C8  GlobalRaceCarInterface::GetActiveRaceCarIndex
            //     bl InputBuffer::GetPlayerCarIndex (0x82206E48) ; cmpw ; bne -> skip
            //     stbx r23(=1) -> 0x33994 (+0x1B4 mbPlayerHitCheckpointThisFrame)
            // Every car's checkpoint posts one (ModeManager::TransmitAndIncrementCheckPointsReached);
            // only the player's raises the flag. Its reader is ArbStateRoaming::ProcessPossibleFX's
            // "Checkpoint" hook, in event types 10 / 11 / 13 / 15 / 16. Per-frame (ResetPerFrameData).
            case 113:
            {
                CGS_STATIC_ASSERT((offsetof(BrnGameState::GameStateModuleIO::RaceCarReachedCheckpointAction,
                                       meGlobalRaceCarIndex) == 0x04),
                              "the console reads the checkpoint action's global race-car index at +0x04");
                const BrnGameState::GameStateModuleIO::RaceCarReachedCheckpointAction& lrCheckpoint =
                    *reinterpret_cast<const BrnGameState::GameStateModuleIO::RaceCarReachedCheckpointAction*>(lpacPayload);
                // The console converts first, then fetches the player's index (0x822385E0, 0x822385EC).
                const EActiveRaceCarIndex leCheckpointCar =
                    lpInput->GetGlobalRaceCarInterface()->GetActiveRaceCarIndex(lrCheckpoint.meGlobalRaceCarIndex);
                const EActiveRaceCarIndex lePlayerCar = lpInput->GetPlayerCarIndex();
                if (leCheckpointCar == lePlayerCar)
                {
                    maGameState.mbPlayerHitCheckpointThisFrame = true;                            // +0x1B4
                }

                break;
            }

            // ---- 223  E_ACTION_CAR_ADDITION_PRESENTATION_START (DWARF 215) @0x82238278 --
            //     ⭐ UN-GATED 2026-09-24 (crash parity FX-DIRECTOR), as 113.
            //     lbz 0x18(r30) ; beq -> skip             mbDoCamera
            //     stbx r23(=1) -> 0x33932 (+0x152 mbNewCarAdded)
            //     lfs 0x14(r30) -> stfsx 0x33934          (+0x154 mfCarAddedPresentationTimeRemaining)
            //     lwz r4, 0x10(r30) ; GetActiveRaceCarIndex(input + 0x10) -> stwx 0x33938 (+0x158 meAddedCarID)
            // The online new-car presentation; MomentSharedInfo reads +0x152 / +0x158.
            case 223:
            {
                const CarAdditionPresentationStartActionRecord& lrAddition =
                    *reinterpret_cast<const CarAdditionPresentationStartActionRecord*>(lpacPayload);
                if (lrAddition.mbDoCamera)
                {
                    maGameState.mbNewCarAdded                       = true;                           // +0x152
                    maGameState.mfCarAddedPresentationTimeRemaining = lrAddition.mfPresentationDuration; // +0x154
                    maGameState.meAddedCarID =
                        lpInput->GetGlobalRaceCarInterface()->GetActiveRaceCarIndex(lrAddition.meAddedCarGlobalIndex); // +0x158
                }

                break;
            }

            default:
                // The console's own default arm, plus the GATED cases listed in the banner.
                break;
            }

            liActionType = lpQueue->GetNextEvent(lpAction, &lpAction, &liActionSize);
        }

        // 0x822387FC..0x82238868 -- THE THREE waiting -> receivedThisFrame HANDSHAKES.
        // PostGuiUpdate raises the *waiting* bit on the frame the GUI event lands; the NEXT
        // ProcessInputQueue clears it and raises the *receivedThisFrame* bit, which
        // ResetPerFrameData drops again one frame later. That one-frame delivery contract is
        // the shape consumers depend on, so it is reproduced exactly.
        if (maGameState.mbJunkyardSelectionChangedMessageWaiting)
        {
            maGameState.mbJunkyardSelectionChangedMessageWaiting = false;
            maGameState.mbJunkyardSelectionChangedMessageReceivedThisFrame = true;
        }
        if (maGameState.mbJunkyardCarUnlockTickedClosedThisFrameMessageWaiting)
        {
            maGameState.mbJunkyardCarUnlockTickedClosedThisFrameMessageWaiting = false;
            maGameState.mbJunkyardCarUnlockTickedClosedThisFrame = true;
        }
        if (maGameState.mbRankUpMessageWaiting)
        {
            maGameState.mbRankUpMessageWaiting           = false;
            maGameState.mbRankUpMessageReceivedThisFrame = true;
        }

        // 0x8223886C..0x82238888 -- `lbzx +0x35431 ; beq ; stbx r29(=0), 0x338E0`: while the
        // director's mbForceSloMoNotAllowed latch is up, slow motion is withdrawn every drain.
        if (mbForceSloMoNotAllowed)
        {
            maGameState.mbCanUseSlomo = false;                              // +0x100
        }

        // ⚠️ GATE: the debug-render tail (0x82238A40.., gated on the flag-tail bytes +0x3543E /
        //   +0x3543F and a DebugInterface draw of the event journal) -- development-only drawing.
        //
        // ⭐⭐⭐ THE CRASH-ACTIVE LEG IS LANDED (2026-08-29, crash-camera wave). It is the ONLY
        // writer of GameState::mbCrashActive in the whole image -- an image-wide scan of every
        // ARTIST export for the director-relative offset 211161 (== maGameState +0xF9) returns
        // exactly this function -- and mbCrashActive is the gate on ArbStateRoaming::
        // ProcessPossibleStateChanges' crash edge. While this leg was absent the arbitrator
        // could NEVER attempt E_STATE_CRASHING, no matter what the world did, so the entire
        // crash camera was unreachable out of a build that was green and asserted nothing.
        // (CONTROL for "no writer": the same scan over the tree found 13 assignments to the
        //  neighbouring meEventType and 1 to mbPlayerWasTakenDown, so it does find writers when
        //  they exist. mbCrashActive returned zero.)
        //
        // ⛔⛔ IT SHIPS WITH BrnArbStateCrashing.cpp, IN ONE COMMIT, AND MUST STAY THAT WAY.
        // Until that file existed, E_STATE_CRASHING's container slot was
        // `class ArbStateCrashing : public ArbitratorState {};` -- an empty shell whose
        // inherited Update never writes meState and which has no exit edge. Landing this leg
        // alone would have handed the first crash of the session to that shell and frozen the
        // camera for the rest of the run, out of a green build. The previous wave reasoned that
        // from the shape and deliberately did NOT test it; this commit removes the shell rather
        // than testing it.
        //
        // The block, off the asm (pseudocode 854-873 @0x822372F8). The published record's +1098
        // is Camera::VehicleInfo::mRaceCarState.mbCrashing, pinned twice independently:
        // BrnVehicleEvents.h:88 maps serialised @1098 back to physics +0x710, and
        // ArbStateCrashing::CanRun @0x821F6258 is nothing but
        // `lwz r11, 0x48(info) / lbz r3, 0x44A(r11)` on that same byte off mpPlayerCar. The
        // 1264 stride Hex-Rays prints is 0x4F0 == sizeof the published VehicleInfo, i.e. the
        // ordinary indexed read this function already makes -- no offset arithmetic needed.
        {
            const BrnDirector::Camera::VehicleInfo* lpRaceCars = lpInput->GetRaceCarInfo();
            const s32 liPlayerCarIndex = static_cast<s32>(lpInput->GetPlayerCarIndex());

            const bool lbPlayerCarCrashing =
                (lpRaceCars != 0 && liPlayerCarIndex >= 0)
                    ? lpRaceCars[liPlayerCarIndex].mRaceCarState.mbCrashing
                    : false;

            // The crash just ENDED: drop the takedown latch so the next one starts clean.
            if (maGameState.mbCrashActive && !lbPlayerCarCrashing)
            {
                maGameState.mbPlayerWasTakenDown = false;              // +0x1C3
            }


            maGameState.mbCrashActive = lbPlayerCarCrashing;           // +0x0F9

            if (maGameState.mbCrashActive)
            {
                // Count the crash window down by this frame's SIM timestep. The console spells
                // it `-((timer[+32] * timer[+28]) - mfCrashTimeRemaining)`, which is this
                // subtraction; timer +28/+32 are the SIM TimerStatus' base step and multiplier,
                // i.e. GetSimTimerStatus()->GetCurrentTimeStep() -- the same accessor
                // UpdateArbitrator already uses for lfSimTimestep, reached by name.
                maGameState.mfCrashTimeRemaining -=
                    lpInput->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();
            }
            else
            {
                // Not crashing: reload the window (flt: 6.0). ⭐ This value is what
                // ArbStateCrashing::Update turns into SelectNormalCrashCamera's
                // lbTooLateToSwitchCameras (`<= 1.0f`), so the countdown is load-bearing, not
                // cosmetic -- it is what stops the director cutting to a fresh camera in the
                // last second of a crash.
                maGameState.mfCrashTimeRemaining = KF_CRASH_TIME_WINDOW;
            }
        }

        // 0x8223893C..0x82238A3C -- THE TWO INACTIVITY CLOCKS and the been-active latch
        // (GameState +0x148 / +0x14C / +0x150). Each clock runs on the SIM timestep
        // (`lfs 0x20 ; lfs 0x1C ; fmadds` off GetTimerStatusInterface() -- the same sim step the
        // crash window above counts down by) and is zeroed (f31 == flt_82001CC0 == 0.0) by any
        // pad input or a paused sim; the player clock is also zeroed by the player's engine
        // (VehicleInfo +0x4E6 mbEngineOn), which latches mbPlayerBeenActive. Consumers:
        // ArbStateRoaming's picture-paradise idle entry and ArbStateCarSelect's orbit.
        {
            const DirectorIO::ControlInput* lpControl = lpInput->GetControll();
            const bool lbAnyInput  = lpControl->mbAnyInput;                  // lbz 0(GetControll())
            const bool lbSimPaused = lpInput->IsSimPaused();                 // lbz 0x7AC8(input)
            const f32  lfSimTimestep =
                lpInput->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();

            // The player's VehicleInfo, read the way the crash block above reads it (the console
            // indexes the published array without a guard; the host guard is the same one).
            const BrnDirector::Camera::VehicleInfo* lpRaceCars = lpInput->GetRaceCarInfo();
            const s32 liPlayerCarIndex = static_cast<s32>(lpInput->GetPlayerCarIndex());
            const bool lbEngineOn =
                (lpRaceCars != 0 && liPlayerCarIndex >= 0)
                    ? lpRaceCars[liPlayerCarIndex].mbEngineOn
                    : false;

            if (lbAnyInput || lbSimPaused)
                maGameState.mfPadInactiveTime = 0.0f;                         // +0x148
            else
                maGameState.mfPadInactiveTime += lfSimTimestep;

            if (lbEngineOn || lbAnyInput || lbSimPaused)
                maGameState.mfPlayerInactiveTime = 0.0f;                      // +0x14C
            else
                maGameState.mfPlayerInactiveTime += lfSimTimestep;

            if (lbEngineOn)
                maGameState.mbPlayerBeenActive = true;                        // +0x150
        }
    }



    // ------------------------------------------------------------------------
    // UpdateCameraBehavioursPreScene (ARTIST 0x82255318; PS3 BrnDirectorModule.cpp:2027)
    // ------------------------------------------------------------------------
    // Stages the frame's timestep, reference spaces, rotation controllers and the behaviours' shared info, updates every
    // live behaviour and lets their collision policies request this frame's scene queries.
    void MainDirector::UpdateCameraBehavioursPreScene(const DirectorInputOutput* lpIO, EActiveRaceCarIndex lePlayerCarIndex)
    {
        CGS_ASSERT_AT(lpIO->mpInputBuffer->GetTimerStatusInterface()->GetGameTimerStatus()->IsRunning(),
                      "lDirectorSharedInfo.mpInput->GetTimerStatusInterface()->GetGameTimerStatus()->IsRunning()", CGS_ARTIST_FILE, 1815);
        f32 lfGameTimestep = lpIO->mpInputBuffer->GetTimerStatusInterface()->GetGameTimerStatus()->GetCurrentTimeStep();

        f32 lfWorldTimestep;
        f32 lfWorldNoSlomoTimestep;
        if (!lpIO->mpInputBuffer->IsSimPaused())
        {
            lfWorldTimestep        = lpIO->mpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();
            lfWorldNoSlomoTimestep = lpIO->mpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetBaseTimeStep();
        }
        else
        {
            lfWorldTimestep        = 0.0f;
            lfWorldNoSlomoTimestep = 0.0f;
        }
        if (mbDebugZeroTimestep)
        {
            lfGameTimestep         = 0.0f;
            lfWorldTimestep        = 0.0f;
            lfWorldNoSlomoTimestep = 0.0f;
        }

        BrnDirector::Timestep lTimestep;
        lTimestep.Set(lfGameTimestep, lfWorldTimestep, lfWorldNoSlomoTimestep, lfGameTimestep, lfWorldTimestep,
                      lfWorldNoSlomoTimestep);

        const bool lbCanHaveDebugControllerFocus = true;

        ICE::CameraSpaceHandler lSpace;
        lSpace.Construct(mAllVehicleData.GetPlayer().mRaceCarState.mTransform,
                         mAllVehicleData.GetNearestRaceCarToPlayer(1u).mRaceCarState.mTransform,
                         maGameState.mTrafficLightSpace,
                         mICESceneSpace,
                         mAllVehicleData.GetPlayerImpactSpace(),
                         mAllVehicleData.GetPlayerHeadingSpace(),
                         mAllVehicleData.GetPlayerLooseHeadingSpace(),
                         mAllVehicleData.GetNearestRaceCarToPlayer(1u).mRaceCarState.mTransform,
                         &mArbitrator.GetSharedCameras().mGameplayExternal);

        mRotationController.Update(lTimestep.Get(BrnDirector::Timestep::E_GAME),
                                   lpIO->mpInputBuffer->GetControll()->mCameraModifier,
                                   lpIO->mpInputBuffer->GetControll()->mbLookback,
                                   lpIO->mpInputBuffer->IsSimPaused());
        mSphericalRotationController.Update(lTimestep.Get(BrnDirector::Timestep::E_GAME),
                                            lpIO->mpInputBuffer->GetControll()->mCameraModifier,
                                            lpIO->mpInputBuffer->GetControll()->mbLookback,
                                            lpIO->mpInputBuffer->IsSimPaused(),
                                            -10.0f /* 0x82001B48, PS3 KF_PITCH_MIN */,
                                            10.0f /* 0x82004A20, PS3 KF_PITCH_MAX */);

        Camera::BehaviourSharedInfo lBehaviourSharedInfo;
        lBehaviourSharedInfo.mpDirectorResourceManager = lpIO->mpResourceManager;
        lBehaviourSharedInfo.mpEffectInterface         = &mEffectInterface;
        lBehaviourSharedInfo.mfCrashTimeRemaining      = 3.0f;
        lBehaviourSharedInfo.mpDebugLog                = &mDebugLog;
        lBehaviourSharedInfo.mpDebugPrinter            = &mBehaviourDebugPrinter;
        lBehaviourSharedInfo.mUsedRaceCars             = *lpIO->mpInputBuffer->GetUsedRaceCars();
        lBehaviourSharedInfo.mpRaceCars                = lpIO->mpInputBuffer->GetRaceCarInfo();
        lBehaviourSharedInfo.mePlayerCarIndex          = lePlayerCarIndex;
        lBehaviourSharedInfo.mpAllVehicleData          = &mAllVehicleData;
        lBehaviourSharedInfo.mPlayerInfo               = lBehaviourSharedInfo.mpRaceCars[lePlayerCarIndex];
        lBehaviourSharedInfo.mTimestep                 = lTimestep;
        lBehaviourSharedInfo.mpRandom                  = &mRandom;
        lBehaviourSharedInfo.mpWorldMap                = lpIO->mpWorldMap;
        lBehaviourSharedInfo.mpSceneQueryInterface     = lpIO->mpSceneQueryInterface;
        lBehaviourSharedInfo.mpPlayerTracker           = &mVehicleTracker;
        lBehaviourSharedInfo.mpCameraSpaceHandler      = &lSpace;
        lBehaviourSharedInfo.mRotationController       = mRotationController;
        lBehaviourSharedInfo.mSphericalRotationController = mSphericalRotationController;
        lBehaviourSharedInfo.mbAllStreamed             = lpIO->mpInputBuffer->GetWorldStatusInterface()->GetAllStreamed();
        lBehaviourSharedInfo.mbIceDataBeingEdited      = mbUseIceWrapperCamera;
        lBehaviourSharedInfo.muRenderMetricsActivationID = mArbitrator.GetRenderMetricsArg();

        mBehaviourManager.UpdateAllBehaviours(lpIO->mpInputBuffer->IsSimPaused(), lBehaviourSharedInfo,
                                              *lpIO->mpInputBuffer->GetControll(), lbCanHaveDebugControllerFocus,
                                              mDefaultDebugPrinter);

        Camera::CollisionPolicySharedInfo lCollisionPolicySharedInfo;
        lCollisionPolicySharedInfo.mpRequestInterface   = lpIO->mpSceneQueryInterface;
        lCollisionPolicySharedInfo.mUsedRaceCars        = *lpIO->mpInputBuffer->GetUsedRaceCars();
        lCollisionPolicySharedInfo.mpAllVehicleData     = &mAllVehicleData;
        lCollisionPolicySharedInfo.mpRaceCars           = lpIO->mpInputBuffer->GetRaceCarInfo();
        lCollisionPolicySharedInfo.mePlayerCarIndex     = lePlayerCarIndex;
        lCollisionPolicySharedInfo.mpRandom             = &mRandom;
        lCollisionPolicySharedInfo.mpPlayerCar          = &lCollisionPolicySharedInfo.mpRaceCars[lePlayerCarIndex];
        lCollisionPolicySharedInfo.mpPlayerCarTransform = &lCollisionPolicySharedInfo.mpPlayerCar->mRaceCarState.mTransform;
        lCollisionPolicySharedInfo.mTimestep            = lTimestep;
        lCollisionPolicySharedInfo.mpDebugPrinter       = &mDefaultDebugPrinter;
        mBehaviourManager.GenerateSceneQueries(lpIO->mpInputBuffer->IsSimPaused(), lCollisionPolicySharedInfo,
                                               mBehaviourDebugPrinter);
    }

    // ------------------------------------------------------------------------
    // UpdateCameraBehavioursPostScene (ARTIST 0x8224FD30; PS3 BrnDirectorModule.cpp:2149)
    // ------------------------------------------------------------------------
    // The pass after the scene queries: the collision policies read their answers first, then every live behaviour runs its
    // post-collision update over the same shared info. The world steps follow the timer's running flag here, not the
    // pause flag PreScene tests.
    void MainDirector::UpdateCameraBehavioursPostScene(const DirectorInputOutput* lpIO, EActiveRaceCarIndex lePlayerCarIndex)
    {
        CGS_ASSERT_AT(lpIO->mpInputBuffer->GetTimerStatusInterface()->GetGameTimerStatus()->IsRunning(),
                      "lDirectorSharedInfo.mpInput->GetTimerStatusInterface()->GetGameTimerStatus()->IsRunning()", CGS_ARTIST_FILE, 1935);
        f32 lfGameTimestep = lpIO->mpInputBuffer->GetTimerStatusInterface()->GetGameTimerStatus()->GetCurrentTimeStep();

        f32 lfWorldTimestep;
        f32 lfWorldNoSlomoTimestep;
        if (lpIO->mpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->IsRunning())
        {
            lfWorldTimestep        = lpIO->mpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();
            lfWorldNoSlomoTimestep = lpIO->mpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetBaseTimeStep();
        }
        else
        {
            lfWorldTimestep        = 0.0f;
            lfWorldNoSlomoTimestep = 0.0f;
        }
        if (mbDebugZeroTimestep)
        {
            lfGameTimestep         = 0.0f;
            lfWorldTimestep        = 0.0f;
            lfWorldNoSlomoTimestep = 0.0f;
        }

        BrnDirector::Timestep lTimestep;
        lTimestep.Set(lfGameTimestep, lfWorldTimestep, lfWorldNoSlomoTimestep, lfGameTimestep, lfWorldTimestep,
                      lfWorldNoSlomoTimestep);

        Camera::CollisionPolicySharedInfo lCollisionPolicySharedInfo;
        lCollisionPolicySharedInfo.mpRequestInterface   = lpIO->mpSceneQueryInterface;
        lCollisionPolicySharedInfo.mUsedRaceCars        = *lpIO->mpInputBuffer->GetUsedRaceCars();
        lCollisionPolicySharedInfo.mpAllVehicleData     = &mAllVehicleData;
        lCollisionPolicySharedInfo.mpRaceCars           = lpIO->mpInputBuffer->GetRaceCarInfo();
        lCollisionPolicySharedInfo.mePlayerCarIndex     = lePlayerCarIndex;
        lCollisionPolicySharedInfo.mpDebugPrinter       = &mDefaultDebugPrinter;
        lCollisionPolicySharedInfo.mpRandom             = &mRandom;
        lCollisionPolicySharedInfo.mpPlayerCar          = &lCollisionPolicySharedInfo.mpRaceCars[lePlayerCarIndex];
        lCollisionPolicySharedInfo.mpPlayerCarTransform = &lCollisionPolicySharedInfo.mpPlayerCar->mRaceCarState.mTransform;
        lCollisionPolicySharedInfo.mTimestep            = lTimestep;
        mBehaviourManager.ProcessSceneQueryResults(lpIO->mpInputBuffer->IsSimPaused(), lCollisionPolicySharedInfo,
                                                   mBehaviourDebugPrinter);

        ICE::CameraSpaceHandler lSpace;
        lSpace.Construct(mAllVehicleData.GetPlayer().mRaceCarState.mTransform,
                         mAllVehicleData.GetNearestRaceCarToPlayer(1u).mRaceCarState.mTransform,
                         maGameState.mTrafficLightSpace,
                         mICESceneSpace,
                         mAllVehicleData.GetPlayerImpactSpace(),
                         mAllVehicleData.GetPlayerHeadingSpace(),
                         mAllVehicleData.GetPlayerLooseHeadingSpace(),
                         mAllVehicleData.GetNearestRaceCarToPlayer(1u).mRaceCarState.mTransform,
                         &mArbitrator.GetSharedCameras().mGameplayExternal);

        mRotationController.Update(lTimestep.Get(BrnDirector::Timestep::E_GAME),
                                   lpIO->mpInputBuffer->GetControll()->mCameraModifier,
                                   lpIO->mpInputBuffer->GetControll()->mbLookback,
                                   lpIO->mpInputBuffer->IsSimPaused());
        mSphericalRotationController.Update(lTimestep.Get(BrnDirector::Timestep::E_GAME),
                                            lpIO->mpInputBuffer->GetControll()->mCameraModifier,
                                            lpIO->mpInputBuffer->GetControll()->mbLookback,
                                            lpIO->mpInputBuffer->IsSimPaused(),
                                            -10.0f /* 0x82001B48, PS3 KF_PITCH_MIN */,
                                            10.0f /* 0x82004A20, PS3 KF_PITCH_MAX */);

        Camera::BehaviourSharedInfo lBehaviourSharedInfo;
        const bool lbCanHaveDebugControllerFocus = true;
        lBehaviourSharedInfo.mpDirectorResourceManager = lpIO->mpResourceManager;
        lBehaviourSharedInfo.mpEffectInterface         = &mEffectInterface;
        lBehaviourSharedInfo.mfCrashTimeRemaining      = 3.0f;
        lBehaviourSharedInfo.mpDebugLog                = &mDebugLog;
        lBehaviourSharedInfo.mpDebugPrinter            = &mBehaviourDebugPrinter;
        lBehaviourSharedInfo.mUsedRaceCars             = *lpIO->mpInputBuffer->GetUsedRaceCars();
        lBehaviourSharedInfo.mpRaceCars                = lpIO->mpInputBuffer->GetRaceCarInfo();
        lBehaviourSharedInfo.mePlayerCarIndex          = lePlayerCarIndex;
        lBehaviourSharedInfo.mpAllVehicleData          = &mAllVehicleData;
        lBehaviourSharedInfo.mPlayerInfo               = lBehaviourSharedInfo.mpRaceCars[lePlayerCarIndex];
        lBehaviourSharedInfo.mTimestep                 = lTimestep;
        lBehaviourSharedInfo.mpRandom                  = &mRandom;
        lBehaviourSharedInfo.mpWorldMap                = lpIO->mpWorldMap;
        lBehaviourSharedInfo.mpSceneQueryInterface     = lpIO->mpSceneQueryInterface;
        lBehaviourSharedInfo.mpPlayerTracker           = &mVehicleTracker;
        lBehaviourSharedInfo.mpCameraSpaceHandler      = &lSpace;
        lBehaviourSharedInfo.mRotationController       = mRotationController;
        lBehaviourSharedInfo.mSphericalRotationController = mSphericalRotationController;
        lBehaviourSharedInfo.mbAllStreamed             = lpIO->mpInputBuffer->GetWorldStatusInterface()->GetAllStreamed();
        lBehaviourSharedInfo.mbIceDataBeingEdited      = mbUseIceWrapperCamera;
        lBehaviourSharedInfo.muRenderMetricsActivationID = mArbitrator.GetRenderMetricsArg();

        mBehaviourManager.PostCollisionUpdateAllBehaviours(lpIO->mpInputBuffer->IsSimPaused(), lBehaviourSharedInfo,
                                                           *lpIO->mpInputBuffer->GetControll(),
                                                           lbCanHaveDebugControllerFocus, mDefaultDebugPrinter);
    }

    // ------------------------------------------------------------------------
    // UpdateMoments (ARTIST 0x82250268; PS3 BrnDirectorModule.cpp:2267)
    // ------------------------------------------------------------------------
    // Stages the moments' shared info and updates every live moment; a paused simulation skips the whole tick.
    void MainDirector::UpdateMoments(const DirectorInputOutput* lpIO, EActiveRaceCarIndex lePlayerCarIndex)
    {
        if (!lpIO->mpInputBuffer->IsSimPaused())
        {
            f32 lfGameTimestep =
                lpIO->mpInputBuffer->GetTimerStatusInterface()->GetGameTimerStatus()->GetCurrentTimeStep();
            if (mbDebugZeroTimestep)
            {
                lfGameTimestep = 0.0f;
            }

            MomentSharedInfo lMomentSharedInfo;
            lMomentSharedInfo.mpRandom                   = &mRandom;
            lMomentSharedInfo.mpDebugLog                 = &mDebugLog;
            lMomentSharedInfo.mpDebugPrinter             = &mMomentDebugPrinter;
            lMomentSharedInfo.mpGameState                = &maGameState;
            lMomentSharedInfo.mUsedRaceCars              = *lpIO->mpInputBuffer->GetUsedRaceCars();
            lMomentSharedInfo.mpRaceCars                 = lpIO->mpInputBuffer->GetRaceCarInfo();
            lMomentSharedInfo.mPlayerInfo                = lMomentSharedInfo.mpRaceCars[lePlayerCarIndex];
            lMomentSharedInfo.mePlayerActiveRaceCarIndex = lePlayerCarIndex;
            lMomentSharedInfo.mpDirectorResourceManager  = lpIO->mpResourceManager;
            lMomentSharedInfo.mfTimestep                 = lfGameTimestep;
            lMomentSharedInfo.mbAllowJumpMoment          = mbAllowJumpMoment;
            lMomentSharedInfo.mbAllowStuntMoment         = mbAllowStuntMoment;
            lMomentSharedInfo.mbAllowHardStopMoment      = mbAllowHardStopMoment;
            lMomentSharedInfo.mbForceNextWorldCrashToBeFastTopDown = mbForceNextWorldCrashToBeFastTopDown;
            lMomentSharedInfo.mpShotSelector             = &mShotSelector;
            lMomentSharedInfo.mpCrashAnalysis            = &mCrashAnalyser.GetAnalysis();
            lMomentSharedInfo.mpEffectInterface          = &mEffectInterface;
            lMomentSharedInfo.mbForceCollisionPolicysToStart = false;
            lMomentSharedInfo.mpAllVehicleData           = &mAllVehicleData;
            lMomentSharedInfo.mpPlayerCar                = &lMomentSharedInfo.mpRaceCars[lePlayerCarIndex];
            lMomentSharedInfo.mpPlayerCarTransform       = &lMomentSharedInfo.mpPlayerCar->mRaceCarState.mTransform;
            lMomentSharedInfo.mpPlayerTracker            = &mVehicleTracker;
            lMomentSharedInfo.mpBehaviourParameterBank   = &mBehaviourManager.GetBehaviourParameterBank();
            lMomentSharedInfo.mpNamedBehaviourParams     =
                &mBehaviourManager.GetBehaviourParameterBank().GetNamedParameters();
            lMomentSharedInfo.mpContacts                 = lpIO->mpInputBuffer->GetContacts();
            lMomentSharedInfo.mfSimTimestep              =
                lpIO->mpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();
            lMomentSharedInfo.mpPlayerCrashInfo          = lpIO->mpInputBuffer->GetPlayerCrashInfo();

            mMomentController.UpdateAllMoments(mBehaviourManager, lMomentSharedInfo);
        }
    }

    // ------------------------------------------------------------------------
    // UpdateDebugPrinters (ARTIST 0x82208FC8; PS3 BrnDirectorModule.cpp:2490)
    // ------------------------------------------------------------------------
    // Puts the three printers back at the top of their columns: default on the left, moments a third across, behaviours
    // two thirds across.
    void MainDirector::UpdateDebugPrinters()
    {
        CgsDev::DebugInterface    lDebugInterface;
        CgsDev::DebugUI::Metrics  lMetrics = lDebugInterface.GetUI().GetMetrics();

        const f32          lfTextSize      = 16.0f;
        const f32          lfLineSize      = lfTextSize * 1.1f;
        const CgsDev::RGBA lColour         = rw::RGBA(255, 255, 255, 255);
        const CgsDev::RGBA lActiveColour   = rw::RGBA(0, 255, 0, 255);
        const CgsDev::RGBA lInactiveColour = rw::RGBA(255, 0, 0, 255);

        DebugPrinter::DebugPrinterInfo lDebugPrinterInfo;
        lDebugPrinterInfo.mfX              = lMetrics.mfScreenWidth * 0.1f;
        lDebugPrinterInfo.mfY              = lMetrics.mfScreenHeight * 0.1f;
        lDebugPrinterInfo.mJustification   = CgsDev::DebugRender::E_JUSTIFY_LEFT;
        lDebugPrinterInfo.mfSize           = lfTextSize;
        lDebugPrinterInfo.muColour         = lColour;
        lDebugPrinterInfo.mfLineSize       = lfLineSize;
        lDebugPrinterInfo.muActiveColour   = lActiveColour;
        lDebugPrinterInfo.muInactiveColour = lInactiveColour;
        mDefaultDebugPrinter.SetDebugPrinterInfo(lDebugPrinterInfo);

        lDebugPrinterInfo.mfX = lMetrics.mfScreenWidth / 3.0f;
        mMomentDebugPrinter.SetDebugPrinterInfo(lDebugPrinterInfo);

        lDebugPrinterInfo.mfX = 2.0f * lMetrics.mfScreenWidth / 3.0f;
        mBehaviourDebugPrinter.SetDebugPrinterInfo(lDebugPrinterInfo);
    }

    // X360 0x82209128. Snapshot the finalized camera fields consumed by the Camera debug page.
    // The DecFIGS declaration is void UpdateDebugInfo(const Camera&); the X360 prologue and
    // field loads confirm this is the frame Camera, not the director IO bundle.
    void MainDirector::UpdateDebugInfo(const Camera::Camera& lrCamera)
    {
        // ARTIST 0x8220912C..0x82209158 loads the camera's FOV (+0x58) and stores it before the aspect ratio (+0x5C).
        mCameraDebugInfo.mfFOV         = lrCamera.mfFOV;
        mCameraDebugInfo.mfAspectRatio = lrCamera.mfAspectRatio;
        mCameraDebugInfo.mfX          = static_cast<f32>(lrCamera.mTransform.wAxis.GetX());
        mCameraDebugInfo.mfY           = static_cast<f32>(lrCamera.mTransform.wAxis.GetY());
        mCameraDebugInfo.mfZ           = static_cast<f32>(lrCamera.mTransform.wAxis.GetZ());
        mCameraDebugInfo.mfNearClip    = lrCamera.GetNearClipDistance();
        mCameraDebugInfo.mAt           = lrCamera.mTransform.zAxis;
    }

    // X360 0x821F6740. Draw the current behavior name in the three-pass outlined style used
    // by the original debug overlay. The first gate is Arbitrator+0x301 (MainDirector+0x130C1);
    // the other two are the registered Show Debug Camera Names and Show All Camera Names flags.
    void MainDirector::DebugDisplayCurrentCamera(const Camera::Camera& lCamera)
    {
        if (!(mArbitrator.mbUseDebugCameras && mbShowDebugCameraNames) && !mbShowAllCameraNames)
        {
            return;
        }

        // DWARF BrnDirectorModule.cpp:2447..2457 names these locals in this order. ARTIST copies the
        // debug UI's Metrics by value (a 0x48-byte memcpy at 0x821F67C4), derives the text position and
        // the two colours before it formats the message, and builds one Vector2 temporary per draw.
        CgsDev::DebugInterface lDebugInterface;
        CgsDev::DebugRender& lDebugRender = lDebugInterface.Get2dRender();
        CgsDev::DebugUI::Metrics lMetrics = lDebugInterface.GetUI().GetMetrics();
        // ARTIST 0x821F67EC uses scalar fnmsubs.
        const f32 lfX = lMetrics.mfScreenWidth - lMetrics.mfScreenWidth * 0.1f;
        const f32 lfY = lMetrics.mfScreenHeight * 0.125f;
        const rw::RGBA lLightColour(255, 255, 255, 255);
        const rw::RGBA lDarkColour(0, 0, 0, 255);
        const s32 kiMessageLength = 64;
        char lacMessage[kiMessageLength];

        if (lCamera.GetDebugInfoBehaviour() != 0)
        {
            if (lCamera.GetDebugInfoBehaviour()->GetDebugParametersName() != 0)
            {
                CgsCore::SPrintf(lacMessage, kiMessageLength, "%s",
                                 lCamera.GetDebugInfoBehaviour()->GetDebugParametersName());
            }
            else
            {
                CgsCore::SPrintf(lacMessage, kiMessageLength, "%s", lCamera.GetDebugInfoBehaviour()->GetName());
            }
        }
        else
        {
            CgsCore::SPrintf(lacMessage, kiMessageLength, "Unknown");
        }

        const f32 lfTextSize = 16.0f;
        lDebugRender.Draw2DTextJustified(lacMessage, Vector2(lfX, lfY), CgsDev::DebugRender::E_JUSTIFY_RIGHT,
                                         lfTextSize, lDarkColour);
        lDebugRender.Draw2DTextJustified(lacMessage, Vector2(lfX + 2.0f, lfY + 2.0f),
                                         CgsDev::DebugRender::E_JUSTIFY_RIGHT, lfTextSize, lDarkColour);
        lDebugRender.Draw2DTextJustified(lacMessage, Vector2(lfX + 1.0f, lfY + 1.0f),
                                         CgsDev::DebugRender::E_JUSTIFY_RIGHT, lfTextSize, lLightColour);
    }

    // ------------------------------------------------------------------------
    // Update (ARTIST 0x82274070; PS3 DirectorModule::Update, BrnDirectorModule.cpp:507)
    // ------------------------------------------------------------------------
    // The director's second pass of the frame. With a race car in use it runs the behaviours' post-scene pass, the moments,
    // the ICE editor and the arbitrator, then the per-camera fix-ups and debug checks; without one the last camera stands.
    // The camera is then finalised and published.
    void MainDirector::Update(const DirectorInputOutput* lpIO)
    {
        EActiveRaceCarIndex lePlayerCarIndex = lpIO->mpInputBuffer->GetPlayerCarIndex();

        Camera::Camera lCamera;
        lCamera.Construct();

        maGameState.mbComboWarningActive    = lpIO->mpInputBuffer->GetPlayerComboWarningActive();
        maGameState.mfPlayerBoostPercentage = lpIO->mpInputBuffer->GetPlayerBoostPercentage();

        if (miForcedCameraCarIndex > -1 && lpIO->mpInputBuffer->GetUsedRaceCars()->IsBitSet(miForcedCameraCarIndex))
        {
            lePlayerCarIndex = static_cast<EActiveRaceCarIndex>(miForcedCameraCarIndex);
        }

        if (lePlayerCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID &&
            lpIO->mpInputBuffer->GetUsedRaceCars()->IsBitSet(lePlayerCarIndex))
        {
            UpdateDebugPrinters();

            lpIO->mpOutputBuffer->SetRequestHookEnumeration(mbRequestEffectsEnumeration);

            mDebugLog.Print(mDefaultDebugPrinter);
            if (lpIO->mpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->IsRunning())
            {
                mDebugLog.Update(lpIO->mpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetBaseTimeStep());
            }

            UpdateCameraBehavioursPostScene(lpIO, lePlayerCarIndex);
            UpdateMoments(lpIO, lePlayerCarIndex);
            if (!mbDebugZeroTimestep)
            {
                UpdateICE(lpIO, lePlayerCarIndex);
            }
            UpdateArbitrator(lpIO, lCamera, lePlayerCarIndex);

            if (mbUseIceWrapperCamera)
            {
                ICE::CameraSpaceHandler lSpace;
                lSpace.Construct(mAllVehicleData.GetPlayer().mRaceCarState.mTransform,
                                 mAllVehicleData.GetNearestRaceCarToPlayer(1u).mRaceCarState.mTransform,
                                 maGameState.mTrafficLightSpace,
                                 mICESceneSpace,
                                 mAllVehicleData.GetPlayerImpactSpace(),
                                 mAllVehicleData.GetPlayerHeadingSpace(),
                                 mAllVehicleData.GetPlayerLooseHeadingSpace(),
                                 mAllVehicleData.GetNearestRaceCarToPlayer(1u).mRaceCarState.mTransform,
                                 &mArbitrator.GetSharedCameras().mGameplayExternal);
                const ICE::ICETake& lTake = *mICEWrapper.mICEManager.GetCameraTake();
                KeyAnimController::UpdateCameraFromICE(lTake, lSpace, &lCamera);
                if (!mICEWrapper.GetEditor().IsShakeEditing())
                {
                    lCamera.GetEffects().SetShakeAmplitude(0.0f);
                }
            }

            if (lCamera.GetEffects().muRequestedPostFxId == KU_EVENT_WIN_POSTFX_ID)
            {
                Camera::EnsureEffectIsPlaying(lCamera, mEffectInterface, KPC_EVENT_WIN_HOOK, KF_EVENT_WIN_HOOK_BLEND);
            }

            if (mbDisableDOF)
            {
                lCamera.GetDepthOfField().Construct();
            }

            if (mbAlwaysSuperWide)
            {
                lCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_SUPER_WIDE, true);
            }

            mDirectorDevTools.Update(lpIO->mpInputBuffer, lCamera);

            static const Camera::Behaviour* HACK_lpLastBehaviour = 0;   // ARTIST 0x82FAAD74
            const bool lbIsNewCameraThisFrame = lCamera.GetDebugInfoBehaviour() != HACK_lpLastBehaviour;
            if (lbIsNewCameraThisFrame && !lCamera.GetState().IsFlagSet(Camera::CameraState::E_FLAG_NEW_THIS_FRAME))
            {
                lCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_NEW_THIS_FRAME, true);
            }
            HACK_lpLastBehaviour = lCamera.GetDebugInfoBehaviour();

            const Matrix44Affine& lPlayerCarLocation =
                lpIO->mpInputBuffer->GetRaceCarInfo()[lePlayerCarIndex].mRaceCarState.mTransform;

            if (!lCamera.GetState().IsFlagSet(Camera::CameraState::E_FLAG_VALID))
            {
                lCamera.SetTransform(lPlayerCarLocation);
                lCamera.ValidateTransformWithDebugInfo();
            }

            const s32 kiFrameCount =
                lpIO->mpInputBuffer->GetTimerStatusInterface()->GetGameTimerStatus()->GetFrameCount();

            const f32 kfCameraTripDistance = 100.0f;
            const f32 lfCameraToLastCameraDistance =
                rw::math::vpu::Magnitude(lCamera.mTransform.wAxis - mLastCamera.mTransform.wAxis);
            if (lfCameraToLastCameraDistance > kfCameraTripDistance)
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << kiFrameCount << ": Camera travelled " << lfCameraToLastCameraDistance
                                                   << " in one frame\n";
                }
            }

            const f32 kfCarTripDistance = 100.0f;
            if (mVehicleTracker.GetPositionJournal().GetSize() >= 2)
            {
                const f32 lfCarToCarDistance =
                    rw::math::vpu::Magnitude(mVehicleTracker.GetPositionJournal()[1] - mVehicleTracker.GetPositionJournal()[0]);
                if (lfCarToCarDistance > kfCarTripDistance)
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << kiFrameCount << ": Car travelled " << lfCarToCarDistance
                                                       << " in one frame\n";
                    }
                }

                const f32 kfMaxDistanceFromPlayer = 450.0f;   // squared at 0x8200CE50
                if (rw::math::vpu::MagnitudeSquared(mVehicleTracker.GetPositionJournal().GetCurrent() - lCamera.mTransform.wAxis) >
                    kfMaxDistanceFromPlayer * kfMaxDistanceFromPlayer)
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint
                            << kiFrameCount << ": Camera is too far from car: "
                            << static_cast<f32>(rw::math::vpu::Magnitude(mVehicleTracker.GetPositionJournal().GetCurrent() -
                                                                         lCamera.mTransform.wAxis));
                    }
                }
            }

            if (lCamera.GetEffects().mfGameCameraBlend > 0.0f)
            {
                mCameraInterpolationController.Update(lCamera, mArbitrator.GetSharedCameras().GetGameplayExternal().GetCamera(),
                                                      lPlayerCarLocation);
            }
            else
            {
                mCameraInterpolationController.Construct();
            }

            if (!lCamera.GetState().IsFlagSet(Camera::CameraState::E_FLAG_DONT_UPDATE_SCENESPACE))
            {
                mICESceneSpace = lCamera.mTransform;
            }

            // The wrapper getters are the const pair (BrnCameraEffects.h:178 / :194), the name getters the other (:497 / :524).
            if (lCamera.GetEffects().mbHasStartHookNameString)
            {
                const bool lbStartIsSameAsStop =
                    lCamera.GetEffects().mbHasStopHookNameString &&
                    static_cast<const Camera::Camera&>(lCamera).GetEffects().GetStartHookNameString() !=
                        static_cast<const Camera::Camera&>(lCamera).GetEffects().GetStopHookNameString();
                if (!mEffectInterface.HookExists(lCamera.GetEffects().GetStartHookNameString().mHookNameString))
                {
                    lCamera.GetEffects().ClearStartHookNameString();
                }
                else if (!lbStartIsSameAsStop)
                {
                    mEffectInterface.RegisterStartingEffectWithName(
                        static_cast<const Camera::Camera&>(lCamera).GetEffects().GetStartHookNameString(),
                        lCamera.GetEffects().GetStartHookNameBlendAmount());
                }
            }

            lCamera.GetEffects().GetBackgroundEffectRequest().RegisterAndUpdateRequest(&mEffectInterface);

            if (lCamera.GetEffects().mbHasStopHookNameString)
            {
                if (!mEffectInterface.HookExists(lCamera.GetEffects().GetStopHookNameString().mHookNameString))
                {
                    lCamera.GetEffects().ClearStopHookNameString();
                }
                else if (!lCamera.GetEffects().mbHasStartHookNameString)
                {
                    mEffectInterface.RegisterStoppingEffectWithName(
                        static_cast<const Camera::Camera&>(lCamera).GetEffects().GetStopHookNameString());
                }
            }

            if (!lpIO->mpInputBuffer->GetWorldWantsDebugControllerFocus() &&
                lpIO->mpInputBuffer->GetControll()->mbTakeScreenshot)
            {
                lCamera.GetEffects().mbRequestingScreenshot = true;
            }

            if (mbForceCutsceneBarsOn)
            {
                lCamera.GetEffects().SetShowBlackBars(true);
            }

            if (mbShowWorldMapDebug && mVehicleTracker.GetPositionJournal().GetSize() > 1)
            {
                Vector3    lPosition;
                const bool lbSuccess = lpIO->mpWorldMap->GetSafePositionNearestPointWithDisplacement(
                    mVehicleTracker.GetPositionJournal()[0], mVehicleTracker.GetLinearVelocityLastFrame(), lPosition);

                CgsDev::DebugInterface lDebug;
                if (lbSuccess)
                {
                    lDebug.GetRender().DrawArrow(
                        mVehicleTracker.GetPositionJournal()[0] + mVehicleTracker.GetLinearVelocityLastFrame(), lPosition,
                        rw::RGBA(0, 255, 0, 255));
                    lDebug.GetRender().DrawArrow(
                        mVehicleTracker.GetPositionJournal()[0],
                        mVehicleTracker.GetPositionJournal()[0] + mVehicleTracker.GetLinearVelocityLastFrame(),
                        rw::RGBA(0, 255, 0, 255));
                }
                else
                {
                    lDebug.GetRender().DrawArrow(
                        mVehicleTracker.GetPositionJournal()[0],
                        mVehicleTracker.GetPositionJournal()[0] + mVehicleTracker.GetLinearVelocityLastFrame(),
                        rw::RGBA(255, 0, 0, 255));
                }
            }

            lCamera.GetEffects().mfRaceEndEffectAmount = mVehicleTracker.GetRaceEndEffectAmount();

            const bool lbProfileUsingExternalCamera =
                maGameState.mDirectorProfileData.meCameraMode == GameState::E_CAMERA_MODE_THIRD_PERSON;
            if (lbProfileUsingExternalCamera != mArbitrator.GetSharedCameras().IsUsingGameplayExternal())
            {
                maGameState.mDirectorProfileData.meCameraMode = mArbitrator.GetSharedCameras().IsUsingGameplayExternal()
                                                                    ? GameState::E_CAMERA_MODE_THIRD_PERSON
                                                                    : GameState::E_CAMERA_MODE_FIRST_PERSON;
                lpIO->mpOutputBuffer->SetNewProfileData(maGameState.mDirectorProfileData);
            }

            if (mAllVehicleData.GetPlayer().mRaceCarState.mbCrashing &&
                lpIO->mpInputBuffer->GetControll()->mbRequestSloMo &&
                !BrnGameState::GameStateModuleIO::IsShowtimeGameMode(
                    static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(maGameState.meEventType)))
            {
                lCamera.GetEffects().SetUsingSuperSloMo();
            }
        }
        else
        {
            lCamera = mLastCamera;
        }

        if (lCamera.GetState().IsFlagSet(Camera::CameraState::E_FLAG_NEW_THIS_FRAME))
        {
            mCrashAnalyser.SetShotChanged();
        }

        mShotSelector.Update(lCamera);
        mCameraFinaliser.Update(lpIO->mpInputBuffer, &maGameState, lpIO->mpResourceManager, &lCamera);

        if (!maGameState.mbCanUseSlomo)
        {
            CGS_ASSERT_AT(!(mbDebugAssertNoIllegalSlomo && lCamera.GetEffects().GetSimTimeScale() != 1.0f),
                          "Trying to use slomo when not allowed", CGS_ARTIST_FILE, 711);
            lCamera.GetEffects().SetSimTimeScale(1.0f);
        }

        const u32 luLastRequestedEffect = mLastCamera.GetEffects().muRequestedPostFxId;
        lCamera.GetState().CopyFlagsToPrevious(mLastCamera.GetState());
        mLastCamera = lCamera;

        if (luLastRequestedEffect == lCamera.GetEffects().muRequestedPostFxId &&
            !lCamera.GetState().IsFlagSet(Camera::CameraState::E_FLAG_NEW_THIS_FRAME))
        {
            lCamera.GetEffects().SetRequestedPostFX(0);
        }
        else if (lCamera.GetEffects().muRequestedPostFxId != 0)
        {
            mEffectInterface.RegisterStartingEffectWithId(lCamera.GetEffects().muRequestedPostFxId);
        }

        mpDebugComponent->UpdatePanoramaScreenshots(&lCamera);
        lCamera.ValidateTransformWithDebugInfo();
        lCamera.CopyToCgsCamera(&mCgsCamera);

        lpIO->mpOutputBuffer->SetCgsCamera(mCgsCamera);
        lpIO->mpOutputBuffer->SetCameraOutput(lCamera);

        const f32 lfTimeScale = rw::math::fpu::Max(lCamera.GetEffects().GetSimTimeScale(), 0.005f /* 0x8200CE04 */);
        lpIO->mpOutputBuffer->GetTimerRequestInterfac()->GetSimTimerRequests()->SetTimestepMultiplier(lfTimeScale);

        UpdateDebugInfo(lCamera);
        DebugDisplayCurrentCamera(lCamera);
        mBehaviourManager.PrepareBehaviours(lpIO->mpResourceManager);
        UpdateAttribSys(lpIO->mpInputBuffer);

        if ((mbDebugTestFinishLines && lpIO->mpOutputBuffer->GetDirectorOutputIn()[0x0D] != 0) ||
            mbDebugForceEventStateToActive)
        {
            maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_ACTIVE);
            maGameState.meEventType = BrnGameState::GameStateModuleIO::E_MODE_NONE;
        }

        if (mbShowCameraStateFlags)
        {
            for (int liLoop = 0; liLoop < Camera::CameraState::E_FLAG_COUNT; ++liLoop)
            {
                if (lCamera.GetState().IsFlagSet(static_cast<Camera::CameraState::EFlag>(liLoop)))
                {
                    mDefaultDebugPrinter.PrintActive(
                        Camera::CameraState::GetDebugFlagName(static_cast<Camera::CameraState::EFlag>(liLoop)));
                }
                else
                {
                    mDefaultDebugPrinter.PrintInactive(
                        Camera::CameraState::GetDebugFlagName(static_cast<Camera::CameraState::EFlag>(liLoop)));
                }
            }
        }

        if (mbDebugSingleTimestep)
        {
            mbDebugSingleTimestep = false;
            mbDebugZeroTimestep   = true;
        }

        if (mVehicleTracker.IsFirstFrameOfCrash())
        {
            mbForceNextWorldCrashToBeFastTopDown = false;
        }
    }

    // ------------------------------------------------------------------------
    // PostGuiUpdate (ARTIST 0x82236F88; PS3 BrnDirectorModule.cpp:951)
    // ------------------------------------------------------------------------
    // Folds this frame's GUI commands into the game state, one independent test after the other.
    void MainDirector::PostGuiUpdate(const DirectorInputOutput* lpIO)
    {
        const DirectorIO::InputBuffer* lpInput = lpIO->mpInputBuffer;

        if (lpInput->GetCarSelectionChangedThisFrame())
        {
            maGameState.mbJunkyardSelectionChangedMessageWaiting = true;
        }

        if (lpInput->HasGotCrashNavShownEvent())
        {
            maGameState.mbCrashNavShown = true;
        }
        if (lpInput->HasGotCrashNavHiddenEvent())
        {
            maGameState.mbCrashNavShown = false;
        }
        if (lpInput->HasGotColourCalibrationShownEvent())
        {
            maGameState.mbColourCalibrationShown = true;
        }
        if (lpInput->HasGotColourCalibrationHiddenEvent())
        {
            maGameState.mbColourCalibrationShown = false;
        }
        if (lpInput->HasGotShortcutMenuEvent())
        {
            maGameState.mbShortCutMenuShown = lpInput->GetShortcutMenuState();
        }

        if (lpInput->GetEndOfCarSelect())
        {
            if (maGameState.meJunkyardState != GameState::E_JY_INACTIVE)
            {
                maGameState.meJunkyardState        = GameState::E_JY_WAITING_FOR_AUDIO;
                maGameState.mbJunkyardCarModActive = false;
            }
        }

        if (!lpInput->HasGotHookEnumeration())
        {
            mEffectInterface.Update(&mbRequestEffectsEnumeration);
        }
        else
        {
            mEffectInterface.Update(lpInput->GetHookEnumeration()->miHookNameCount,
                                    lpInput->GetHookEnumeration()->mapHookNames, &mbRequestEffectsEnumeration);
        }

        if (lpInput->GetRankUpThisFrame())
        {
            maGameState.mbRankUpMessageWaiting = true;
            maGameState.miRankUpNewRank        = lpInput->GetRankUpNewRank();
        }

        if (lpInput->GetStartNewProfileIntro())
        {
            maGameState.mbNewProfileIntroActive = true;
        }
        if (lpInput->GetStartGameIntroFlyby())
        {
            maGameState.mbGameIntroFlybyActive = true;
        }
        if (lpInput->GetStopGameIntroFlyby())
        {
            maGameState.mbGameIntroFlybyActive  = false;
            maGameState.mbNewProfileIntroActive = false;
        }

        if (lpInput->HasNewDirectorProfileData())
        {
            maGameState.mDirectorProfileData.meCameraMode =
                static_cast<GameState::ECameraMode>(lpInput->GetDirectorProfileData());
            const bool lbProfileUsingExternalCamera =
                maGameState.mDirectorProfileData.meCameraMode == GameState::E_CAMERA_MODE_THIRD_PERSON;
            mArbitrator.GetSharedCameras().mbUseGameplayExternal = lbProfileUsingExternalCamera;
        }

        if (lpInput->GetEnteredOnlinePostEvent())
        {
            mbWaitingForOnlinePostEventFinish = true;
            mbSavedPrepareForModeAction       = false;
        }
        if (lpInput->GetLeftOnlinePostEvent())
        {
            if (mbWaitingForOnlinePostEventFinish)
            {
                mbWaitingForOnlinePostEventFinish = false;
                if (mbSavedPrepareForModeAction)
                {
                    HandlePrepareForModeAction(&mSavedPrepareForModeAction, lpIO);
                }
                else
                {
                    maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_ACTIVE);
                }
            }
        }

        if (lpInput->GetCarSelectTickerClosedThisFrame())
        {
            maGameState.mbJunkyardCarUnlockTickedClosedThisFrameMessageWaiting = true;
        }

        if (lpInput->GetFinishedOnlineEventLoading())
        {
            maGameState.mbOnlineRaceIntroCanUseBars        = true;
            maGameState.mbOnlineCarSelectCanStartRaceIntro = true;
        }
        if (lpInput->GetStartedOnlineEventLoading())
        {
            maGameState.mbOnlineRaceIntroCanUseBars     = false;
            maGameState.mbOnlineCarSelectMustClampToCar = true;
        }

        if (lpInput->GetStarting100PercentSequence())
        {
            maGameState.mbDoing100PercentSequence = true;
        }
        if (lpInput->GetFinished100PercentSequence())
        {
            maGameState.mbDoing100PercentSequence = false;
        }
    }
}

// FOLDED FROM BrnMainDirector_wM_01.cpp
// ============================================================================
// GameSource/Director/BrnMainDirector_wM_01.cpp
//
// BrnDirector::MainDirector::UpdateICE @0x82238FC0 -- the director's once-a-frame ICE tick. A
// PARTFILE of BrnMainDirector.cpp (OWNERLIST 2026-09-27, lane L5), kept apart only so the body could
// land without a second lane's hunk in that file; fold it back at will.
//
// ⭐ WHY IT MATTERS. It is the ONLY caller of BrnDirector::ICEWrapper::Update @0x82540180, i.e. the only
// thing that advances an ICE MOVIE (ICEWrapper::PlayMovie's take) and drives the ICE camera mover that
// turns it into a camera. Every director movie runs on it -- above all the pause menu's camera:
// ArbStateCrashNav loops the shared pause playlist through its ICEMoviePlayer and shows
// ICEWrapper::GetCamera, which only this tick moves. Without it the PC's pause kept the frozen gameplay
// camera. MainDirector::Update calls it right after UpdateMoments, inside the live-player-car arm,
// unless the director's debug zero-timestep byte is up (0x8227434C..0x8227436C:
// `lbzx this+0x3543C ; bne` -- mbDebugZeroTimestep).
//
// The console body, in order:
//   0x82238FE4  car = (GameState +0x144 meTargetVehicleRefType != 0)
//                         ? AllVehicleData::GetRaceCar(GameState +0x140 meTargetRaceCarIndex)
//                         : AllVehicleData::GetPlayer()                   (bne 0x82238FFC / fall-through)
//   0x8223900C  lCarToWorld = car +0x1F0 (its mRaceCarState.mTransform), copied to the stack
//   0x82239054  GetRaceCar(GetNearestRaceCarIndexToPlayer(1))  -> its +0x1F0 is the heading-2 space
//   0x82239064..0x82239134  the loose-heading (+0x80), heading (+0x40) and impact (+0x00) spaces of
//               AllVehicleData, copied to the stack
//   0x82239138  GetRaceCar(GetNearestRaceCarIndexToPlayer(1)) AGAIN -> its +0x1F0 is the car-2 space
//   0x82239170  CameraSpaceHandler::Construct(car, car2, GameState +0x10 (the traffic-light space),
//               this +0x12170 (mICESceneSpace), impact, heading, loose heading, heading 2,
//               this +0x166A4 (the shared gameplay-external camera))
//   0x8223918C  ICEWrapper::Update(this +0x50, InputBuffer::GetTimerStatusInterface(lpIO->mpInputBuffer),
//               the handler)
// The player-car index argument (r5) is not read. This is BuildBehaviourSharedInfo's handler build
// (0x82250074) with the first space taken from the ICE target car instead of the player; the nearest
// car's transform is read twice, as there.
// ============================================================================

#include "GameSource/Director/BrnMainDirector.h"
#include "GameSource/Director/DirectorModule/BrnDirectorInputOutput.h" // DirectorInputOutput (lpIO->mpInputBuffer)
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIO.h"   // DirectorIO::InputBuffer::GetTimerStatusInterface
#include "SDKs/Packages/ICE/ICECameraSpaceHandler.hpp"                // ICE::CameraSpaceHandler::Construct

namespace BrnDirector
{
    // ------------------------------------------------------------------------
    // UpdateICE (ARTIST 0x82238FC0; PS3 BrnDirectorModule.cpp:2326)
    // ------------------------------------------------------------------------
    // Ticks the ICE wrapper over the frame's reference spaces, with the target car in place of the player's.
    void MainDirector::UpdateICE(const DirectorInputOutput* lpIO, EActiveRaceCarIndex /*lePlayerCarIndex*/)
    {
        ICE::CameraSpaceHandler lSpace;
        Matrix44Affine          lTargetTransform;

        if (maGameState.meTargetVehicleRefType == VehicleRef::E_PLAYER_CAR)
        {
            lTargetTransform = mAllVehicleData.GetPlayer().mRaceCarState.mTransform;
        }
        else
        {
            lTargetTransform = mAllVehicleData.GetRaceCar(maGameState.meTargetRaceCarIndex).mRaceCarState.mTransform;
        }

        lSpace.Construct(lTargetTransform,
                         mAllVehicleData.GetNearestRaceCarToPlayer(1u).mRaceCarState.mTransform,
                         maGameState.mTrafficLightSpace,
                         mICESceneSpace,
                         mAllVehicleData.GetPlayerImpactSpace(),
                         mAllVehicleData.GetPlayerHeadingSpace(),
                         mAllVehicleData.GetPlayerLooseHeadingSpace(),
                         mAllVehicleData.GetNearestRaceCarToPlayer(1u).mRaceCarState.mTransform,
                         &mArbitrator.GetSharedCameras().mGameplayExternal);

        mICEWrapper.Update(lpIO->mpInputBuffer->GetTimerStatusInterface(), lSpace);
    }
}

#undef CGS_ARTIST_FILE
