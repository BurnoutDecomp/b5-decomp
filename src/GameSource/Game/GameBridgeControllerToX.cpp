// ============================================================================
// b5-decomp/src/GameSource/Game/GameBridgeControllerToX.cpp
//
// The BrnGame::BrnGameModule controller-bridge family. Each per-frame bridge reads
// player-0's pad record (CgsInput::InputIO::PadOutputInformation, via
// CgsInput::InputIO::OutputBuffer::GetPadInfo BY NAME) and publishes the controller
// state into a downstream subsystem's input buffer (Director / World / GameState / GUI),
// reusing the committed input-buffer homes BY NAME.
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX:
//   GetPadInfoForPlayer0           0x823C0EA0
//   MapActionInfoToDebugController 0x823AA580
//   BridgeControllerToDirector     0x823C0F70
//   BridgeControllerToWorld        0x823CD890
//   BridgeControllerToGameState    0x823CD738  (ledger dest BrnGameStateModuleIO.h;
//                                               co-located here -- it is a BrnGameModule method
//                                               sharing the GetPadInfoForPlayer0 helper. FLAGGED.)
//   BridgeControllerToGui          0x823E6B18
//
// HONEST PLACEHOLDERS (FLAGGED): CgsGui::GuiModule + its GuiEvent payloads, the
// debug-controller / director-controller-info images, the global action-index tables, and
// the GameState bind/unbind result QUEUE SEATS (buffer +0x2BE8 / +0x2C54 / +0x2CC0 -- addresses
// now measured, see the inline block) are not yet homed -- see GameBridgeControllerToX.h and the
// inline FLAG comments. Each is modelled by-name so the bodies compile and encode the
// real control flow + store-for-store data flow.
//
// ⭐ [A2 bridge-fidelity, 2026-08-29] BridgeControllerToGui repaired against 0x823E6B18:
//   (a) the menu-accept early-out is now the console's THREE arms (45, then 55 gated on 54-not-held,
//       then 54) instead of the single 45 arm the tree carried -- see the block comment there;
//   (b) every `(0x1AC + 0x18 - 0x18) / 8` style pseudo-derivation is gone. The console holds
//       r24 = padRecord + 0x18 == &maActionInfo[0] across the whole function, so each displacement
//       is maActionInfo[(disp - 4) / 8].muStatus; the ids are now named constants at the top of the
//       namespace. Re-derived: change-car = 53 pressed + 55 held; language cycle = 56 held + 48
//       pressed (NOT 45 -- s3_input.md's guess). Values are unchanged; the addressing is now real.
//   gaiGuiActionIndexTable / gaiGuiMenuAxisActionTable are untouched recovered console data.
//
// BridgeControllerToGameState consumes the actual per-pass PreWorldInputBuffer.
// Its staging caller owns the write lock and destroys that buffer after the update.
//
// ⭐ [crash parity FX-BRIDGES CC-9, 2026-09-24] BridgeControllerToWorld's Showtime-intro override
// (0x823CDB80..0x823CDBCC) is reconstructed -- it was a comment -- and the controls record is the
// real BrnWorld::PlayerVehicleControls (the bridge-local WorldVehicleControlsImage is retired).
// ============================================================================
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/GameBridgeControllerToX.cpp"
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Game/GameBridgeControllerToX.h"

#include "GameShared/GameClasses/Gui/CgsGuiModule.h"               // CgsGui::GuiModule::AddGuiEvent<T> (the real GUI event sink)

#include "GameShared/GameClasses/Core/CgsAssert.h"                // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/System/Input/CgsInputModuleIO.h" // CgsInput::InputIO::OutputBuffer / PadOutputInformation / ActionInfo
#include "GameShared/GameClasses/System/Input/CgsInputTypes.h"    // CgsInput::KU_NUMBER_OF_PADS
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIO.h" // BrnDirector::DirectorIO::InputBuffer
#include "GameSource/World/BrnWorldModuleIO.h"                    // BrnWorldIO::UpdateInputBuffer
#include "GameSource/GameState/BrnGameStateModuleIO.h"            // BrnGameState::GameStateModuleIO::PreWorldInputBuffer
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"  // CgsModule::VariableEventQueue<13312,16>

#include "GameShared/GameClasses/Development/Log/CgsLog.h"        // [DIAG] CgsDev::Log::gpDebugPrint ([showtime-intro])

#include <cmath>     // std::fabs
#include <cstdlib>   // std::getenv ([DIAG])
#include <cstring>   // std::memcpy

namespace BrnGame
{
    // DWARF GameBridgeControllerToX.cpp:37 / :56, ARTIST 0x820352F0.
    static const EGameInputActions KAE_BASIC_CONTROLLER_EVENTS[] =
    {
        E_GAMEINPUTACTIONS_GUI_SELECT,    E_GAMEINPUTACTIONS_GUI_BACK,      E_GAMEINPUTACTIONS_GUI_CANCEL,    E_GAMEINPUTACTIONS_GUI_OPTION0,
        E_GAMEINPUTACTIONS_GUI_OPTION1,   E_GAMEINPUTACTIONS_GUI_OPTION2,   E_GAMEINPUTACTIONS_GUI_LSHOULDER, E_GAMEINPUTACTIONS_GUI_RSHOULDER,
        E_GAMEINPUTACTIONS_GUI_LTRIGGER,  E_GAMEINPUTACTIONS_GUI_RTRIGGER,  E_GAMEINPUTACTIONS_GUI_START,     E_GAMEINPUTACTIONS_GUI_LTHUMB,
        E_GAMEINPUTACTIONS_GUI_RTHUMB,    static_cast<EGameInputActions>(21), E_GAMEINPUTACTIONS_GUI_CAR_LOG, E_GAMEINPUTACTIONS_GUI_EVENT_DETAILS
    };
    static const s32 KI_NUM_BASIC_CONTROLLER_EVENTS = sizeof(KAE_BASIC_CONTROLLER_EVENTS) / sizeof(KAE_BASIC_CONTROLLER_EVENTS[0]);

