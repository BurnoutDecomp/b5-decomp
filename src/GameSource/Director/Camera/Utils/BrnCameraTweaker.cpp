// BrnDirector::Camera::Utils::Tweaker -- live camera-parameter debug tweaker.
// Semantic-parity reconstruction (not byte-matching).
//
// Bodied here: Construct, both AddMapping overloads, AddJustPressedMapping, GetAxisValue,
// Update and Render, plus the two static name tables Render prints through.
//
// Declaration-only (no recovered body, no caller in the tree): AddJustReleasedMapping.
// Update already drives the just-released bindings, so the feature is complete the day a
// caller and a body for that one binder land.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/Utils/BrnCameraTweaker.cpp"
#include "GameSource/Director/Camera/Utils/BrnCameraTweaker.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include "GameSource/Director/DirectorModule/BrnDirectorModuleDebugPrinter.h" // DebugPrinter
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                       // CgsCore::SPrintf
#include "GameShared/GameClasses/Development/AssertSystem/CgsAssertManager.h" // CGS_ASSERT

namespace BrnDirector
{
    namespace Camera
    {
        namespace Utils
        {
            // The axis captions (DWARF BrnCameraTweaker.h:77..:85) are writable pointers in ARTIST's .data (0x82CDA5E4 and
            // 0x82CDA668..0x82CDA684), so the table that lists them is filled at start-up: CRT slot 0x82CD0150,
            // initializer 0x82C48F68, into 0x82FAACE8, which Render reads.
            const char* Tweaker::KAC_AXIS_LEFT_STICK_X = "Left Stick Left/Right";
            const char* Tweaker::KAC_AXIS_LEFT_STICK_Y = "Left Stick Up/Down";
            const char* Tweaker::KAC_AXIS_RIGHT_STICK_X = "Right Stick Left/Right";
            const char* Tweaker::KAC_AXIS_RIGHT_STICK_Y = "Right Stick Up/Down";
            const char* Tweaker::KAC_AXIS_DPAD_Y = "DPad Up/Down";
            const char* Tweaker::KAC_AXIS_DPAD_X = "DPad Left/Right";
            const char* Tweaker::KAC_AXIS_LOWER_TRIGGERS = "Lower Triggers";
            const char* Tweaker::KAC_AXIS_UPPER_TRIGGERS = "Upper Triggers";
            const char* Tweaker::KAC_AXIS_BUTTONS_LEFT_RIGHT = "Square/Circle or X/B";

            const char* Tweaker::KAAC_AXIS_NAMES[E_AXIS_COUNT] =
            {
                KAC_AXIS_LEFT_STICK_X,
                KAC_AXIS_LEFT_STICK_Y,
                KAC_AXIS_RIGHT_STICK_X,
                KAC_AXIS_RIGHT_STICK_Y,
                KAC_AXIS_DPAD_Y,
                KAC_AXIS_DPAD_X,
                KAC_AXIS_LOWER_TRIGGERS,
                KAC_AXIS_UPPER_TRIGGERS,
                KAC_AXIS_BUTTONS_LEFT_RIGHT,
            };

            // Reset the tweaker to an empty, "instructions-shown" state. Walks the mbUsed
            // flag of every binding and clears it, then clears mbHideInstructions. Nothing
            // else is touched -- AddMapping fully overwrites a slot when it is (re)used.
            void Tweaker::Construct()
            {
                u32 luMap;       // DWARF BrnCameraTweaker.cpp:68
                u32 luAxis;      // :69
                u32 luControl;   // :70

                // ARTIST clears this first (0x821F8598), ahead of the mapping loops.
                mbHideInstructions = false;

                for (luMap = 0; luMap < E_MAP_COUNT; ++luMap)
                {
                    for (luAxis = 0; luAxis < E_AXIS_COUNT; ++luAxis)
                    {
                        maAxisMapping[luMap][luAxis].mbUsed = false;
                    }

                    for (luControl = 0; luControl < DebugController::E_CONTROL_COUNT; ++luControl)
                    {
                        mJustPressedMapping[luMap][luControl].mbUsed  = false;
                        mJustReleasedMapping[luMap][luControl].mbUsed = false;
                    }
                }
            }

            // Bind a tunable float to an axis with a CONSTANT scale. Fills the [map][axis]
            // slot: the live-scale source is cleared (the constant wins), the name, the
            // tracked float and the constant scale are stored, and mbUsed is set.
            void Tweaker::AddMapping(const char* lpcName, f32* lpfVariableToTweak, f32 lfScale,
                                     EAxis leAxisToMapTo, EMap leMap)
            {
                CGS_ASSERT_AT(lpcName != 0, "lpcName != NULL", CGS_ARTIST_FILE, 145);
                CGS_ASSERT_AT(lpfVariableToTweak != 0, "lpfVariableToTweak != NULL", CGS_ARTIST_FILE, 146);
                CGS_ASSERT_AT(leAxisToMapTo < E_AXIS_COUNT, "leAxisToMapTo < E_AXIS_COUNT", CGS_ARTIST_FILE, 147);
                CGS_ASSERT_AT(leMap < E_MAP_COUNT, "leMap < E_MAP_COUNT", CGS_ARTIST_FILE, 148);

                maAxisMapping[leMap][leAxisToMapTo].lpcName            = lpcName;
                maAxisMapping[leMap][leAxisToMapTo].mpfVariableToTweak = lpfVariableToTweak;
                maAxisMapping[leMap][leAxisToMapTo].mpfScale           = 0;
                maAxisMapping[leMap][leAxisToMapTo].mfScale            = lfScale;
                maAxisMapping[leMap][leAxisToMapTo].mbUsed             = true;
            }

