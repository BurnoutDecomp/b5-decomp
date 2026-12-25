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
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"   // CgsDev::DebugInterface (the finish-line debug boxes)
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"           // CgsNumeric::NewtonRaphsonReciprocal
#include "SharedClasses/Trigger/BrnTriggerData.h"
#include "SharedClasses/Trigger/BrnLandmark.h"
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
        mDefaultDebugPrinter.SetDisabled();
        mBehaviourDebugPrinter.SetDisabled();
        mMomentDebugPrinter.SetDisabled();

        // PS3 DirectorModule::Construct :103 / :104: the names flag first.
        mbShowDebugCameraNames               = true;
        mbDebugAssertNoIllegalSlomo          = false;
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
            lpIO->mpOutputBuffer->GetDirectorOutputInterface();
        lArbitratorSharedInfo.mpBehaviourManager = &mBehaviourManager;
        lArbitratorSharedInfo.mpNamedParameters  = &mBehaviourManager.GetBehaviourParameterBank().GetNamedParameters();
        lArbitratorSharedInfo.mpGameState        = &maGameState;
        lArbitratorSharedInfo.mpMomentController = &mMomentController;
        lArbitratorSharedInfo.mpRandom           = &mRandom;
        lArbitratorSharedInfo.mfTimestep         = lfGameTimestep;
        lArbitratorSharedInfo.mpControllerInfo   = lpIO->mpInputBuffer->GetControllerInfo();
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
                           lpIO->mpInputBuffer->GetControllerInfo()->mbCycleCameras,
                           lpIO->mpInputBuffer->GetControllerInfo()->mbCameraButtonHeldDown);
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
    //     if ( !lpInput->GetControllerInfo()->mbGameTalkRefreshRequest )   return;   // controller +1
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
        const DirectorIO::ControllerInfo* lpControl = lpInput->GetControllerInfo();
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
                mSavedPrepareForModeAction = *lpPrepareAction;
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
    // MainDirector::ProcessInputQueue  @ 0x822372F8   (PS3: DirectorModule::ProcessInputQueue, BrnDirectorModule.cpp:1101)
    //
    // The per-frame drain of the game-action queue into the game state, then the state the buffer itself carries: the
    // crash flag and its six-second timer, the two inactivity timers and the debug finish lines. The cases stand in the
    // order of ARTIST's code. The names of the actions and of their locals are DWARF's.
    // ------------------------------------------------------------------------
    void MainDirector::ProcessInputQueue(const DirectorInputOutput* lpIO)
    {
        using namespace BrnGameState::GameStateModuleIO;

        const DirectorIO::InputBuffer* lpInputBuffer = lpIO->mpInputBuffer;
        const CgsModule::VariableEventQueue<13312, 16>* lpActionQueue = lpInputBuffer->GetGameActionQueue();
        s32 liActionSize;
        const CgsModule::Event* lpAction;

        maGameState.ResetPerFrameData();
        ProcessNewVehicleEvents(lpInputBuffer);

        if (lpInputBuffer->HasPlayerBeenTakenDown())
        {
            maGameState.mbPlayerWasTakenDown = true;
            maGameState.mePlayerKillerIndex  = lpInputBuffer->GetPlayerKiller();
        }

        maGameState.miPlayerTeam       = lpInputBuffer->GetPlayerTeam();
        maGameState.mbModeTimeExpired  = lpInputBuffer->GetModeTimeExpired();
        maGameState.mbPlayerEliminated = lpInputBuffer->GetPlayerEliminated();

        s32 liType = lpActionQueue->GetFirstEvent(&lpAction, &liActionSize);

        while (lpAction != 0)
        {
            switch (liType)
            {
            case E_ACTION_PREPARE_FOR_MODE:
            {
                const PrepareForModeAction* lpPrepareAction = static_cast<const PrepareForModeAction*>(lpAction);
                HandlePrepareForModeAction(lpPrepareAction, lpIO);
                break;
            }

            case E_ACTION_START_MODE_INTRO:
            {
                const StartModeIntroAction* lpIntroAction = static_cast<const StartModeIntroAction*>(lpAction);

                if (lpIntroAction->mbDoIntro)
                {
                    maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_INTRO);
                    maGameState.muNumberOfCarsInIntro = lpIntroAction->mFlybyData.miNumberOfCars;
                    maGameState.mfStateTimeLeft       = lpIntroAction->mfDurationSeconds;
                    CGS_ASSERT_AT(maGameState.muNumberOfCarsInIntro <= (uint32_t)FlybyRivalData::KI_MAX_CARS_IN_FLYBY,
                                  "mGameState.muNumberOfCarsInIntro <= (uint32_t)BrnGameState::GameStateModuleIO::FlybyRivalData::KI_MAX_CARS_IN_FLYBY",
                                  CGS_ARTIST_FILE, 1026);

                    for (u32 luRivalIndex = 0; luRivalIndex < maGameState.muNumberOfCarsInIntro; ++luRivalIndex)
                    {
                        CGS_ASSERT_AT(lpIntroAction->mFlybyData.GetCarFlybyData(luRivalIndex)->meRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                                      "lpIntroAction->mFlybyData.GetCarFlybyData(luRivalIndex)->meRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                                      CGS_ARTIST_FILE, 1030);
                        CGS_ASSERT_AT(lpIntroAction->mFlybyData.GetCarFlybyData(luRivalIndex)->meRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                                      "lpIntroAction->mFlybyData.GetCarFlybyData(luRivalIndex)->meRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                                      CGS_ARTIST_FILE, 1031);
                        maGameState.maeIntroCarID[luRivalIndex] = lpIntroAction->mFlybyData.GetCarFlybyData(luRivalIndex)->meRaceCarIndex;
                    }
                }
                else
                {
                    maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_ACTIVE);
                    maGameState.mbGoToCrashModeAfterIntro = false;
                }
                break;
            }

            // An online race or stunt run counts down from action 47, every other mode from the end of its intro.
            case E_ACTION_STOP_MODE_INTRO:
                if (maGameState.meEventType != E_MODE_ONLINE_RACE &&
                    !IsOnlineStuntRun(static_cast<EGameModeType>(maGameState.meEventType)))
                {
                    maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_COUNTDOWN);
                    CalcTrafficLightSpace(lpIO);
                }
                break;

            case E_ACTION_SET_COUNTDOWN:
                if (maGameState.meEventType == E_MODE_ONLINE_RACE ||
                    IsOnlineStuntRun(static_cast<EGameModeType>(maGameState.meEventType)))
                {
                    maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_COUNTDOWN);
                    CalcTrafficLightSpace(lpIO);
                }
                break;

            case E_ACTION_NOTIFY_DIRECTOR_LOCAL_PLAYER_DISCONNECTED:
                maGameState.mbIsOnlineCarSelectActive       = false;
                maGameState.mbHasOnlineCarSelectBeenAborted = true;
                // falls through (0x82237BB4 runs into 0x82237BB8)

            case E_ACTION_STOP_MODE_COUNTDOWN:
            case E_ACTION_START_PLAYING_MODE:
                maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_ACTIVE);
                break;

            case E_ACTION_SHOW_MODE_RESULTS:
            {
                const ShowModeResultsAction* lpModeResultsAction = static_cast<const ShowModeResultsAction*>(lpAction);

                maGameState.mbWonLastEvent = lpModeResultsAction->mu8FieldE0 && !lpModeResultsAction->mu8FieldE1 &&
                                             !lpModeResultsAction->mu8FieldE3 &&
                                             (!lpModeResultsAction->mu8FieldE2 ||
                                              lpModeResultsAction->meGameModeType == E_MODE_ROAD_RAGE);

                if (lpModeResultsAction->mu8FieldE5)
                {
                    maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_POST_EVENT);
                }
                break;
            }

            case E_ACTION_STOP_MODE:
            {
                const StopModeAction* lpStopModeAction = static_cast<const StopModeAction*>(lpAction);
                CGS_ASSERT_AT(lpStopModeAction, "lpStopModeAction", CGS_ARTIST_FILE, 1116);

                if (!mbWaitingForOnlinePostEventFinish)
                {
                    maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_ACTIVE);
                }
                maGameState.mbGoToCrashModeAfterIntro = false;
                maGameState.mbCanUseSlomo             = !lpStopModeAction->mu8Field10 || lpStopModeAction->mu8Field12;
                maGameState.meEventType               = E_MODE_NONE;

                maGameState.meTargetRaceCarIndex            = E_ACTIVE_RACE_CAR_INDEX_0;
                maGameState.meTargetVehicleRefType          = VehicleRef::E_PLAYER_CAR;
                maGameState.mfHowCloseToTotalled            = 0.0f;
                maGameState.mbRoadRageOneMoreCrashToWrecked = false;
                maGameState.mbRoadRageTotalled              = false;
                maGameState.mShowTimeInfo.Clear();

                maGameState.mbStartingFreeburnDueToPlayerJoinThisFrame = lpStopModeAction->mu8Field15;
                break;
            }

            case E_ACTION_SET_TAKEDOWN_CAMERA_STATE:
            {
                const SetTakedownCameraAction* lpTdCamAction = static_cast<const SetTakedownCameraAction*>(lpAction);

                maGameState.mbTakedownActive   = lpTdCamAction->mbActive;
                maGameState.meTakedownVictimID = lpTdCamAction->meFocusOnRaceCarIndex;
                if (maGameState.mbTakedownActive)
                {
                    maGameState.mbIsSignatureTD = lpTdCamAction->mbIsSignature;
                    maGameState.mbIsRevengeTD   = lpTdCamAction->mbIsRevengeTakedown;
                }
                else
                {
                    maGameState.mbIsRevengeTD   = false;
                    maGameState.mbIsSignatureTD = false;
                    maGameState.mbIsShutdown    = false;
                }
                break;
            }

            case E_ACTION_SHUTDOWN:
                maGameState.mbIsShutdown = true;
                break;

            case E_ACTION_IMPACT_TIME_START:
            {
                const ImpactTimeStartAction* lpImpactTimeAction = static_cast<const ImpactTimeStartAction*>(lpAction);
                maGameState.mbImpactTimeActive      = true;
                maGameState.mfImpactTimeSloMoFactor = lpImpactTimeAction->mfTimestepMultiplier;
                break;
            }

            case E_ACTION_IMPACT_TIME_END:
                maGameState.mbImpactTimeActive = false;
                break;

            case E_ACTION_GAME_TRAINING_PAUSE:
                maGameState.mbTrainingPause = true;
                break;

            case E_ACTION_GAME_TRAINING_UNPAUSE:
                maGameState.mbTrainingPause = false;
                break;

            // The drive-thru camera is authored against one body shop (and one gas station): the base transform the
            // action carries is replaced by that shop's own (0x82009710..0x82009760).
            case E_ACTION_BODY_SHOP_DRIVE_THRU:
            {
                const BodyShopDriveThruAction* lpSpecificAction = static_cast<const BodyShopDriveThruAction*>(lpAction);

                maGameState.meDriveThruType         = GameState::E_DRIVETHRU_BODY_SHOP;
                maGameState.mBaseDriveThruTransform = lpSpecificAction->mBaseTransform;
                maGameState.mDriveThruTransform     = lpSpecificAction->mTransform;
                maGameState.mbDriveThruActive       = lpSpecificAction->mbDoPresentation && lpSpecificAction->mbEffective;

                maGameState.mbRoadRageOneMoreCrashToWrecked =
                    maGameState.mbRoadRageOneMoreCrashToWrecked && !lpSpecificAction->mbEffective;
                if (lpSpecificAction->mbEffective)
                {
                    maGameState.mfHowCloseToTotalled = 0.0f;
                }

                maGameState.mBaseDriveThruTransform.SetX(Vector3(0.61846203f, 0.0f, -0.785815f));
                maGameState.mBaseDriveThruTransform.SetY(Vector3(0.0f, 1.0f, 0.0f));
                maGameState.mBaseDriveThruTransform.SetZ(Vector3(0.785815f, 0.0f, 0.61846203f));
                maGameState.mBaseDriveThruTransform.SetW(Vector3(2915.99f, 2.6198201f, -1590.3199f));
                break;
            }

            case E_ACTION_GAS_STATION_DRIVE_THRU:
            {
                const GasStationDriveThruAction* lpSpecificAction = static_cast<const GasStationDriveThruAction*>(lpAction);

                maGameState.meDriveThruType         = GameState::E_DRIVETHRU_GAS_STATION;
                maGameState.mBaseDriveThruTransform = lpSpecificAction->mBaseTransform;
                maGameState.mDriveThruTransform     = lpSpecificAction->mTransform;
                maGameState.mbDriveThruActive       = lpSpecificAction->mbDoPresentation;

                maGameState.mBaseDriveThruTransform.Right() = Vector3(-0.24346f, 0.0f, -0.96991098f);
                maGameState.mBaseDriveThruTransform.Up() = Vector3(0.0f, 1.0f, 0.0f);
                maGameState.mBaseDriveThruTransform.At() = Vector3(0.96991098f, 0.0f, -0.24346f);
                maGameState.mBaseDriveThruTransform.Pos() = Vector3(2624.5f, 2.99f, -641.42999f);
                break;
            }

            case E_ACTION_PAINT_SHOP_DRIVE_THRU:
            {
                const PaintShopDriveThruAction* lpSpecificAction = static_cast<const PaintShopDriveThruAction*>(lpAction);

                maGameState.meDriveThruType         = GameState::E_DRIVETHRU_BODY_SHOP;
                maGameState.mBaseDriveThruTransform = lpSpecificAction->mBaseTransform;
                maGameState.mDriveThruTransform     = lpSpecificAction->mTransform;
                maGameState.mbDriveThruActive       = lpSpecificAction->mbDoPresentation;

                maGameState.mBaseDriveThruTransform.Right() = Vector3(0.61846203f, 0.0f, -0.785815f);
                maGameState.mBaseDriveThruTransform.Up() = Vector3(0.0f, 1.0f, 0.0f);
                maGameState.mBaseDriveThruTransform.At() = Vector3(0.785815f, 0.0f, 0.61846203f);
                maGameState.mBaseDriveThruTransform.Pos() = Vector3(2915.99f, 2.6198201f, -1590.3199f);
                break;
            }

            case E_ACTION_DRIVE_THRU_STOP_PRESENTATION:
                maGameState.mbDriveThruActive = false;
                maGameState.meDriveThruType   = GameState::E_DRIVETHRU_INVALID;
                break;

            case E_ACTION_ON_JUMP_START:
            {
                const OnJumpStartAction* lpJumpStartAction = static_cast<const OnJumpStartAction*>(lpAction);

                // The camera types are the trigger's: 1 custom (with an authored camera), 2 normal, 0 no cuts.
                if (lpJumpStartAction->meStuntCameraType == 1 && lpJumpStartAction->miCameraShot > 0)
                {
                    if (lpJumpStartAction->mbFirstTimeJumped)
                    {
                        maGameState.miThisFramesActionFlags |= 0x02;
                    }
                    else
                    {
                        maGameState.miThisFramesActionFlags |= 0x01;
                    }
                    maGameState.miActionRequestedCamera = lpJumpStartAction->miCameraShot;
                }
                else if (lpJumpStartAction->meStuntCameraType == 2 || lpJumpStartAction->meStuntCameraType == 0)
                {
                    maGameState.miThisFramesActionFlags |= 0x08;
                }
                break;
            }

            case E_ACTION_ON_STUNT_ELEMENT_COMPLETE:
            {
                const OnStuntElementCompleteAction* lpStuntAction = static_cast<const OnStuntElementCompleteAction*>(lpAction);

                switch (static_cast<s32>(lpStuntAction->meStuntElementType))
                {
                case 2:
                    maGameState.miThisFramesActionFlags |= 0x04;
                    break;
                case 1:
                    maGameState.miThisFramesActionFlags |= 0x10;
                    break;
                }
                break;
            }

            case 223:   // DWARF E_ACTION_CAR_ADDITION_PRESENTATION_START
            {
                const CarAdditionPresentationStartActionRecord* lpJoinAction =
                    reinterpret_cast<const CarAdditionPresentationStartActionRecord*>(lpAction);

                if (lpJoinAction->mbDoCamera)
                {
                    maGameState.mbNewCarAdded                       = true;
                    maGameState.mfCarAddedPresentationTimeRemaining = lpJoinAction->mfPresentationDuration;
                    maGameState.meAddedCarID =
                        lpInputBuffer->GetGlobalRaceCarInterface()->GetActiveRaceCarIndex(lpJoinAction->meAddedCarGlobalIndex);
                }
                break;
            }

            case 224:   // the presentation's end
                maGameState.mbNewCarAdded                       = false;
                maGameState.mfCarAddedPresentationTimeRemaining = 0.0f;
                break;

            case E_ACTION_CAR_SELECT_TRANSITION_IN:
            {
                const CarSelectTransitionInAction* lpCarSelectAction = static_cast<const CarSelectTransitionInAction*>(lpAction);

                if (lpCarSelectAction->mbStart)
                {
                    if (lpCarSelectAction->mbUnlockingCars)
                    {
                        maGameState.meJunkyardState = GameState::E_JY_INTRO_UNLOCKING_CARS;
                    }
                    else
                    {
                        maGameState.meJunkyardState = GameState::E_JY_INTRO_NO_CARS;
                    }
                }
                else
                {
                    maGameState.meJunkyardState = GameState::E_JY_CAR_SELECT;
                }
                maGameState.mbJunkyardCarModActive = false;
                break;
            }

            case E_ACTION_NEW_CAR_UNLOCKED:
            {
                const NewCarUnlockedAction* lpUnlockAction = static_cast<const NewCarUnlockedAction*>(lpAction);

                maGameState.meJunkyardState           = GameState::E_JY_CAR_UNLOCK;
                maGameState.mbNewCarUnlockedThisFrame = true;
                maGameState.miJunkyardPosIndex        = 0;
                maGameState.mUnlockedVehicleType      = lpUnlockAction->mCarModelId;
                maGameState.mbIsRivalUnlock           = true;
                break;
            }

            case E_ACTION_CAR_UNLOCK_END:
                if (maGameState.meJunkyardState == GameState::E_JY_CAR_UNLOCK)
                {
                    maGameState.meJunkyardState = GameState::E_JY_CAR_SELECT;
                }
                break;

            case E_ACTION_CAR_SELECT_MODIFICATION_SCREEN:
            {
                const CarSelectModificationScreen* lpCarModAction = static_cast<const CarSelectModificationScreen*>(lpAction);
                maGameState.mbJunkyardCarModActive = lpCarModAction->mbEntering;
                break;
            }

            case E_ACTION_CAR_SELECTION_CHANGED:
            {
                const CarSelectionChangedAction* lpCarSelectAction = static_cast<const CarSelectionChangedAction*>(lpAction);

                if (maGameState.meJunkyardState == GameState::E_JY_INACTIVE)
                {
                    maGameState.meJunkyardState = GameState::E_JY_CAR_SELECT;
                }
                maGameState.mbNewCarUnlockedThisFrame = false;
                maGameState.mJunkyardId               = lpCarSelectAction->mJunkyardId;
                maGameState.miJunkyardPosIndex        = 0;
                maGameState.mbJunkyardPosJustChanged  = true;
                maGameState.mbJunkyardPosIsLeft       = lpCarSelectAction->mbIsLeft;
                break;
            }

            case E_ACTION_CAR_SELECT_FINISHED:
            {
                const CarSelectExitAction* lpExitAction = static_cast<const CarSelectExitAction*>(lpAction);
                CGS_ASSERT_AT(lpExitAction, "lpExitAction", CGS_ARTIST_FILE, 1410);

                if (lpExitAction->mbOnlineCarSelect)
                {
                    maGameState.mbIsOnlineCarSelectActive = false;
                }
                else
                {
                    maGameState.meJunkyardState        = GameState::E_JY_INACTIVE;
                    maGameState.mbJunkyardCarModActive = false;
                }
                break;
            }

            case E_ACTION_RESET_PLAYER_CAR:
            {
                const ResetPlayerCarAction* lpResetPlayerCarAction = static_cast<const ResetPlayerCarAction*>(lpAction);
                maGameState.mbShouldResetPlayerCameraThisFrame = lpResetPlayerCarAction->mbResetPlayerCamera;
                break;
            }

            case E_ACTION_PAYBACK_ACTIVATED:
            {
                CGS_ASSERT_AT(lpAction, "lpAction", CGS_ARTIST_FILE, 1437);
                const PaybackActivatedAction* lpPaybackActivatedAction = static_cast<const PaybackActivatedAction*>(lpAction);
                maGameState.mbPaybackActive     = true;
                maGameState.meActivePaybackType = lpPaybackActivatedAction->mePaybackType;
                break;
            }

            case E_ACTION_PAYBACK_OVER:
                maGameState.mbPaybackActive     = false;
                maGameState.meActivePaybackType = BrnNetwork::E_PAYBACK_TYPE_COUNT;
                break;

            case E_ACTION_PLAYER_HIT_RIVAL:
                maGameState.mbPlayerAndRivalImpactOccured = true;
                maGameState.mbPlayerWonImpactAgainstRival = true;
                break;

            case E_ACTION_RIVAL_HIT_PLAYER:
                maGameState.mbPlayerAndRivalImpactOccured = true;
                maGameState.mbPlayerWonImpactAgainstRival = false;
                break;

            case E_ACTION_ON_TRAFFIC_CHECKING:
                maGameState.mbPlayerCheckedTraffic = true;
                break;

            case 132:   // DWARF HUDMessageStuntPerformed: the stunt record itself
            {
                const BrnGameState::StuntInfo* lpStuntAction = reinterpret_cast<const BrnGameState::StuntInfo*>(lpAction);
                maGameState.mbPlayerPerformedStunt = lpStuntAction->miStuntMultiplier > 0;
                break;
            }

            // Any of the six trigger kinds at the player's own car: they are inside a tunnel.
            case E_ACTION_SOUND_TRIGGER:
            {
                const SoundTriggerAction* lpSoundTriggerAction = static_cast<const SoundTriggerAction*>(lpAction);

                if (static_cast<u32>(lpSoundTriggerAction->mEntityId) == static_cast<u32>(mAllVehicleData.GetPlayer().mRaceCarState.mEntityId) &&
                    lpSoundTriggerAction->meResultType == SoundTriggerAction::E_TYPE_AT_ENTITY)
                {
                    if ((lpSoundTriggerAction->muActiveTriggers & 0x01) != 0 || (lpSoundTriggerAction->muActiveTriggers & 0x02) != 0 ||
                        (lpSoundTriggerAction->muActiveTriggers & 0x04) != 0 || (lpSoundTriggerAction->muActiveTriggers & 0x08) != 0 ||
                        (lpSoundTriggerAction->muActiveTriggers & 0x10) != 0 || (lpSoundTriggerAction->muActiveTriggers & 0x20) != 0)
                    {
                        maGameState.mbPlayerInTunnel = true;
                    }
                }
                break;
            }

            case E_ACTION_RACE_CAR_REACHED_CHECKPOINT:
            {
                const RaceCarReachedCheckpointAction* lpCheckpointAction = static_cast<const RaceCarReachedCheckpointAction*>(lpAction);

                if (lpInputBuffer->GetGlobalRaceCarInterface()->GetActiveRaceCarIndex(lpCheckpointAction->meGlobalRaceCarIndex) ==
                    lpInputBuffer->GetPlayerCarIndex())
                {
                    maGameState.mbPlayerHitCheckpointThisFrame = true;
                }
                break;
            }

            case E_ACTION_SHOWTIME_INTRO_START:
            {
                const ShowtimeIntroAction* lpShowtimeIntro = static_cast<const ShowtimeIntroAction*>(lpAction);
                maGameState.mShowTimeInfo.mbInIntro = lpShowtimeIntro->mbStart;
                break;
            }

            case E_ACTION_ROAD_RAGE_PLAYER_DAMAGE:
            {
                const RoadRagePlayerDamageAction* lpDamageAction = static_cast<const RoadRagePlayerDamageAction*>(lpAction);
                maGameState.mfHowCloseToTotalled            = lpDamageAction->mfHowCloseToTotalled;
                maGameState.mbRoadRageOneMoreCrashToWrecked = lpDamageAction->mbOneMoreCrashToTotalled;
                maGameState.mbRoadRageTotalled              = lpDamageAction->mbPlayerTotalled;
                break;
            }

            case E_ACTION_JUST_BOUNCED:
            {
                const JustBouncedAction* lpBounceAction = static_cast<const JustBouncedAction*>(lpAction);
                maGameState.mShowTimeInfo.mbComboLevelIncreasedThisFrame =
                    maGameState.mShowTimeInfo.miComboLevel < lpBounceAction->miCurrentComboCount;
                maGameState.mShowTimeInfo.miComboLevel             = lpBounceAction->miCurrentComboCount;
                maGameState.mShowTimeInfo.miTotalVehiclesHit       = lpBounceAction->miTotalVehiclesCrashed;
                maGameState.mShowTimeInfo.mbVehicleImpactThisFrame = lpBounceAction->mbOnCar && lpBounceAction->mbGoodImpact;
                break;
            }

            case E_ACTION_JUST_APPLIED_EXTRA_SPIN:
                maGameState.mShowTimeInfo.mbExtraSpinThisFrame = true;
                break;

            case E_ACTION_VEHICLE_HIT:
            {
                const VehicleHitAction* lpHitAction = static_cast<const VehicleHitAction*>(lpAction);

                if (lpHitAction->miComboBonusEarned == 0)
                {
                    maGameState.mShowTimeInfo.mbCrushComboThisFrame      = (lpHitAction->miTotalVehiclesCrashed % 10) == 0;
                    maGameState.mShowTimeInfo.mbEarntMultiplierThisFrame = lpHitAction->miScoreMultiplierEarned > 0;
                }
                break;
            }

            case E_ACTION_BROADCAST_MODE_FINISH_LINES:
            {
                const BroadcastModeFinishLinesAction* lpFinishLines = static_cast<const BroadcastModeFinishLinesAction*>(lpAction);
                maGameState.mFinishLineID           = lpFinishLines->mFinishLineID;
                maGameState.mFinishLineNorthmostDir = lpFinishLines->mBoxRegion.ComputeDirection();
                break;
            }

            case E_ACTION_CAR_SELECTION_CHANGED_DROPIN:
            {
                const CarSelectionChangedDropInAction* lpCarSelectionChangedDropInAction =
                    static_cast<const CarSelectionChangedDropInAction*>(lpAction);
                maGameState.mbJunkyardPosIsLeft                = lpCarSelectionChangedDropInAction->mbIsLeft;
                maGameState.mbJunkyardPlayerRespawnedThisFrame = true;
                break;
            }

            case E_ACTION_CAR_SELECT_READY:
            {
                const CarSelectReadyAction* lpCarSelectReadyAction = static_cast<const CarSelectReadyAction*>(lpAction);

                if (lpCarSelectReadyAction->miCarSelectFlow == 2)
                {
                    maGameState.mbIsOnlineCarSelectActive          = true;
                    maGameState.mbHasOnlineCarSelectBeenAborted    = false;
                    maGameState.mbOnlineCarSelectCanStartRaceIntro = false;
                    maGameState.mbOnlineCarSelectMustClampToCar    = false;
                }
                break;
            }

            case 85:   // DWARF CarSelectOnlineCarIsShowable: one bool
                maGameState.mbOnlineCarSelectCarIsShowable = *reinterpret_cast<const bool*>(lpAction);
                break;

            default:
                break;
            }

            liType = lpActionQueue->GetNextEvent(lpAction, &lpAction, &liActionSize);
        }

        if (maGameState.mbJunkyardSelectionChangedMessageWaiting)
        {
            maGameState.mbJunkyardSelectionChangedMessageWaiting           = false;
            maGameState.mbJunkyardSelectionChangedMessageReceivedThisFrame = true;
        }
        if (maGameState.mbJunkyardCarUnlockTickedClosedThisFrameMessageWaiting)
        {
            maGameState.mbJunkyardCarUnlockTickedClosedThisFrameMessageWaiting = false;
            maGameState.mbJunkyardCarUnlockTickedClosedThisFrame               = true;
        }
        if (maGameState.mbRankUpMessageWaiting)
        {
            maGameState.mbRankUpMessageWaiting           = false;
            maGameState.mbRankUpMessageReceivedThisFrame = true;
        }
        if (mbForceSloMoNotAllowed)
        {
            maGameState.mbCanUseSlomo = false;
        }

        if (maGameState.mbCrashActive && !lpInputBuffer->GetRaceCarInfo()[lpInputBuffer->GetPlayerCarIndex()].mRaceCarState.mbCrashing)
        {
            maGameState.mbPlayerWasTakenDown = false;
        }
        maGameState.mbCrashActive = lpInputBuffer->GetRaceCarInfo()[lpInputBuffer->GetPlayerCarIndex()].mRaceCarState.mbCrashing;
        if (maGameState.mbCrashActive)
        {
            maGameState.mfCrashTimeRemaining -= lpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();
        }
        else
        {
            maGameState.mfCrashTimeRemaining = 6.0f;   // 0x820095C0
        }

        if (lpInputBuffer->GetControllerInfo()->mbAnyInput || lpInputBuffer->IsSimPaused())
        {
            maGameState.mfPadInactiveTime = 0.0f;
        }
        else
        {
            maGameState.mfPadInactiveTime += lpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();
        }

        if (lpInputBuffer->GetRaceCarInfo()[lpInputBuffer->GetPlayerCarIndex()].mbEngineOn ||
            lpInputBuffer->GetControllerInfo()->mbAnyInput || lpInputBuffer->IsSimPaused())
        {
            maGameState.mfPlayerInactiveTime = 0.0f;
        }
        else
        {
            maGameState.mfPlayerInactiveTime += lpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();
        }

        if (lpInputBuffer->GetRaceCarInfo()[lpInputBuffer->GetPlayerCarIndex()].mbEngineOn)
        {
            maGameState.mbPlayerBeenActive = true;
        }

        // Debug menu: draw the eight event finish lines and end the event in the one the player stands in.
        if (mbDebugTestFinishLines && !mbDebugForceEventStateToActive &&
            maGameState.mEventState.GetCurrent() != GameState::E_EVENT_STATE_POST_EVENT && lpIO->mpWorldMap->HasLoadedData())
        {
            const s32   liFinishLineIdCount = 8;
            const CgsID laFinishLineId[liFinishLineIdCount] = { 557289, 557288, 557321, 557287, 557285, 557284, 557286, 557290 };
            s32         liLoop;
            CgsDev::DebugInterface lDebug;

            for (liLoop = 0; liLoop < liFinishLineIdCount; ++liLoop)
            {
                const BrnTrigger::Landmark* lpLandmark = lpIO->mpWorldMap->GetTriggerData()->FindLandmark(laFinishLineId[liLoop]);
                CGS_ASSERT_AT(lpLandmark != 0, "lpLandmark != NULL", CGS_ARTIST_FILE, 1695);
                CGS_ASSERT_AT(lpLandmark->GetBoxRegion() != 0, "lpLandmark->GetBoxRegion() != NULL", CGS_ARTIST_FILE, 1696);

                const BrnTrigger::BoxRegion& lBoxRegion = *lpLandmark->GetBoxRegion();
                Vector3        lBoxScale         = lBoxRegion.GetDimensions();
                Matrix44Affine lBoxToWorld       = lBoxRegion.ComputeTransform();
                Matrix44Affine lBoxToWorldScaled = rw::math::vpu::Matrix44AffineFromScale(lBoxScale) * lBoxToWorld;
                Matrix44Affine lWorldToBox       = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lBoxToWorld);
                Matrix44Affine lWorldToBoxScaled =
                    lWorldToBox * rw::math::vpu::Matrix44AffineFromScale(Vector3(CgsNumeric::NewtonRaphsonReciprocal(lBoxScale.mV)));

                static rw::RGBA lInRGBA(255, 0, 0, 128);    // 0x82FAAD2C
                static rw::RGBA lOutRGBA(0, 255, 0, 128);   // 0x82FAAD30

                Vector3 lBoxSpacePlayerPos =
                    rw::math::vpu::TransformPoint(mAllVehicleData.GetPlayer().mRaceCarState.mTransform.Pos(), lWorldToBoxScaled);
                if (rw::math::vpu::CompAllTrue(rw::math::vpu::CompLessThan(rw::math::vpu::Abs(lBoxSpacePlayerPos), rw::math::vpu::GetVector3_One())).GetBool())
                {
                    lDebug.GetRender().DrawSolidBox(rw::math::vpu::GetVector3_One(), -rw::math::vpu::GetVector3_One(), lBoxToWorldScaled, lInRGBA);
                    maGameState.mFinishLineID           = laFinishLineId[liLoop];
                    maGameState.mFinishLineNorthmostDir = lBoxToWorld.GetZ();
                    maGameState.meEventType             = 0;
                    maGameState.mEventState.SetCurrent(GameState::E_EVENT_STATE_POST_EVENT);
                    maGameState.mbWonLastEvent          = true;
                }
                else
                {
                    lDebug.GetRender().DrawSolidBox(rw::math::vpu::GetVector3_One(), -rw::math::vpu::GetVector3_One(), lBoxToWorldScaled, lOutRGBA);
                }
            }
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
                                   lpIO->mpInputBuffer->GetControllerInfo()->mCameraModifier,
                                   lpIO->mpInputBuffer->GetControllerInfo()->mbLookback,
                                   lpIO->mpInputBuffer->IsSimPaused());
        mSphericalRotationController.Update(lTimestep.Get(BrnDirector::Timestep::E_GAME),
                                            lpIO->mpInputBuffer->GetControllerInfo()->mCameraModifier,
                                            lpIO->mpInputBuffer->GetControllerInfo()->mbLookback,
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
                                              *lpIO->mpInputBuffer->GetControllerInfo(), lbCanHaveDebugControllerFocus,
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
                                   lpIO->mpInputBuffer->GetControllerInfo()->mCameraModifier,
                                   lpIO->mpInputBuffer->GetControllerInfo()->mbLookback,
                                   lpIO->mpInputBuffer->IsSimPaused());
        mSphericalRotationController.Update(lTimestep.Get(BrnDirector::Timestep::E_GAME),
                                            lpIO->mpInputBuffer->GetControllerInfo()->mCameraModifier,
                                            lpIO->mpInputBuffer->GetControllerInfo()->mbLookback,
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
                                                           *lpIO->mpInputBuffer->GetControllerInfo(),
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

        lDebugPrinterInfo.mfX = (lMetrics.mfScreenWidth * 2.0f) / 3.0f;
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
            bool lbIsNewCameraThisFrame = HACK_lpLastBehaviour != lCamera.GetDebugInfoBehaviour();
            if (lbIsNewCameraThisFrame && !lCamera.GetState().IsFlagSet(Camera::CameraState::E_FLAG_NEW_THIS_FRAME))
            {
                lCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_NEW_THIS_FRAME, lbIsNewCameraThisFrame);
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
                lpIO->mpInputBuffer->GetControllerInfo()->mbTakeScreenshot)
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
                lpIO->mpInputBuffer->GetControllerInfo()->mbRequestSloMo &&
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
        lpIO->mpOutputBuffer->GetTimerRequestInterface()->GetSimTimerRequests()->SetTimestepMultiplier(lfTimeScale);

        UpdateDebugInfo(lCamera);
        DebugDisplayCurrentCamera(lCamera);
        mBehaviourManager.PrepareBehaviours(lpIO->mpResourceManager);
        UpdateAttribSys(lpIO->mpInputBuffer);

        if ((mbDebugTestFinishLines && lpIO->mpOutputBuffer->GetDirectorOutputInterface()->GetFinishedPostRacePresentation()) ||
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