    // DWARF :60 / :71, ARTIST 0x82035330: the directions, which repeat while held.
    static const EGameInputActions KAE_COMPLEX_CONTROLLER_EVENTS[] =
    {
        E_GAMEINPUTACTIONS_GUI_DPAD_UP,   E_GAMEINPUTACTIONS_GUI_DPAD_DOWN, E_GAMEINPUTACTIONS_GUI_DPAD_LEFT, E_GAMEINPUTACTIONS_GUI_DPAD_RIGHT,
        E_GAMEINPUTACTIONS_GUI_UP,        E_GAMEINPUTACTIONS_GUI_DOWN,      E_GAMEINPUTACTIONS_GUI_LEFT,      E_GAMEINPUTACTIONS_GUI_RIGHT
    };
    static const s32 KI_NUM_COMPLEX_CONTROLLER_EVENTS = sizeof(KAE_COMPLEX_CONTROLLER_EVENTS) / sizeof(KAE_COMPLEX_CONTROLLER_EVENTS[0]);

    // DWARF :73, ARTIST 0x82FAE490: when each held direction repeats next.
    f32 lafComplexControllerEventTimes[KI_NUM_COMPLEX_CONTROLLER_EVENTS];

    // DWARF :82 / :83, ARTIST 0x82035350 and 0x82004014.
    static const f32 KF_INITIAL_COMPLEX_BUTTON_WAIT = 0.8f;
    static const f32 KF_SUBSIQUENT_COMPLEX_BUTTON_WAIT = 0.1f;

    // ========================================================================================
    // ⭐⭐ [D2 gesture-sink] THE SINK IS REAL NOW -- AND THE COMMENT THAT USED TO SIT HERE WAS
    // WRONG ABOUT THE CONSOLE, WHICH IS WHY IT PRESCRIBED AN IMPOSSIBLE FIX.
    //
    // What it said: "X360 sub_823B8EC0 write-locks the buffer at gameStateModule + 0x2BE8 and
    // returns it ... promote to &gameStateModule->mPreWorldControllerBuffer when the module is
    // homed", and until then it handed back a FILE-STATIC throwaway. The throwaway is the whole
    // defect: SetButtonPressed ran every frame and wrote the offline event-start gesture byte
    // (+0x45, ControllerInput::mbRaceModePressed) into an object no consumer can name, so
    // ShouldStartSnapRaceMode could never see the player hold accelerator + brake. (It also
    // LockForWrite()d a static and never unlocked it -- the second call would have asserted
    // "Already locked for write". Nothing ever called this bridge on PC, so that never fired.)
    //
    // ⛔ MEASURED, sub_823B8EC0 IS A METHOD OF THE BUFFER, NOT OF THE MODULE. Its body tests
    // `(*a1 >> 3) & 1` -- the IOBuffer write-lock bit at a1+0 -- fires "Not locked for writing"
    // at BrnGameStateModuleIO.h:144, and returns `a1 + 11240`. So +0x2BE8 is an offset INSIDE
    // PreWorldInputBuffer (its input BIND-result queue), and `a2` in
    // BridgeControllerToGameState @0x823CD738 is the BUFFER ITSELF -- which the SetButtonPressed
    // call site proves outright: `SetButtonPressed(a2, result + 24, ...)` passes a2 straight in
    // as `this` to a PreWorldInputBuffer method.
    //
    // Where the console's buffer comes from: BrnGameModule::DoUpdate_GameStatePreWorld
    // @0x823EE0E8 stages it per frame out of the update IOBufferStack
    // (`CreateIOBuffer<GameStateModuleIO::PreWorldInputBuffer>(stack, &buf, "GameStatePreWorld")`),
    // runs BridgeNetworkToGameState + BridgeControllerToGameState against it, hands it to
    // GameStateModule::PreWorldUpdate, and DestroyIOBuffer()s it at the tail.
    //
    // DoUpdate_GameStatePreWorld now supplies that native staged buffer.
    // Its LockBuffersForIO bracket owns the write lock used by SetButtonPressed.
    // =========================================================================
    // GetPadInfoForPlayer0  (X360 0x823C0EA0)
    // =========================================================================
    const CgsInput::InputIO::PadOutputInformation* BrnGameModule::GetPadInfoForPlayer0(
        const CgsInput::InputIO::OutputBuffer* lpInputModuleOutput, s32* lpPlayerPort)
    {
        // ARTIST 0x823C0EC8 checks the input state before probing the player-zero pad.
        if (miInputModuleState == 4)
        {
            const CgsInput::InputIO::PadOutputInformation* lpPadInfo =
                lpInputModuleOutput->GetPadInfo(miPlayer0ControllerPort);
            // The input record's player ID is signed (ARTIST 0x823C0EE8).
            if (static_cast<s32>(lpPadInfo->muConnectionWord) == 0)
            {
                *lpPlayerPort = miPlayer0ControllerPort;
                CGS_ASSERT_AT(static_cast<u32>(miPlayer0ControllerPort) <= CgsInput::KU_NUMBER_OF_PADS,
                    "miPlayer0ControllerPort <= CgsInput::KU_NUMBER_OF_PADS", CGS_ARTIST_FILE, 119);
                return lpPadInfo;
            }
        }

        *lpPlayerPort = CgsInput::KU_NUMBER_OF_PADS;
        CGS_ASSERT_AT(static_cast<u32>(miPlayer0ControllerPort) <= CgsInput::KU_NUMBER_OF_PADS,
            "miPlayer0ControllerPort <= CgsInput::KU_NUMBER_OF_PADS", CGS_ARTIST_FILE, 127);
        return 0;
    }