            // Bind a tunable float to an axis using a LIVE scale source (a pointer the
            // caller keeps updating). Asserts all five preconditions, then fills the
            // [map][axis] slot: mfScale is forced to 0.0 (the live source wins), the three
            // pointers are stored, and mbUsed is set.
            void Tweaker::AddMapping(const char* lpcName, f32* lpfVariableToTweak, f32* lpfScale,
                                     EAxis leAxisToMapTo, EMap leMap)
            {
                CGS_ASSERT_AT(lpcName != 0,
                    "lpcName != NULL", CGS_ARTIST_FILE, 169 /* ARTIST 0x821F861C */);

                CGS_ASSERT_AT(lpfVariableToTweak != 0,
                    "lpfVariableToTweak != NULL", CGS_ARTIST_FILE, 170 /* ARTIST 0x821F8640 */);

                CGS_ASSERT_AT(lpfScale != 0,
                    "lpfScale != NULL", CGS_ARTIST_FILE, 171 /* ARTIST 0x821F8664 */);

                CGS_ASSERT_AT(leAxisToMapTo < E_AXIS_COUNT,
                    "leAxisToMapTo < E_AXIS_COUNT", CGS_ARTIST_FILE, 172 /* ARTIST 0x821F8688 */);

                CGS_ASSERT_AT(leMap < E_MAP_COUNT,
                    "leMap < E_MAP_COUNT", CGS_ARTIST_FILE, 173 /* ARTIST 0x821F86AC */);


                AxisMapping& lrMapping = maAxisMapping[leMap][leAxisToMapTo];
                lrMapping.mfScale            = 0.0f;
                lrMapping.lpcName            = lpcName;
                lrMapping.mpfVariableToTweak = lpfVariableToTweak;
                lrMapping.mpfScale           = lpfScale;
                lrMapping.mbUsed             = true;
            }

            // Bind a callback to a control's just-pressed edge. Fills the [map][control]
            // slot with the caption, the callback and its user data, and sets mbUsed.
            void Tweaker::AddJustPressedMapping(const char* lpcName, void (*lpFunction)(void*),
                                                void* lpUserData, DebugController::EControl leControl,
                                                EMap leMap)
            {
                CGS_ASSERT_AT(lpcName != 0, "lpcName != NULL", CGS_ARTIST_FILE, 194);
                CGS_ASSERT_AT(lpFunction != 0, "lpFunction != NULL", CGS_ARTIST_FILE, 195);
                CGS_ASSERT_AT(leControl < DebugController::E_CONTROL_COUNT, "leControl < E_CONTROL_COUNT", CGS_ARTIST_FILE, 196);
                CGS_ASSERT_AT(leMap < E_MAP_COUNT, "leMap < E_MAP_COUNT", CGS_ARTIST_FILE, 197);

                mJustPressedMapping[leMap][leControl].mpcName    = lpcName;
                mJustPressedMapping[leMap][leControl].mpFunction = lpFunction;
                mJustPressedMapping[leMap][leControl].mpUserData = lpUserData;
                mJustPressedMapping[leMap][leControl].mbUsed     = true;
            }

