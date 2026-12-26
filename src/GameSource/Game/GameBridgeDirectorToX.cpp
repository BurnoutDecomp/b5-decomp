// ============================================================================
// GameBridgeDirectorToX.cpp -- BrnGame::BrnGameModule::BridgeDirectorToGui
//
// X360 BrnGameModule::BridgeDirectorToGui @0x823DD5C0 (its own asserts name this file,
// GameBridgeDirectorToX.cpp:100 / :101). Runs inside DoUpdate_GUI under the GUI-input
// write bracket with the director output read-locked, and turns the director's per-frame
// requests into GUI events:
//
//   out+0x750 (request hook enumeration)              -> 500 GuiEvent<500>
//   CameraOutput.mEffects.mbHasStopHookNameString     -> 496 GuiPFXHookStopEvent
//   CameraOutput.mEffects.mbHasStartHookNameString    -> 495 GuiPFXHookEvent (six maxima = the blend)
//   CameraOutput.mEffects.mBackgroundEffectRequest    -> 498 start (pending, no stop) / 499 stop
//   CameraOutput.mEffects.muRequestedPostFxId != 0    -> 495 by GUID (maxima 1.0, empty name)
//
// The console function also posts GuiEventTogglePictureParadise (camera state flag 14
// edges + TrainingManager::OnTogglePictureParadise), GuiEventPreraceTrigger and events
// 296 / 297 (director output interface bytes), GuiEventSetBlackBars (camera+272 while
// state bit 1 is set, else 1.0), GuiEventDirectorSettings (out+0x751) and hands the
// CgsCamera to the GUI input (InputBuffer::SetCamera). [FLAG] those legs are not
// transcribed here -- none of their event types has a home on this build yet.
// ============================================================================

#include "GameSource/Game/BrnGameModule.hpp"

#include "GameSource/Resource/BrnGameDataModuleIO.h"                                  // GameDataIO::InputBuffer (BridgeDirectorToResource)
#include "GameSource/Graphics/BrnRendererModuleIO.h"                                 // RendererIO::InputBuffer::SetBrnCamera
#include "GameShared/GameClasses/Gui/CgsGuiModule.h"                              // CgsGui::GuiModule::AddGuiEvent (the static by-reference publisher)
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                               // CgsGui::GuiEvent<500>
#include "GameShared/GameClasses/Core/CgsAssert.h"                               // CGS_ASSERT
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIOOutputBuffer.hpp"  // BrnDirector::DirectorIO::OutputBuffer
#include "GameSource/Director/Camera/Camera.h"                                    // BrnDirector::Camera::Camera / CameraEffects
#include "GameSource/Director/Utils/BrnDirectorEffectTrigger.h"                   // BrnDirector::BackgroundEffectRequest
#include "GameSource/Gui/Events/BrnGuiPFXEvents.h"                                // the 495..499 records
#include "GameSource/Gui/Events/BrnGuiEventSetBlackBars.h"

#include "GameShared/GameClasses/Development/Log/CgsLog.h"                       // [diag] CgsDev::Log::gpDebugPrint
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                             // the prerace / picture paradise / settings events
#include "GameSource/Director/Camera/BrnCameraState.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                           // CgsCore::SPrintf
#include "GameShared/GameClasses/Sound/CgsSoundUtils.h"                           // DataPoint<bool> (the state's flags over time)
#include "GameShared/GameClasses/Development/CgsStrStream.h"                      // CGS_ASSERT_STREAM_AT
#define CGS_ARTIST_GAMEBRIDGEDIRECTORTOX_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/GameBridgeDirectorToX.cpp"


namespace BrnGame
{
    // DWARF GameBridgeDirectorToX.cpp:45. ARTIST holds no standalone copy: DoDispatch @0x823DC458 expands it
    // (0x823DC590..0x823DC5A8) with the renderer input write-locked and the director output read-locked.
    void BrnGameModule::BridgeDirectorToRender(RendererIO::InputBuffer* lpRendererInput,
                                               const BrnDirector::DirectorIO::OutputBuffer* lpDirectorOutput)
    {
        lpRendererInput->SetBrnCamera(*lpDirectorOutput->GetCameraOutput());
    }

    // DWARF GameBridgeDirectorToX.cpp:62. ARTIST holds no standalone copy: LoadDirectorModule @0x823E74C0 expands it
    // (0x823E7548..0x823E7574) with the input write-locked and the director output read-locked.
    void BrnGameModule::BridgeDirectorToResource(BrnResource::GameDataIO::InputBuffer* lpGDMInput,
                                                 const BrnDirector::DirectorIO::OutputBuffer* lpDirectorOutputBuffer)
    {
        lpGDMInput->GetAttribSysRequestInterface()->Append(
            lpDirectorOutputBuffer->GetVaultRequestInterface());
        lpGDMInput->AppendRequestInterface(lpDirectorOutputBuffer->GetResourceRequestInterface());
    }