    // DWARF BrnGameModule.h:763: one control of the debug controller's snapshot from one input action.
    inline void BrnGameModule::MapActionToDebugControl(
        BrnDirector::Camera::Utils::DebugController::DebugControllerInfo& lrDebugController,
        BrnDirector::Camera::Utils::DebugController::EControl leControl,
        const CgsInput::InputIO::ActionInfo* lpActionInfo, EGameInputActions leAction)
    {
        lrDebugController.mafControlValue[leControl] = lpActionInfo[leAction].GetValue();
        lrDebugController.mabControlState[leControl] = lpActionInfo[leAction].IsDown();
        lrDebugController.mabControlJustPressed[leControl] = lpActionInfo[leAction].IsPressed();
        lrDebugController.mabControlJustReleased[leControl] = lpActionInfo[leAction].IsReleased();
    }

    // =========================================================================
    // MapActionInfoToDebugController  (X360 0x823AA580, DWARF GameBridgeControllerToX.cpp:260)
    // =========================================================================
    void BrnGameModule::MapActionInfoToDebugController(
        BrnDirector::Camera::Utils::DebugController::DebugControllerInfo& lrDebugController,
        const CgsInput::InputIO::ActionInfo* lpActionInfo)
    {
        using BrnDirector::Camera::Utils::DebugController;

        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_UP_DPAD, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_UP_PAD);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_DOWN_DPAD, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_DOWN_PAD);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_LEFT_DPAD, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_LEFT_PAD);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_RIGHT_DPAD, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_RIGHT_PAD);

        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_UP_BUTTON, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_UP_BUTTON);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_DOWN_BUTTON, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_DOWN_BUTTON);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_LEFT_BUTTON, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_LEFT_BUTTON);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_RIGHT_BUTTON, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_RIGHT_BUTTON);

        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_LOWER_TRIGGER_LEFT, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_LOWER_TRIGGER_LEFT);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_LOWER_TRIGGER_RIGHT, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_LOWER_TRIGGER_RIGHT);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_UPPER_TRIGGER_LEFT, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_UPPER_TRIGGER_LEFT);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_UPPER_TRIGGER_RIGHT, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_UPPER_TRIGGER_RIGHT);

        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_LEFT_STICK_UP, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_LEFT_STICK_UP);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_LEFT_STICK_DOWN, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_LEFT_STICK_DOWN);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_LEFT_STICK_LEFT, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_LEFT_STICK_LEFT);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_LEFT_STICK_RIGHT, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_LEFT_STICK_RIGHT);

        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_RIGHT_STICK_UP, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_RIGHT_STICK_UP);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_RIGHT_STICK_DOWN, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_RIGHT_STICK_DOWN);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_RIGHT_STICK_LEFT, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_RIGHT_STICK_LEFT);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_RIGHT_STICK_RIGHT, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_RIGHT_STICK_RIGHT);

        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_LEFT_STICK_BUTTON, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_LEFT_STICK_BUTTON);
        MapActionToDebugControl(lrDebugController, DebugController::E_CONTROL_RIGHT_STICK_BUTTON, lpActionInfo, E_GAMEINPUTACTIONS_DEBUG_RIGHT_STICK_BUTTON);
    }

    // DWARF GameBridgeControllerToX.cpp:85, a plain float: ARTIST 0x82CDC074 (.data).
    static f32 KF_MIN_LOOKBACK_TIME = 0.1f;

    // =========================================================================
    // BridgeControllerToDirector  (X360 0x823C0F70)
    // =========================================================================
    void BrnGameModule::BridgeControllerToDirector(
        BrnDirector::DirectorIO::InputBuffer* lpDirectorInputBuffer,
        const CgsInput::InputIO::OutputBuffer* lpInputModuleOutput)
    {
        s32 liPlayerPort = 0;
        const CgsInput::InputIO::PadOutputInformation* lpPad0Info;
        const CgsInput::InputIO::ActionInfo* lpAction0Info;
        const CgsInput::InputIO::AnalogueAxisInformation* lpAxis0Info;

        lpPad0Info = GetPadInfoForPlayer0(lpInputModuleOutput, &liPlayerPort);
        if (lpPad0Info != 0)
        {
            // ARTIST reads every status word once across the stores into this record: its scope opens after the pad lookup.
            BrnDirector::DirectorIO::ControllerInfo lInfo;

            lpAction0Info = lpPad0Info->GetActionInfo();
            lpAxis0Info = lpPad0Info->GetAxisInfo();

            const CgsInput::InputIO::PadOutputInformation* lpPad1Info;
            const CgsInput::InputIO::ActionInfo* lpAction1Info;
            const CgsInput::InputIO::AnalogueAxisInformation* lpAxis1Info;

            lpPad1Info = lpInputModuleOutput->GetPadInfo(miSecondaryControllerPort);
            lpAction1Info = lpPad1Info->GetActionInfo();
            lpAxis1Info = lpPad1Info->GetAxisInfo();

            lInfo.mbAnyInput = !lpPad0Info->mbDisconnected;
            lInfo.mbGameTalkRefreshRequest = lpAction0Info[E_GAMEINPUTACTIONS_RESET].IsPressed();
            lInfo.mbCycleCameras = lpAction0Info[E_GAMEINPUTACTIONS_CHANGEVIEW].IsPressed();
            lInfo.mbCameraButtonHeldDown = lpAction0Info[E_GAMEINPUTACTIONS_CHANGEVIEW].IsDown();
            lInfo.mbRequestSloMo = false;
            lInfo.mbTempBoosting = lpAction0Info[E_GAMEINPUTACTIONS_BOOST].IsDown();
            lInfo.mbTempBoredOfCamera = lpAction0Info[E_GAMEINPUTACTIONS_HANDBRAKE].IsPressed();
            lInfo.mbHandbrake = lpAction0Info[E_GAMEINPUTACTIONS_HANDBRAKE].GetValue() > 0.1f;

            // The look-back camera needs the button held for KF_MIN_LOOKBACK_TIME, without the reset button.
            if (lpAction0Info[E_GAMEINPUTACTIONS_LOOKBACK].IsDown() && !lpAction0Info[E_GAMEINPUTACTIONS_RESET].IsDown())
            {
                if (mfLookbackHoldTimer > 0.0f)
                {
                    const f32 lfWorldNoSlomoTimestep =
                        lpDirectorInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetBaseTimeStep();
                    mfLookbackHoldTimer -= lfWorldNoSlomoTimestep;
                }
            }
            else
            {
                mfLookbackHoldTimer = KF_MIN_LOOKBACK_TIME;
            }
            lInfo.mbLookback = mfLookbackHoldTimer <= 0.0f;

            lInfo.mbTakeScreenshot = lpAction1Info[E_GAMEINPUTACTIONS_SCREENSHOT].IsDown();

            lInfo.mCarModifier = Vector2(lpAxis0Info->GetValue(CgsInput::E_PADAXIS_0_X), lpAxis0Info->GetValue(CgsInput::E_PADAXIS_0_Y));
            lInfo.mCameraModifier = Vector2(lpAxis0Info->GetValue(CgsInput::E_PADAXIS_1_X), lpAxis0Info->GetValue(CgsInput::E_PADAXIS_1_Y));

            BrnDirector::Camera::Utils::DebugController::DebugControllerInfo lDebugControllerInfo;
            MapActionInfoToDebugController(lDebugControllerInfo, lpAction1Info);
            lDebugControllerInfo.mfLeftStickXAxis = lpAxis1Info->GetValue(CgsInput::E_PADAXIS_0_X);
            lDebugControllerInfo.mfLeftStickYAxis = lpAxis1Info->GetValue(CgsInput::E_PADAXIS_0_Y);
            lDebugControllerInfo.mfRightStickXAxis = lpAxis1Info->GetValue(CgsInput::E_PADAXIS_1_X);
            lDebugControllerInfo.mfRightStickYAxis = lpAxis1Info->GetValue(CgsInput::E_PADAXIS_1_Y);
            lInfo.mDebugController.SetControllerInfo(lDebugControllerInfo);

            lpDirectorInputBuffer->SetControllerInfo(&lInfo);
        }
    }

    // =========================================================================
    // BridgeControllerToWorld  (X360 0x823CD890)
    // =========================================================================
    void BrnGameModule::BridgeControllerToWorld(
        BrnWorldIO::UpdateInputBuffer* lpWorldInput,
        const CgsInput::InputIO::OutputBuffer* lpInputModuleOutput)
    {
        s32 liPortIndex = 0;
        const CgsInput::InputIO::PadOutputInformation* lpPadInfo;
        const CgsInput::InputIO::ActionInfo* lpActionInfo;
        const CgsInput::InputIO::AnalogueAxisInformation* lpAxisInfo;

        lpPadInfo = GetPadInfoForPlayer0(lpInputModuleOutput, &liPortIndex);
        if (lpPadInfo != 0)
        {
            // ARTIST reads every status word once across the stores into this record: its scope opens after the pad lookup.
            BrnWorld::PlayerVehicleControls lWorldInput;

            lpActionInfo = lpPadInfo->GetActionInfo();
            lpAxisInfo = lpPadInfo->GetAxisInfo();

            lWorldInput.mfAcceleration = lpActionInfo[E_GAMEINPUTACTIONS_ACCELERATE].GetValue();
            lWorldInput.mfBraking = lpActionInfo[E_GAMEINPUTACTIONS_BRAKE].GetValue();
            lWorldInput.mfHandBrake = lpActionInfo[E_GAMEINPUTACTIONS_HANDBRAKE].GetValue();
            lWorldInput.mbBoost = lpActionInfo[E_GAMEINPUTACTIONS_BOOST].IsDown();
            lWorldInput.mbBoostBounce = lpActionInfo[E_GAMEINPUTACTIONS_BOOST].IsPressed();
            lWorldInput.mbStart = lpActionInfo[E_GAMEINPUTACTIONS_START].IsPressed();
            lWorldInput.mbReset = lpActionInfo[E_GAMEINPUTACTIONS_RESET].IsDown();
            lWorldInput.mbToggle = lpActionInfo[E_GAMEINPUTACTIONS_POWERSWERVE_R].IsDown();
            lWorldInput.mbChangeView = lpActionInfo[E_GAMEINPUTACTIONS_CHANGEVIEW].IsPressed();
            lWorldInput.mbHorn = lpActionInfo[E_GAMEINPUTACTIONS_HORN].IsDown();

            lWorldInput.mbIsWheel = lpPadInfo->meControllerState == CgsInput::Device::E_WHEEL_DEVICE_TYPE;
            if (lWorldInput.mbIsWheel)
            {
                lWorldInput.mfSteering = lpAxisInfo->GetValue(CgsInput::E_WHEELAXIS_STEERING);
            }
            else
            {
                // The stick's steering curve: a power of its deflection with the sign put back. ARTIST reads the exponent, 1.0f, from its own
                // constant (0x82035228, no other reader); no build names it.
                static const f32 KF_STEERING_EXPONENT = 1.0f;
                lWorldInput.mfSteering = rw::math::vpu::Pow(rw::math::vpu::VecFloat(rw::math::fpu::Abs(lpAxisInfo->GetValue(CgsInput::E_PADAXIS_0_X))),
                                                            KF_STEERING_EXPONENT);
                if (lpAxisInfo->GetValue(CgsInput::E_PADAXIS_0_X) < 0.0f)
                {
                    lWorldInput.mfSteering *= -1.0f;
                }
            }

            lWorldInput.mfXAxis0 = lpAxisInfo->GetValue(CgsInput::E_PADAXIS_0_X);
            lWorldInput.mfYAxis0 = lpAxisInfo->GetValue(CgsInput::E_PADAXIS_0_Y);
            lWorldInput.mfXAxis1 = lpAxisInfo->GetValue(CgsInput::E_PADAXIS_1_X);
            lWorldInput.mfYAxis1 = lpAxisInfo->GetValue(CgsInput::E_PADAXIS_1_Y);
            lWorldInput.mfXSensor = 0.0f;
            lWorldInput.mfYSensor = 0.0f;
            lWorldInput.mfZSensor = 0.0f;
            lWorldInput.mfGSensor = 0.0f;
            lWorldInput.mfSpin = lpActionInfo[E_GAMEINPUTACTIONS_GUI_RSHOULDER].GetValue() - lpActionInfo[E_GAMEINPUTACTIONS_GUI_LSHOULDER].GetValue();

            // During the half second of the Showtime intro the bridge drives the car: full throttle and handbrake, the intro's steering.
            if (mGameStateModule.IsInShowtimeIntro())
            {
                lWorldInput.mfBraking = 0.0f;
                lWorldInput.mfAcceleration = 1.0f;
                lWorldInput.mfHandBrake = 1.0f;
                lWorldInput.mfSteering = mGameStateModule.GetShowtimeIntroSteering();
                lWorldInput.mfXAxis0 = 0.0f;
                lWorldInput.mfXAxis1 = 0.0f;
                lWorldInput.mfYAxis0 = 0.0f;
                lWorldInput.mfYAxis1 = 0.0f;
                lWorldInput.mfXSensor = 0.0f;
                lWorldInput.mfYSensor = 0.0f;
                lWorldInput.mfZSensor = 0.0f;
                lWorldInput.mfGSensor = 0.0f;
            }

            lpWorldInput->SetPlayerVehicleControls(&lWorldInput);

            // ARTIST 0x823CDBDC..0x823CDC50 (not in the PS3 build): option 2 pressed while the right shoulder is held resets the player's car
            // on the track and repairs it.
            if (lpActionInfo[E_GAMEINPUTACTIONS_GUI_OPTION2].IsPressed() && lpActionInfo[E_GAMEINPUTACTIONS_GUI_RSHOULDER].IsDown())
            {
                BrnGameState::GameStateModuleIO::ResetPlayerCarOnTrackAction lResetAction;
                lResetAction.mfSpeed = 0.0f;
                lpWorldInput->GetGameActionQueue()->AddGameAction(lResetAction);

                BrnGameState::GameStateModuleIO::BodyShopDriveThruAction lBodyShopAction;
                lBodyShopAction.mbDoPresentation = false;
                lBodyShopAction.mbEffective = true;
                lBodyShopAction.mCarEntityID = mGameStateModule.GetLastActiveRaceCarInterface()->GetPlayerRaceCarState()->mEntityId;
                lpWorldInput->GetGameActionQueue()->AddGameAction(lBodyShopAction);
            }

            const CgsInput::InputIO::PadOutputInformation* lpPad1Info;
            const CgsInput::InputIO::ActionInfo* lpAction1Info;
            BrnDirector::Camera::Utils::DebugController::DebugControllerInfo lDebugControllerInfo;

            lpPad1Info = lpInputModuleOutput->GetPadInfo(miSecondaryControllerPort);
            lpAction1Info = lpPad1Info->GetActionInfo();
            MapActionInfoToDebugController(lDebugControllerInfo, lpAction1Info);
            lpWorldInput->GetDebugController()->SetControllerInfo(lDebugControllerInfo);
        }
    }

    // =========================================================================
    // BridgeControllerToGameState  (X360 0x823CD738)
    // FLAG: ledger dest is GameSource/GameState/BrnGameStateModuleIO.h. Body co-located here with
    // its sibling bridges + the shared GetPadInfoForPlayer0 helper (it IS a BrnGameModule method).
    // =========================================================================
    // ARTIST 823CD738..823CD888; DecFIGS GameBridgeControllerToX.cpp:781.
    // Input/output locks belong to DoUpdate_GameStatePreWorld. Both result
    // queues are transported even when player zero has no available pad.
    void BrnGameModule::BridgeControllerToGameState(
        BrnGameState::GameStateModuleIO::PreWorldInputBuffer* lpGameStateInput,
        const CgsInput::InputIO::OutputBuffer* lpInputOutputBuffer,
        bool lbPlayingOnlineGame)
    {
        // DWARF GameBridgeControllerToX.cpp:783: liPortIndex is the first local; ARTIST stores its zero before
        // the first queue accessor call (0x823CD744 / 0x823CD75C).
        s32 liPortIndex = 0;
        const CgsInput::InputIO::OutputBuffer::BindResultQueue* const lpInputBindResultQueue =
            lpInputOutputBuffer->GetBindResultQueue();
        const CgsInput::InputIO::OutputBuffer::UnBindResultQueue* const lpInputUnbindResultQueue =
            lpInputOutputBuffer->GetUnbindResultQueue();
        BrnGameState::GameStateModuleIO::ControllerToGameStateInterface::BindResultQueue* const
            lpGameStateInputBindResultQueue =
                lpGameStateInput->GetControllerToGameStateInterface()->GetBindResultsQueue();
        BrnGameState::GameStateModuleIO::ControllerToGameStateInterface::UnBindResultQueue* const
            lpGameStateInputUnbindResultQueue =
                lpGameStateInput->GetControllerToGameStateInterface()->GetUnBindResultsQueue();
        CGS_ASSERT_AT(lpInputBindResultQueue != 0, "lpInputBindResultQueue", CGS_ARTIST_FILE, 797);
        CGS_ASSERT_AT(lpInputUnbindResultQueue != 0, "lpInputUnbindResultQueue", CGS_ARTIST_FILE, 798);
        CGS_ASSERT_AT(lpGameStateInputBindResultQueue != 0, "lpGameStateInputBindResultQueue", CGS_ARTIST_FILE, 799);
        CGS_ASSERT_AT(lpGameStateInputUnbindResultQueue != 0, "lpGameStateInputUnbindResultQueue", CGS_ARTIST_FILE, 800);
        lpGameStateInputBindResultQueue->Append(*lpInputBindResultQueue);
        lpGameStateInputUnbindResultQueue->Append(*lpInputUnbindResultQueue);

        const CgsInput::InputIO::PadOutputInformation* const lpPad =
            GetPadInfoForPlayer0(lpInputOutputBuffer, &liPortIndex);
        if (lpPad != 0)
        {
            // DWARF GameBridgeControllerToX.cpp:781 / BrnGameStateModuleIO.h:393: SetButtonPressed takes the
            // playing flag and the wheel flag (ARTIST 0x823CD84C..0x823CD870: `cntlzw` of controller type - 2).
            lpGameStateInput->SetButtonPressed(
                reinterpret_cast<const BrnGameState::GameStateModuleIO::ControllerActionSource*>(lpPad->maActionInfo),
                lbPlayingOnlineGame, lpPad->meControllerState == 2);
            lpGameStateInput->GetControllerToGameStateInterface()->SetActiveControllerPort(liPortIndex);
        }
    }

    // =========================================================================
    // BridgeControllerToGui  (X360 0x823E6B18, DWARF GameBridgeControllerToX.cpp:306)
    // The controller of player 0 as GUI events: its port, its sticks, its buttons and the pads that went away.
    // =========================================================================
    void BrnGameModule::BridgeControllerToGui(
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput,
        const CgsInput::InputIO::OutputBuffer* lpInputModuleOutput)
    {
        s32 liPortIndex = 0;
        const CgsInput::InputIO::PadOutputInformation* lpPadInfo;
        const CgsInput::InputIO::ActionInfo* lpActionInfo;
        const CgsInput::InputIO::AnalogueAxisInformation* lpAxisInformation;

        lpPadInfo = GetPadInfoForPlayer0(lpInputModuleOutput, &liPortIndex);
        if (lpPadInfo == NULL)
        {
            // Nobody owns a controller yet: a button on any pad answers the front end.
            if (miInputModuleState != 4)
            {
                bool lbButtonPressed = false;
                for (liPortIndex = 0; liPortIndex < 4; ++liPortIndex)
                {
                    const CgsInput::InputIO::PadOutputInformation* lpPadInfo = lpInputModuleOutput->GetPadInfo(liPortIndex);
                    if (!lpPadInfo->mbDisconnected)
                    {
                        const CgsInput::InputIO::ActionInfo* lpCurrentAction;
                        EGameInputActions leCurrentInputAction;
                        s32 liActionEventIndex;

                        lpActionInfo = lpPadInfo->GetActionInfo();
                        for (liActionEventIndex = 0; liActionEventIndex < KI_NUM_BASIC_CONTROLLER_EVENTS; ++liActionEventIndex)
                        {
                            leCurrentInputAction = KAE_BASIC_CONTROLLER_EVENTS[liActionEventIndex];
                            lpCurrentAction = &lpActionInfo[leCurrentInputAction];
                            CGS_ASSERT_AT(lpCurrentAction != NULL, "lpCurrentAction != NULL", CGS_ARTIST_FILE, 357);

                            if (lpCurrentAction->IsPressed() == true)
                            {
                                CgsGui::GuiEventControllerInputPressed lControllerEvent;
                                lControllerEvent.miButtonId = leCurrentInputAction;
                                lControllerEvent.miPadId = 0;
                                mGuiModule.AddGuiEvent(lControllerEvent, lpGuiInput);
                                lbButtonPressed = true;
                                break;
                            }
                        }
                    }
                    if (lbButtonPressed == true)
                    {
                        break;
                    }
                }
            }
            return;
        }

        CgsGui::GuiEventActiveUserIndex lActiveUserIndex;
        lActiveUserIndex.miActiveUserIndex = (lpPadInfo->meControllerState == 0) ? -1 : liPortIndex;
        mGuiModule.AddGuiEvent(lActiveUserIndex, lpGuiInput);

        lpActionInfo = lpPadInfo->GetActionInfo();

        if (mMainFlowStateMachine.IsInGameState())
        {
            if (lpActionInfo[E_GAMEINPUTACTIONS_GUI_OPTION2].IsPressed() && lpActionInfo[E_GAMEINPUTACTIONS_GUI_RSHOULDER].IsDown())
            {
                // One byte that ARTIST leaves unset: the event is its id.
                BrnGui::GuiEventToggleChangeCarMessage lToggleMsg;
                mGuiModule.AddGuiEvent(lToggleMsg, lpGuiInput);
            }
        }

        // While the game stands still in play, start and the shoulders are the only buttons the GUI hears of.
        if (!mTimerStatusInterface.GetSimTimerStatus()->IsRunning() && mMainFlowStateMachine.IsInGameState())
        {
            if (lpActionInfo[E_GAMEINPUTACTIONS_GUI_START].IsPressed())
            {
                CgsGui::GuiEventControllerInputPressed lControllerEvent;
                lControllerEvent.miButtonId = E_GAMEINPUTACTIONS_GUI_START;
                lControllerEvent.miPadId = 0;
                mGuiModule.AddGuiEvent(lControllerEvent, lpGuiInput);
                return;
            }
            else if (lpActionInfo[E_GAMEINPUTACTIONS_GUI_START].IsDown())
            {
                return;
            }

            if (lpActionInfo[E_GAMEINPUTACTIONS_GUI_RSHOULDER].IsPressed())
            {
                if (!lpActionInfo[E_GAMEINPUTACTIONS_GUI_LSHOULDER].IsDown())
                {
                    CgsGui::GuiEventControllerInputPressed lControllerEvent;
                    lControllerEvent.miButtonId = E_GAMEINPUTACTIONS_GUI_RSHOULDER;
                    lControllerEvent.miPadId = 0;
                    mGuiModule.AddGuiEvent(lControllerEvent, lpGuiInput);
                }
                return;
            }
            else if (lpActionInfo[E_GAMEINPUTACTIONS_GUI_RSHOULDER].IsDown())
            {
                return;
            }

            if (lpActionInfo[E_GAMEINPUTACTIONS_GUI_LSHOULDER].IsPressed())
            {
                CgsGui::GuiEventControllerInputPressed lControllerEvent;
                lControllerEvent.miButtonId = E_GAMEINPUTACTIONS_GUI_LSHOULDER;
                lControllerEvent.miPadId = 0;
                mGuiModule.AddGuiEvent(lControllerEvent, lpGuiInput);
                return;
            }
            else if (lpActionInfo[E_GAMEINPUTACTIONS_GUI_LSHOULDER].IsDown())
            {
                return;
            }
        }

        f32 lfXAxis;
        f32 lfYAxis;
        CgsGui::GuiEventControllerAxis lAxisInfoEvent;

        lpAxisInformation = lpPadInfo->GetAxisInfo();
        if (lpPadInfo->meControllerState == 2)
        {
            lfXAxis = lpAxisInformation->GetValue(CgsInput::E_WHEELAXIS_STEERING);
            lfYAxis = lpAxisInformation->GetValue(CgsInput::E_WHEELAXIS_PEDALS);
            lAxisInfoEvent.miAxis = 2;
            lAxisInfoEvent.mfXAxis = lfXAxis;
            lAxisInfoEvent.mfYAxis = lfYAxis;
            mGuiModule.AddGuiEvent(lAxisInfoEvent, lpGuiInput);
        }
        else
        {
            lfXAxis = lpAxisInformation->GetValue(CgsInput::E_PADAXIS_0_X);
            lfYAxis = lpAxisInformation->GetValue(CgsInput::E_PADAXIS_0_Y);
            lAxisInfoEvent.miAxis = 0;
            lAxisInfoEvent.mfXAxis = lfXAxis;
            lAxisInfoEvent.mfYAxis = lfYAxis;
            mGuiModule.AddGuiEvent(lAxisInfoEvent, lpGuiInput);

            lfXAxis = lpAxisInformation->GetValue(CgsInput::E_PADAXIS_1_X);
            lfYAxis = lpAxisInformation->GetValue(CgsInput::E_PADAXIS_1_Y);
            lAxisInfoEvent.miAxis = 1;
            lAxisInfoEvent.mfXAxis = lfXAxis;
            lAxisInfoEvent.mfYAxis = lfYAxis;
            mGuiModule.AddGuiEvent(lAxisInfoEvent, lpGuiInput);
        }

        EGameInputActions leCurrentInputAction;
        s32 liActionEventIndex;
        const CgsInput::InputIO::ActionInfo* lpCurrentAction;

        // Of the four face buttons only the first active one of the frame goes through.
        bool lbHasHandledOptionButtonPress = false;
        for (liActionEventIndex = 0; liActionEventIndex < KI_NUM_BASIC_CONTROLLER_EVENTS; ++liActionEventIndex)
        {
            bool lbIsActive = false;
            leCurrentInputAction = KAE_BASIC_CONTROLLER_EVENTS[liActionEventIndex];
            lpCurrentAction = &lpActionInfo[leCurrentInputAction];
            CGS_ASSERT_AT(lpCurrentAction != NULL, "lpCurrentAction != NULL", CGS_ARTIST_FILE, 571);

            if (lbHasHandledOptionButtonPress
                && (leCurrentInputAction == E_GAMEINPUTACTIONS_GUI_OPTION0
                    || leCurrentInputAction == E_GAMEINPUTACTIONS_GUI_OPTION1
                    || leCurrentInputAction == E_GAMEINPUTACTIONS_GUI_SELECT
                    || leCurrentInputAction == E_GAMEINPUTACTIONS_GUI_CANCEL))
            {
                continue;
            }

            if (lpCurrentAction->IsDown())
            {
                CgsGui::GuiEventControllerInputDown lControllerEvent;
                lControllerEvent.miButtonId = leCurrentInputAction;
                lControllerEvent.miPadId = 0;
                mGuiModule.AddGuiEvent(lControllerEvent, lpGuiInput);
                lbIsActive = true;
            }

            if (lpCurrentAction->IsPressed())
            {
                CgsGui::GuiEventControllerInputPressed lControllerEvent;
                lControllerEvent.miButtonId = leCurrentInputAction;
                lControllerEvent.miPadId = 0;
                mGuiModule.AddGuiEvent(lControllerEvent, lpGuiInput);
                lbIsActive = true;
            }
            else if (lpCurrentAction->IsReleased())
            {
                CgsGui::GuiEventControllerInputReleased lControllerEvent;
                lControllerEvent.miButtonId = leCurrentInputAction;
                lControllerEvent.miPadId = 0;
                mGuiModule.AddGuiEvent(lControllerEvent, lpGuiInput);
                lbIsActive = true;
            }

            if (lbIsActive
                && (leCurrentInputAction == E_GAMEINPUTACTIONS_GUI_OPTION0
                    || leCurrentInputAction == E_GAMEINPUTACTIONS_GUI_OPTION1
                    || leCurrentInputAction == E_GAMEINPUTACTIONS_GUI_SELECT
                    || leCurrentInputAction == E_GAMEINPUTACTIONS_GUI_CANCEL))
            {
                lbHasHandledOptionButtonPress = true;
            }
        }

        const f32 lfCurrentTime = mTimerStatusInterface.GetGameTimerStatus()->GetTime().GetFloatVal();
        for (liActionEventIndex = 0; liActionEventIndex < KI_NUM_COMPLEX_CONTROLLER_EVENTS; ++liActionEventIndex)
        {
            leCurrentInputAction = KAE_COMPLEX_CONTROLLER_EVENTS[liActionEventIndex];
            lpCurrentAction = &lpActionInfo[leCurrentInputAction];
            CGS_ASSERT_AT(lpCurrentAction != NULL, "lpCurrentAction != NULL", CGS_ARTIST_FILE, 640);

            if (lpCurrentAction->IsDown())
            {
                CgsGui::GuiEventControllerInputDown lControllerEvent;
                lControllerEvent.miButtonId = leCurrentInputAction;
                lControllerEvent.miPadId = 0;
                mGuiModule.AddGuiEvent(lControllerEvent, lpGuiInput);
            }

            if (lpCurrentAction->IsPressed())
            {
                CgsGui::GuiEventControllerInputPressed lControllerEvent;
                lControllerEvent.miButtonId = leCurrentInputAction;
                lControllerEvent.miPadId = 0;
                mGuiModule.AddGuiEvent(lControllerEvent, lpGuiInput);
                lafComplexControllerEventTimes[liActionEventIndex] = lfCurrentTime + KF_INITIAL_COMPLEX_BUTTON_WAIT;
            }
            else if (lpCurrentAction->IsReleased())
            {
                CgsGui::GuiEventControllerInputReleased lControllerEvent;
                lControllerEvent.miButtonId = leCurrentInputAction;
                lControllerEvent.miPadId = 0;
                mGuiModule.AddGuiEvent(lControllerEvent, lpGuiInput);
                lafComplexControllerEventTimes[liActionEventIndex] = 0.0f;
            }

            if (lpCurrentAction->IsDown())
            {
                if (lfCurrentTime >= lafComplexControllerEventTimes[liActionEventIndex])
                {
                    lafComplexControllerEventTimes[liActionEventIndex] += KF_SUBSIQUENT_COMPLEX_BUTTON_WAIT;
                    CgsGui::GuiEventControllerInputPressed lControllerEvent;
                    lControllerEvent.miButtonId = leCurrentInputAction;
                    lControllerEvent.miPadId = 0;
                    mGuiModule.AddGuiEvent(lControllerEvent, lpGuiInput);
                }
            }
        }

        const CgsInput::InputIO::OutputBuffer::PadDisconnectedQueue* lpDisconnectQueue = lpInputModuleOutput->GetPadDisconnectedQueue();
        s32 liIndex;
        for (liIndex = 0; liIndex < lpDisconnectQueue->GetLength(); ++liIndex)
        {
            const CgsInput::InputIO::BaseInputEvent& lPadDisconnectedEvent = lpDisconnectQueue->GetEvent(liIndex);
            CgsGui::GuiControllerDisconnected lGuiControllerDisconnectedEvent;
            lGuiControllerDisconnectedEvent.miPlayer = lPadDisconnectedEvent.miPlayer;
            lGuiControllerDisconnectedEvent.miPort = lPadDisconnectedEvent.miPort;
            mGuiModule.AddGuiEvent(lGuiControllerDisconnectedEvent, lpGuiInput);
        }

        // Left trigger held and the right stick clicked: the next language, at most one change a second.
        static f32 sfLastSendTime = 0.0f;             // 0x82FAEB94
        static s32 siCurrentLanguage = 0;             // 0x82FAEB98
        static bool sbSendLanguageEvent = false;      // 0x82FAEB9C
        const CgsLanguage::ELanguage laLanguageArray[] =
        {
            static_cast<CgsLanguage::ELanguage>(7), static_cast<CgsLanguage::ELanguage>(10), static_cast<CgsLanguage::ELanguage>(11),
            static_cast<CgsLanguage::ELanguage>(15), static_cast<CgsLanguage::ELanguage>(22)
        };

        if (lpActionInfo[E_GAMEINPUTACTIONS_GUI_LTRIGGER].IsDown() && lpActionInfo[E_GAMEINPUTACTIONS_GUI_RTHUMB].IsPressed())
        {
            const s32 liNumberOfLanguages = sizeof(laLanguageArray) / sizeof(laLanguageArray[0]);
            siCurrentLanguage++;
            siCurrentLanguage %= liNumberOfLanguages;
            sbSendLanguageEvent = true;
        }

        if (sbSendLanguageEvent == true && lfCurrentTime > sfLastSendTime + 1.0f)
        {
            CgsGui::GuiEventSetLanguage lSetLanguageEvent;
            lSetLanguageEvent.meLanguage = laLanguageArray[siCurrentLanguage];
            mGuiModule.AddGuiEvent(lSetLanguageEvent, lpGuiInput);
            sfLastSendTime = lfCurrentTime;
            sbSendLanguageEvent = false;
        }
    }
}

#undef CGS_ARTIST_FILE