            // Drive every used binding from this frame's controller.
            //   * The A-button edge toggles mbHideInstructions.
            //   * Each used axis mapping advances its tracked float by
            //     axisValue * scale  (scale from *mpfScale when present, else mfScale).
            //   * Each used just-pressed / just-released control mapping fires its
            //     callback on the matching controller edge.
            void Tweaker::Update(const DebugController& lrDebugController)
            {
                if (lrDebugController.GetJustPressed(DebugController::E_CONTROL_DOWN_BUTTON))
                {
                    mbHideInstructions = !mbHideInstructions;
                }

                for (u32 luMap = 0; luMap < E_MAP_COUNT; ++luMap)
                {
                    for (u32 luAxis = 0; luAxis < E_AXIS_COUNT; ++luAxis)
                    {
                        if (maAxisMapping[luMap][luAxis].mbUsed)
                        {
                            if (maAxisMapping[luMap][luAxis].mpfScale == 0)   // PS3 :250 / :253 / :258: one statement per arm
                                *maAxisMapping[luMap][luAxis].mpfVariableToTweak +=
                                    GetAxisValue(static_cast<EAxis>(luAxis), lrDebugController) * maAxisMapping[luMap][luAxis].mfScale;
                            else
                                *maAxisMapping[luMap][luAxis].mpfVariableToTweak +=
                                    GetAxisValue(static_cast<EAxis>(luAxis), lrDebugController) * *maAxisMapping[luMap][luAxis].mpfScale;
                        }
                    }

                    for (u32 luControl = 0; luControl < DebugController::E_CONTROL_COUNT; ++luControl)
                    {
                        // The callback is guarded on the mapping's mbUsed flag, not on the function pointer.
                        if (mJustPressedMapping[luMap][luControl].mbUsed
                            && lrDebugController.GetJustPressed(static_cast<DebugController::EControl>(luControl)))
                        {
                            mJustPressedMapping[luMap][luControl].mpFunction(mJustPressedMapping[luMap][luControl].mpUserData);
                        }

                        if (mJustReleasedMapping[luMap][luControl].mbUsed
                            && lrDebugController.GetJustReleased(static_cast<DebugController::EControl>(luControl)))
                        {
                            mJustReleasedMapping[luMap][luControl].mpFunction(mJustReleasedMapping[luMap][luControl].mpUserData);
                        }
                    }
                }
            }

            // The raw value of the requested axis from the controller's analogue stick
            // floats. Only the four stick components are read straight; the d-pad /
            // trigger / button axes are the difference of two control values, and an
            // unhandled axis asserts.
            f32 Tweaker::GetAxisValue(EAxis leAxisToGet, const DebugController& lrDebugController)
            {
                switch (leAxisToGet)
                {
                case E_AXIS_LEFT_STICK_X:
                    return lrDebugController.GetLeftStick().X();
                case E_AXIS_LEFT_STICK_Y:
                    return lrDebugController.GetLeftStick().Y();
                case E_AXIS_RIGHT_STICK_X:
                    return lrDebugController.GetRightStick().X();
                case E_AXIS_RIGHT_STICK_Y:
                    return lrDebugController.GetRightStick().Y();
                case E_AXIS_DPAD_Y:
                    return lrDebugController.GetDPadYAxis();
                case E_AXIS_DPAD_X:
                    return lrDebugController.GetDPadXAxis();
                case E_AXIS_LOWER_TRIGGERS:
                    return lrDebugController.GetLowerTriggerAxis();
                case E_AXIS_UPPER_TRIGGERS:
                    return lrDebugController.GetUpperTriggerAxis();
                case E_AXIS_BUTTONS_LEFT_RIGHT:
                    return lrDebugController.GetButtonsLeftRightAxis();
                default:
                    CGS_FAIL_STREAM_AT("BrnDirector::Camera::Utils::Tweaker::GetAxisValue : unhandled axis : " << static_cast<s32>(leAxisToGet),
                                       CGS_ARTIST_FILE, 344);
                    return 0.0f;
                }
            }

            // Render the live bindings through the DebugPrinter. While instructions are
            // shown, print one "<axis>  <var>" line per used axis binding and one
            // "<control>  <action>" line per used just-pressed binding (across all three
            // maps), then the hide-instructions hint naming the control the Update toggle
            // reads.
            void Tweaker::Render(DebugPrinter& lrDebugPrinter)
            {
                const char lacFormat[10] = "%-30s  %s";

                if (mbHideInstructions)
                {
                    return;
                }

                const s32 kiMessageLength = 256;
                char      lacMessage[256];

                for (u32 luMap = 0; luMap < E_MAP_COUNT; ++luMap)
                {
                    for (u32 luAxis = 0; luAxis < E_AXIS_COUNT; ++luAxis)
                    {
                        if (maAxisMapping[luMap][luAxis].mbUsed)
                        {
                            CgsCore::SPrintf(lacMessage, kiMessageLength, lacFormat,
                                             KAAC_AXIS_NAMES[luAxis], maAxisMapping[luMap][luAxis].lpcName);
                            lrDebugPrinter.Print(lacMessage);
                        }
                    }

                    for (u32 luControl = 0; luControl < DebugController::E_CONTROL_COUNT; ++luControl)
                    {
                        if (mJustPressedMapping[luMap][luControl].mbUsed)
                        {
                            CgsCore::SPrintf(lacMessage, kiMessageLength, lacFormat,
                                             DebugController::KAAC_CONTROL_NAMES[luControl], mJustPressedMapping[luMap][luControl].mpcName);
                            lrDebugPrinter.Print(lacMessage);
                        }
                    }
                }

                CgsCore::SPrintf(lacMessage, kiMessageLength, "Press the %s to hide instructions",
                                 DebugController::KAAC_CONTROL_NAMES[DebugController::E_CONTROL_DOWN_BUTTON]);
                lrDebugPrinter.Print("");
                lrDebugPrinter.Print(lacMessage);
            }
        } // namespace Utils
    } // namespace Camera
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
