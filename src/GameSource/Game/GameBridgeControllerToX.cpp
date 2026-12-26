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
    // ---- global action-index tables (X360 unk_820352F0 / dword_82035330 rodata) -------------
    // The bridges iterate a list of pad-action ids: for each id k, the action slot is
    // padRecord.maActionInfo[k]. Values extracted from the X360 rodata (2026-07-10): the scan
    // table is the 16 dwords at 0x820352F0 (the ToGui loop runs from the table base to the
    // menu-axis table's address -- pointer-bounded, so 16 entries), and the menu-axis
    // auto-repeat table is the 8 dwords at 0x82035330 (ids 37..44; BootLegal's menu-next 41 /
    // menu-prev 42 ride this repeat pass).
    static const s32 gaiGuiActionIndexTable[] = {
        49, 46, 50, 51, 52, 53, 54, 55, 56, 57, 45, 47, 48, 21, 59, 58
    };
    static const s32 giNumGuiActionIndices =
        static_cast<s32>(sizeof(gaiGuiActionIndexTable) / sizeof(gaiGuiActionIndexTable[0]));

    // The 8 menu-axis action ids the ToGui language/menu repeat loop scans (X360 dword_82035330).
    static const s32 gaiGuiMenuAxisActionTable[8] = { 37, 38, 39, 40, 41, 42, 43, 44 };

    // ---- the individual action slots BridgeControllerToGui reads directly ---------------------
    // MEASURED, not derived. The X360 keeps r24 = padRecord + 0x18 == &maActionInfo[0] for the whole
    // function (0x823E6C80 `addi r24, r31, 0x18`), so every `lwz r11, <disp>(r24)` is
    // maActionInfo[(disp - 4) / 8].muStatus. Decoded:
    //     0x16C(r24) -> maActionInfo[45].muStatus   (45 = GUI_START)
    //     0x1B4(r24) -> maActionInfo[54].muStatus   (54 = GUI_LSHOULDER)
    //     0x1BC(r24) -> maActionInfo[55].muStatus   (55 = GUI_RSHOULDER)
    //     0x1AC(r24) -> maActionInfo[53].muStatus   (53 = GUI_OPTION2)
    //     0x1C4(r24) -> maActionInfo[56].muStatus   (56 = GUI_LTRIGGER)
    //     0x184(r24) -> maActionInfo[48].muStatus   (48 = GUI_RTHUMB)
    // ⚠️ These replace the old `(0x16C - 0x18 + 0x18) / 8` style expressions in this file, which
    // were arithmetically `disp / 8` -- a no-op dressed as an offset derivation. They landed on the
    // right ids only because integer division happened to truncate to them; they are NOT the
    // console's addressing and must never be copied into a new read.
    // Names per EGameInputActions (DecFIGS GameSource/Input/GameInputActions.h).
    static const s32 KI_GUI_ACTION_START      = 45;  // GUI_START
    static const s32 KI_GUI_ACTION_RTHUMB     = 48;  // GUI_RTHUMB   (language-cycle trigger)
    static const s32 KI_GUI_ACTION_OPTION2    = 53;  // GUI_OPTION2  (change-car combo trigger)
    static const s32 KI_GUI_ACTION_LSHOULDER  = 54;  // GUI_LSHOULDER
    static const s32 KI_GUI_ACTION_RSHOULDER  = 55;  // GUI_RSHOULDER (change-car combo modifier)
    static const s32 KI_GUI_ACTION_LTRIGGER   = 56;  // GUI_LTRIGGER  (language-cycle modifier)

    // ToGui language-cycle persistent state (X360 file-scope globals byte_82FAEB9C / dword_82FAEB98 /
    // flt_82FAEB94 / flt_82FAE490[8]). FLAG: file-scope here, promoted to their real home when the
    // GUI module is reconstructed.
    static u8  sbLanguageCyclePending  = 0;     // byte_82FAEB9C
    static s32 siLanguageCycleIndex    = 0;     // dword_82FAEB98
    static f32 sfLanguageCycleLastTime = 0.0f;  // flt_82FAEB94
    static f32 safMenuRepeatNextTime[8] = {0};  // flt_82FAE490[8]

    // The four language ids the cycle steps through (X360 v49 = 0x7,0xA,0xB,0xF,0x16 packed block).
    static const s32 gaiLanguageCycleIds[5] = { 7, 10, 11, 15, 22 };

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
    // BridgeControllerToGui  (X360 0x823E6B18)
    // The GUI sink is the real CgsGui::GuiModule::AddGuiEvent<T> (the X360 calls it on the
    // module embedded at BrnGameModule+7252512; the body never reads `this`, so it is
    // callable without the embed until that object is constructed on PC).
    // =========================================================================
    void BrnGameModule::BridgeControllerToGui(
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInputBuffer,
        const CgsInput::InputIO::OutputBuffer* lpInputOutputBuffer)
    {
        s32 liActiveUserIndex = 0;
        const CgsInput::InputIO::PadOutputInformation* lpPad =
            GetPadInfoForPlayer0(lpInputOutputBuffer, &liActiveUserIndex);

        if (!lpPad)
        {
            // No player-0 controller: if the input module is ready, scan all pads for a menu-accept
            // press so an unassigned pad can still drive the front-end (X360 GetPadInfo loop).
            if (miInputModuleState == 4)
                return;

            bool lbAccepted = false;
            for (s32 liPort = 0; liPort < 4 && !lbAccepted; ++liPort)
            {
                const CgsInput::InputIO::PadOutputInformation* lpScanPad =
                    lpInputOutputBuffer->GetPadInfo(liPort);
                if (lpScanPad->mbDisconnected != 0)
                    continue;

                for (s32 i = 0; i < giNumGuiActionIndices; ++i)
                {
                    s32 liActionId = gaiGuiActionIndexTable[i];
                    const CgsInput::InputIO::ActionInfo* lpAction = &lpScanPad->maActionInfo[liActionId];
                    CGS_ASSERT(lpAction != 0, "lpCurrentAction != NULL");
                    if (((lpAction->muStatus >> 1) & 1) == 1)
                    {
                        CgsGui::GuiEventControllerInputPressed lEvent;
                        lEvent.miPadId = 0;
                        lEvent.miButtonId = liActionId;
                        mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
                        lbAccepted = true;
                        break;
                    }
                }
            }
            return;
        }

        const CgsInput::InputIO::ActionInfo* lpActions = lpPad->maActionInfo;

        // Active-user-index event (-1 unless the pad is in the connected state).
        {
            CgsGui::GuiEventActiveUserIndex lEvent;
            lEvent.miActiveUserIndex = (lpPad->meControllerState != 0) ? liActiveUserIndex : -1;
            mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
        }

        // Toggle-change-car message: 53 GUI_OPTION2 *pressed* while 55 GUI_RSHOULDER is *held*
        // (X360 0x823E6C94 `lwz r11,0x1AC(r24)` + extrwi 1,30 -> bit1, then 0x823E6CA4
        // `lwz r11,0x1BC(r24)` + clrlwi 31 -> bit0).
        if (mMainFlowStateMachine.IsInGameState() &&
            ((lpActions[KI_GUI_ACTION_OPTION2].muStatus >> 1) & 1) != 0 &&
            (lpActions[KI_GUI_ACTION_RSHOULDER].muStatus & 1) != 0)
        {
            // The canonical record (BrnGuiDemangledEventTypes.h:277) is the X360-attested
            // id 540 / SIZE 1 shape; the local 12-byte fork this file used to carry is
            // retired (see the note in GameBridgeControllerToX.h). The one payload byte is
            // a marker whose value is not attested, so it is stamped rather than left
            // uninitialised -- the record must not carry stack garbage into the queue.
            BrnGui::GuiEventToggleChangeCarMessage lEvent;
            lEvent.maData[0] = 0;
            mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
        }

        // ---- Front-end menu-accept early-out: THREE arms, in this order --------------------------
        // (skipped while menu-accept is suppressed). Restored 2026-08-29 store-for-store from
        // 0x823E6CE4..0x823E6DC8; the tree previously carried only the 45 arm, which silently
        // dropped the "55 fires only while 54 is NOT held" guard -- the partner of the crash-mode
        // both-bumpers gesture.
        //
        //   0x823E6CE4  lwz 0x16C(r24)  -> 45 ; bit1 -> emit 45, return ; bit0 -> return
        //   0x823E6D2C  lwz 0x1BC(r24)  -> 55 ; bit1 -> if (!(54 bit0)) emit 55 ; return
        //                                     ; bit0 -> return
        //   0x823E6D84  lwz 0x1B4(r24)  -> 54 ; bit1 -> emit 54, return ; bit0 -> return
        //
        // Every one of those exits is a real `b __restgprlr_18` (LABEL_14 / loc_823E7200): once any
        // of 45/55/54 is down or pressed, NOTHING else in this bridge runs this frame -- no axis
        // events, no scan-table pass, no auto-repeat, no language cycle. Reproduced as `return`.
        if (!mTimerStatusInterface.GetSimTimerStatus()->IsRunning() && mMainFlowStateMachine.IsInGameState())
        {
            const u32 luStatus45 = lpActions[KI_GUI_ACTION_START].muStatus;      // +0x16C(r24)
            if (((luStatus45 >> 1) & 1) != 0)
            {
                CgsGui::GuiEventControllerInputPressed lEvent;
                lEvent.miPadId = 0;
                lEvent.miButtonId = KI_GUI_ACTION_START;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
                return;
            }
            if ((luStatus45 & 1) != 0)
                return;

            const u32 luStatus55 = lpActions[KI_GUI_ACTION_RSHOULDER].muStatus;  // +0x1BC(r24)
            if (((luStatus55 >> 1) & 1) != 0)
            {
                // 0x823E6D3C: the 55 press is swallowed outright while 54 is held -- the console
                // does NOT fall through to the 54 arm here, it returns either way.
                if ((lpActions[KI_GUI_ACTION_LSHOULDER].muStatus & 1) == 0)
                {
                    CgsGui::GuiEventControllerInputPressed lEvent;
                    lEvent.miPadId = 0;
                    lEvent.miButtonId = KI_GUI_ACTION_RSHOULDER;
                    mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
                }
                return;
            }
            if ((luStatus55 & 1) != 0)
                return;

            const u32 luStatus54 = lpActions[KI_GUI_ACTION_LSHOULDER].muStatus;  // +0x1B4(r24)
            if (((luStatus54 >> 1) & 1) != 0)
            {
                CgsGui::GuiEventControllerInputPressed lEvent;
                lEvent.miPadId = 0;
                lEvent.miButtonId = KI_GUI_ACTION_LSHOULDER;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
                return;
            }
            if ((luStatus54 & 1) != 0)
                return;
        }

        // Axis events: emit the right-stick axis (and, when not in the controller-state==2 path, the
        // left-stick axis first).
        if (lpPad->meControllerState == 2)
        {
            CgsGui::GuiEventControllerAxis lEvent;
            lEvent.miAxis = 2;
            lEvent.mfXAxis = lpPad->GetAxisInfo()->GetValue(CgsInput::E_WHEELAXIS_STEERING);
            lEvent.mfYAxis = lpPad->GetAxisInfo()->GetValue(CgsInput::E_WHEELAXIS_PEDALS);
            mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
        }
        else
        {
            CgsGui::GuiEventControllerAxis lAxis0;
            lAxis0.miAxis = 0;
            lAxis0.mfXAxis = lpPad->GetAxisInfo()->GetValue(CgsInput::E_PADAXIS_0_X);
            lAxis0.mfYAxis = lpPad->GetAxisInfo()->GetValue(CgsInput::E_PADAXIS_0_Y);
            mGuiModule.AddGuiEvent(lAxis0, lpGuiInputBuffer);

            CgsGui::GuiEventControllerAxis lAxis1;
            lAxis1.miAxis = 1;
            lAxis1.mfXAxis = lpPad->GetAxisInfo()->GetValue(CgsInput::E_PADAXIS_1_X);
            lAxis1.mfYAxis = lpPad->GetAxisInfo()->GetValue(CgsInput::E_PADAXIS_1_Y);
            mGuiModule.AddGuiEvent(lAxis1, lpGuiInputBuffer);
        }

        // Per-action down / pressed / released events over the action-index table.
        bool lbSuppressMenuAxis = false;
        for (s32 i = 0; i < giNumGuiActionIndices; ++i)
        {
            s32 liActionId = gaiGuiActionIndexTable[i];
            const CgsInput::InputIO::ActionInfo* lpAction = &lpActions[liActionId];
            CGS_ASSERT(lpAction != 0, "lpCurrentAction != NULL");

            bool lbIsMenuAxisId = (liActionId == 49 || liActionId == 50 ||
                                   liActionId == 51 || liActionId == 52);
            if (lbSuppressMenuAxis && lbIsMenuAxisId)
                continue;

            bool lbWasDown = false;
            if ((lpAction->muStatus & 1) != 0)
            {
                CgsGui::GuiEventControllerInputDown lEvent; lEvent.miPadId = 0; lEvent.miButtonId = liActionId;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
                lbWasDown = true;
            }
            if (((lpAction->muStatus >> 1) & 1) != 0)
            {
                CgsGui::GuiEventControllerInputPressed lEvent; lEvent.miPadId = 0; lEvent.miButtonId = liActionId;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
                lbWasDown = true;
            }
            else if (((lpAction->muStatus >> 2) & 1) != 0)
            {
                CgsGui::GuiEventControllerInputReleased lEvent; lEvent.miPadId = 0; lEvent.miButtonId = liActionId;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
                lbWasDown = true;
            }
            if (lbWasDown && lbIsMenuAxisId)
                lbSuppressMenuAxis = true;
        }

        // ARTIST823E6E30 uses the published game timer's Time at9A0B1C/20.
        // Seconds are widened as u32 and the fractional f32 is widened separately.
        const CgsSystem::Time lGameTime = mTimerStatusInterface.GetGameTimerStatus()->GetTime();
        const f64 lfNow = static_cast<f64>(static_cast<u32>(lGameTime.GetSeconds())) +
                          static_cast<f64>(lGameTime.GetFraction());
        for (s32 i = 0; i < 8; ++i)
        {
            s32 liActionId = gaiGuiMenuAxisActionTable[i];
            const CgsInput::InputIO::ActionInfo* lpAction = &lpActions[liActionId];
            CGS_ASSERT(lpAction != 0, "lpCurrentAction != NULL");

            if ((lpAction->muStatus & 1) != 0)
            {
                CgsGui::GuiEventControllerInputDown lEvent; lEvent.miPadId = 0; lEvent.miButtonId = liActionId;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
            }
            if (((lpAction->muStatus >> 1) & 1) != 0)
            {
                CgsGui::GuiEventControllerInputPressed lEvent; lEvent.miPadId = 0; lEvent.miButtonId = liActionId;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
                safMenuRepeatNextTime[i] = static_cast<f32>(lfNow + 0.80000001);
            }
            else if (((lpAction->muStatus >> 2) & 1) != 0)
            {
                CgsGui::GuiEventControllerInputReleased lEvent; lEvent.miPadId = 0; lEvent.miButtonId = liActionId;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
                safMenuRepeatNextTime[i] = 0.0f;
            }
            if ((lpAction->muStatus & 1) != 0 && lfNow >= safMenuRepeatNextTime[i])
            {
                safMenuRepeatNextTime[i] += 0.1f;
                CgsGui::GuiEventControllerInputPressed lEvent; lEvent.miPadId = 0; lEvent.miButtonId = liActionId;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
            }
        }

        // Controller-disconnected events: drain the input buffer's pad-disconnected queue.
        // Payload order per the X360 store pair (HIDWORD=miPlayer first, LODWORD=miPort second):
        // {miPlayer, miPort} -- matching GuiControllerDisconnected's DWARF member order.
        const CgsInput::InputIO::OutputBuffer::PadDisconnectedQueue* lpDisc =
            lpInputOutputBuffer->GetPadDisconnectedQueue();
        for (s32 i = 0; i < lpDisc->GetLength(); ++i)
        {
            const CgsInput::InputIO::BaseInputEvent& lrEvent = lpDisc->GetEvent(i);
            CgsGui::GuiControllerDisconnected lEvent;
            lEvent.miPlayer = lrEvent.miPlayer;
            lEvent.miPort   = lrEvent.miPort;
            mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
        }

        // Language cycle: when the change-language combo is held and the debounce has elapsed, emit a
        // GuiEventSetLanguage stepping through the language list.
        // ⚠️ SLOTS RE-DERIVED 2026-08-29 from the asm, not from the old fake arithmetic:
        //   0x823E711C  lwz r11, 0x1C4(r24) ; clrlwi 31  -> maActionInfo[56].muStatus bit0 (HELD)
        //   0x823E7158  lwz r11, 0x184(r24) ; extrwi 1,30 -> maActionInfo[48].muStatus bit1 (PRESSED)
        // i.e. the combo is 56 GUI_LTRIGGER held + 48 GUI_RTHUMB pressed -- NOT 45, as a reading of
        // the old `(0x184 - 0x18 + 0x18) / 8` expression against the pad base would suggest. The old
        // expressions truncated to 56 and 48 anyway, so this is a fidelity/readability repair, not a
        // behaviour change. ⓘ It also means the new 56 map-zoom binding cannot double-fire the
        // language cycle on its own: 48 (pad RTHUMB) must be pressed in the same frame.
        bool lbComboHeld = (lpActions[KI_GUI_ACTION_LTRIGGER].muStatus & 1) != 0;
        u8  lbPending;
        s32 liIndex;
        if (lbComboHeld && ((lpActions[KI_GUI_ACTION_RTHUMB].muStatus >> 1) & 1) != 0)
        {
            sbLanguageCyclePending = 1;
            siLanguageCycleIndex = (siLanguageCycleIndex + 1) % 5;
            liIndex = siLanguageCycleIndex;
            lbPending = 1;
        }
        else
        {
            liIndex = siLanguageCycleIndex;
            lbPending = sbLanguageCyclePending;
        }
        if (lbPending == 1 && lfNow > (static_cast<f64>(sfLanguageCycleLastTime) + 1.0))
        {
            CgsGui::GuiEventSetLanguage lEvent;
            lEvent.meLanguage = static_cast<CgsLanguage::ELanguage>(gaiLanguageCycleIds[liIndex]);
            mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
            sfLanguageCycleLastTime = static_cast<f32>(lfNow);
            sbLanguageCyclePending = 0;
        }
    }
}

#undef CGS_ARTIST_FILE