    // DWARF BrnGameModule.h:814: the director's ray requests go to the scene manager. Expanded in DoUpdate_Director
    // (ARTIST 0x823E8FEC..0x823E8FFC).
    void BrnGameModule::BridgeDirectorToWorldPreSceneQueries(
        const BrnDirector::DirectorIO::SceneQueryOutputBuffer* lpDirectorSceneQueryOutputBuffer,
        CgsSceneManager::SceneManagerIO::InputBuffer_Query* lpSceneInputBuffer_Query)
    {
        lpSceneInputBuffer_Query->GetSceneQueryInterface()->Append(*lpDirectorSceneQueryOutputBuffer->GetSceneQueryInterface());
    }

    // ARTIST 0x823DD5C0 (DWARF GameBridgeDirectorToX.cpp:98): what the front end has to know of the director's frame.
    void BrnGameModule::BridgeDirectorToGui(CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput,
                                            const BrnDirector::DirectorIO::OutputBuffer* lpDirectorOutputBuffer)
    {
        using BrnDirector::Camera::CameraState;

        CGS_ASSERT_STREAM_AT(lpGuiInput, "Invalid Gui Input buffer passed to BrnGameModule::BridgeDirectorToGui",
                             CGS_ARTIST_GAMEBRIDGEDIRECTORTOX_FILE, 100);
        CGS_ASSERT_STREAM_AT(lpDirectorOutputBuffer, "Invalid director output buffer passed to BrnGameModule::BridgeDirectorToGui",
                             CGS_ARTIST_GAMEBRIDGEDIRECTORTOX_FILE, 101);

        CgsGraphics::Camera lCamera;
        lpDirectorOutputBuffer->GetCameraOutput()->CopyToCgsCamera(&lCamera);

        const CameraState lCameraState = lpDirectorOutputBuffer->GetCameraOutput()->GetState();
        bool lbEnteringPP = lCameraState.GetFlagAsDataPoint(CameraState::E_FLAG_IS_PICTURE_PARADISE).HasChangedTo(true);
        bool lbLeavingPP = lCameraState.GetFlagAsDataPoint(CameraState::E_FLAG_IS_PICTURE_PARADISE).HasChangedTo(false);
        if (lbEnteringPP)
        {
            BrnGui::GuiEventTogglePictureParadise lToggleParadise;
            lToggleParadise.mbShow = true;
            mGuiModule.AddGuiEvent(lToggleParadise, lpGuiInput);
            mGameStateModule.GetTrainingManager()->OnTogglePictureParadise(true);
        }
        else if (lbLeavingPP)
        {
            BrnGui::GuiEventTogglePictureParadise lToggleParadise;
            lToggleParadise.mbShow = false;
            mGuiModule.AddGuiEvent(lToggleParadise, lpGuiInput);
            mGameStateModule.GetTrainingManager()->OnTogglePictureParadise(false);
        }

        u32 luTempRivalID;
        f32 lfRivalDuration;
        if (lpDirectorOutputBuffer->GetDirectorOutputInterface()->IsIntroCameraStartingToLookAtRival(&luTempRivalID, &lfRivalDuration))
        {
            BrnGui::GuiEventPreraceTrigger lRivalTrigger;
            lRivalTrigger.mfMessageDuration = lfRivalDuration;
            mGuiModule.AddGuiEvent(lRivalTrigger, lpGuiInput);
        }

        if (lpDirectorOutputBuffer->GetDirectorOutputInterface()->GetStartRivalPresentation())
        {
            CgsGui::GuiEvent<296> lRivalStart;
            mGuiModule.AddGuiEvent(lRivalStart, lpGuiInput);
        }

        if (lpDirectorOutputBuffer->GetDirectorOutputInterface()->GetFinishedPostRacePresentation())
        {
            CgsGui::GuiEvent<297> lRivalStop;
            mGuiModule.AddGuiEvent(lRivalStop, lpGuiInput);
        }

        // Without a valid camera the bars cover the whole screen.
        if (!lpDirectorOutputBuffer->GetCameraOutput()->GetState().IsFlagSet(CameraState::E_FLAG_VALID))
        {
            BrnGui::GuiEventSetBlackBars lBarsChangeRequest;
            lBarsChangeRequest.lfSingleBarSize = 1.0f;
            mGuiModule.AddGuiEvent(lBarsChangeRequest, lpGuiInput);
        }
        else
        {
            BrnGui::GuiEventSetBlackBars lBarsChangeRequest;
            lBarsChangeRequest.lfSingleBarSize = lpDirectorOutputBuffer->GetCameraOutput()->GetEffects().mfBlackBarAmount;
            mGuiModule.AddGuiEvent(lBarsChangeRequest, lpGuiInput);
        }

        if (lpDirectorOutputBuffer->GetRequestHookEnumeration())
        {
            CgsGui::GuiEvent<500> lEnumEvent;
            mGuiModule.AddGuiEvent(lEnumEvent, lpGuiInput);
        }

        // The two named hooks leave the GUID unwritten: EffectsArbitrator::EventUpdate goes by the name.
        if (lpDirectorOutputBuffer->GetCameraOutput()->GetEffects().HasStopHookNameString())
        {
            BrnGui::GuiPFXHookStopEvent lHookEvent;
            CgsCore::SPrintf(lHookEvent.macName, sizeof(lHookEvent.macName), "%s",
                             lpDirectorOutputBuffer->GetCameraOutput()->GetEffects().GetStopHookNameString());
            mGuiModule.AddGuiEvent(lHookEvent, lpGuiInput);
        }

        if (lpDirectorOutputBuffer->GetCameraOutput()->GetEffects().HasStartHookNameString())
        {
            BrnGui::GuiPFXHookEvent lHookEvent;
            lHookEvent.Construct();
            const f32 kfBlendAmount = lpDirectorOutputBuffer->GetCameraOutput()->GetEffects().GetStartHookNameBlendAmount();
            lHookEvent.mfMaximumDepthOfFieldWeight = kfBlendAmount;
            lHookEvent.mfMaximumVignetteWeight     = kfBlendAmount;
            lHookEvent.mfMaximum2DTintWeight       = kfBlendAmount;
            lHookEvent.mfMaximum3DTintWeight       = kfBlendAmount;
            lHookEvent.mfMaximumBloomWeight        = kfBlendAmount;
            lHookEvent.mfMaximumBlurWeight         = kfBlendAmount;
            CgsCore::SPrintf(lHookEvent.macName, sizeof(lHookEvent.macName), "%s",
                             lpDirectorOutputBuffer->GetCameraOutput()->GetEffects().GetStartHookNameString());
            mGuiModule.AddGuiEvent(lHookEvent, lpGuiInput);
        }

        const BrnDirector::BackgroundEffectRequest& lBackgroundEffectRequest =
            lpDirectorOutputBuffer->GetCameraOutput()->GetEffects().GetBackgroundEffectRequest();
        if (lBackgroundEffectRequest.HasBackgroundStartRequest())
        {
            BrnGui::GuiPFXStartBackgroundHookEvent lHookEvent;
            lHookEvent.muGuid = 0;
            lHookEvent.mfMaximumWeight = lBackgroundEffectRequest.GetBackgroundStartRequestBlendAmount();
            CgsCore::SPrintf(lHookEvent.macName, sizeof(lHookEvent.macName), "%s",
                             lBackgroundEffectRequest.GetBackgroundStartRequestHookName());
            mGuiModule.AddGuiEvent(lHookEvent, lpGuiInput);
        }
        if (lBackgroundEffectRequest.HasBackgroundStopRequest())
        {
            BrnGui::GuiPFXStopBackgroundHookEvent lHookEvent;
            lHookEvent.muGuid = 0;
            CgsCore::SPrintf(lHookEvent.macName, sizeof(lHookEvent.macName), "%s",
                             lBackgroundEffectRequest.GetBackgroundStopRequestHookName());
            mGuiModule.AddGuiEvent(lHookEvent, lpGuiInput);
        }

        u32 liRequestedPostFX = lpDirectorOutputBuffer->GetCameraOutput()->GetEffects().GetRequestedPostFX();
        if (liRequestedPostFX != 0)
        {
            BrnGui::GuiPFXHookEvent lHookEvent;
            lHookEvent.Construct();
            lHookEvent.muGuid = liRequestedPostFX;
            lHookEvent.macName[0] = 0;
            mGuiModule.AddGuiEvent(lHookEvent, lpGuiInput);
        }

        if (lpDirectorOutputBuffer->HasNewProfileData())
        {
            BrnGui::GuiEventDirectorSettings lDirectorSettingsEvent;
            lDirectorSettingsEvent.mDirectorProfileData = *lpDirectorOutputBuffer->GetDirectorProfileData();
            mGuiModule.AddGuiEvent(lDirectorSettingsEvent, lpGuiInput);
        }

        lpGuiInput->SetCamera(lCamera);
    }
}
