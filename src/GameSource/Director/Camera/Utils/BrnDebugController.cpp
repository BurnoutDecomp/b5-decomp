// BrnDirector::Camera::Utils::DebugController -- debug-controller input snapshot used
// by the in-game camera debug paths (orbit/fly behaviours, ICE editor wrapper).
// Reconstructed from BURNOUT_X360_ARTIST.XEX, semantic-parity (not byte-matching).
//
// Bodied here (5 ledger functions):
//   DebugController::Clear                         @0x8220BFD8
//   DebugController::DebugControllerInfo::Clear    @0x821F8738
//   DebugController::GetIsPressed                  @0x821F8708
//   DebugController::GetJustPressed                @0x821F8718
//   DebugController::GetJustReleased               @0x821F8728

#include "GameSource/Director/Camera/Utils/BrnDebugController.h"

namespace BrnDirector
{
    namespace Camera
    {
        namespace Utils
        {
            // The control captions (DWARF BrnDebugController.h:82..:108), writable pointers at 0x82CDA688..0x82CDA6DC; CRT slot
            // 0x82CD0154, initializer 0x82C48FE0, copies them into KAAC_CONTROL_NAMES (0x82FAAC90), which Tweaker::Render
            // reads. The four right-stick directions carry the left stick's captions in the image too.
            const char* DebugController::KAC_CONTROL_UP_DPAD = "DPad Up";
            const char* DebugController::KAC_CONTROL_DOWN_DPAD = "DPad Down";
            const char* DebugController::KAC_CONTROL_LEFT_DPAD = "DPad Left";
            const char* DebugController::KAC_CONTROL_RIGHT_DPAD = "DPad Right";
            const char* DebugController::KAC_CONTROL_UP_BUTTON = "Y Button";
            const char* DebugController::KAC_CONTROL_DOWN_BUTTON = "A Button";
            const char* DebugController::KAC_CONTROL_LEFT_BUTTON = "X Button";
            const char* DebugController::KAC_CONTROL_RIGHT_BUTTON = "B Button";
            const char* DebugController::KAC_CONTROL_LOWER_TRIGGER_LEFT = "Left Trigger";
            const char* DebugController::KAC_CONTROL_LOWER_TRIGGER_RIGHT = "Right Trigger";
            const char* DebugController::KAC_CONTROL_UPPER_TRIGGER_LEFT = "L1";
            const char* DebugController::KAC_CONTROL_UPPER_TRIGGER_RIGHT = "R1";
            const char* DebugController::KAC_CONTROL_LEFT_STICK_UP = "Left Stick Up";
            const char* DebugController::KAC_CONTROL_LEFT_STICK_DOWN = "Left Stick Down";
            const char* DebugController::KAC_CONTROL_LEFT_STICK_LEFT = "Left Stick Left";
            const char* DebugController::KAC_CONTROL_LEFT_STICK_RIGHT = "Left Stick Right";
            const char* DebugController::KAC_CONTROL_RIGHT_STICK_UP = "Left Stick Up";
            const char* DebugController::KAC_CONTROL_RIGHT_STICK_DOWN = "Left Stick Down";
            const char* DebugController::KAC_CONTROL_RIGHT_STICK_LEFT = "Left Stick Left";
            const char* DebugController::KAC_CONTROL_RIGHT_STICK_RIGHT = "Left Stick Right";
            const char* DebugController::KAC_CONTROL_LEFT_STICK_BUTTON = "Left Stick Pressed";
            const char* DebugController::KAC_CONTROL_RIGHT_STICK_BUTTON = "Right Stick Pressed";

            const char* DebugController::KAAC_CONTROL_NAMES[E_CONTROL_COUNT] =
            {
                KAC_CONTROL_UP_DPAD,
                KAC_CONTROL_DOWN_DPAD,
                KAC_CONTROL_LEFT_DPAD,
                KAC_CONTROL_RIGHT_DPAD,
                KAC_CONTROL_UP_BUTTON,
                KAC_CONTROL_DOWN_BUTTON,
                KAC_CONTROL_LEFT_BUTTON,
                KAC_CONTROL_RIGHT_BUTTON,
                KAC_CONTROL_LOWER_TRIGGER_LEFT,
                KAC_CONTROL_LOWER_TRIGGER_RIGHT,
                KAC_CONTROL_UPPER_TRIGGER_LEFT,
                KAC_CONTROL_UPPER_TRIGGER_RIGHT,
                KAC_CONTROL_LEFT_STICK_UP,
                KAC_CONTROL_LEFT_STICK_DOWN,
                KAC_CONTROL_LEFT_STICK_LEFT,
                KAC_CONTROL_LEFT_STICK_RIGHT,
                KAC_CONTROL_RIGHT_STICK_UP,
                KAC_CONTROL_RIGHT_STICK_DOWN,
                KAC_CONTROL_RIGHT_STICK_LEFT,
                KAC_CONTROL_RIGHT_STICK_RIGHT,
                KAC_CONTROL_LEFT_STICK_BUTTON,
                KAC_CONTROL_RIGHT_STICK_BUTTON,
            };

            // @0x821F8738. Zero the four parallel per-control arrays in a single 22-pass
            // loop, then clear the four analogue stick axes. The X360 walks a byte cursor
            // (state/justPressed/justReleased) alongside the float value cursor.
            void DebugController::DebugControllerInfo::Clear()
            {
                for (u32 luLoop = 0; luLoop < E_CONTROL_COUNT; ++luLoop)
                {
                    mafControlValue[luLoop]        = 0.0f;
                    mabControlState[luLoop]        = false;
                    mabControlJustPressed[luLoop]  = false;
                    mabControlJustReleased[luLoop] = false;
                }

                mfLeftStickXAxis  = 0.0f;
                mfLeftStickYAxis  = 0.0f;
                mfRightStickXAxis = 0.0f;
                mfRightStickYAxis = 0.0f;
            }

            // @0x8220BFD8. Forwards to the embedded info block's Clear (tail-call).
            void DebugController::Clear()
            {
                mDebugControllerInfo.Clear();
            }

            // @0x821F8708. mabControlState[control] (this + control + 0x58).
            bool DebugController::GetIsPressed(EControl leControl) const
            {
                return mDebugControllerInfo.mabControlState[leControl];
            }

            // @0x821F8718. mabControlJustPressed[control] (this + control + 0x6E).
            bool DebugController::GetJustPressed(EControl leControl) const
            {
                return mDebugControllerInfo.mabControlJustPressed[leControl];
            }

            // @0x821F8728. mabControlJustReleased[control] (this + control + 0x84).
            bool DebugController::GetJustReleased(EControl leControl) const
            {
                return mDebugControllerInfo.mabControlJustReleased[leControl];
            }

            // The analogue reads. ARTIST keeps no copy of their own: Tweaker::GetAxisValue expands them (0x8220BCAC..0x8220BDEC).
            f32 DebugController::GetDPadYAxis() const
            {
                return mDebugControllerInfo.mafControlValue[E_CONTROL_UP_DPAD] - mDebugControllerInfo.mafControlValue[E_CONTROL_DOWN_DPAD];
            }

            f32 DebugController::GetDPadXAxis() const
            {
                return mDebugControllerInfo.mafControlValue[E_CONTROL_RIGHT_DPAD] - mDebugControllerInfo.mafControlValue[E_CONTROL_LEFT_DPAD];
            }

            f32 DebugController::GetButtonsLeftRightAxis() const
            {
                return mDebugControllerInfo.mafControlValue[E_CONTROL_RIGHT_BUTTON] - mDebugControllerInfo.mafControlValue[E_CONTROL_LEFT_BUTTON];
            }

            f32 DebugController::GetLowerTriggerAxis() const
            {
                return mDebugControllerInfo.mafControlValue[E_CONTROL_LOWER_TRIGGER_RIGHT] - mDebugControllerInfo.mafControlValue[E_CONTROL_LOWER_TRIGGER_LEFT];
            }

            f32 DebugController::GetUpperTriggerAxis() const
            {
                return mDebugControllerInfo.mafControlValue[E_CONTROL_UPPER_TRIGGER_RIGHT] - mDebugControllerInfo.mafControlValue[E_CONTROL_UPPER_TRIGGER_LEFT];
            }

            rw::math::vpu::Vector2 DebugController::GetLeftStick() const
            {
                return rw::math::vpu::Vector2(mDebugControllerInfo.mfLeftStickXAxis, mDebugControllerInfo.mfLeftStickYAxis);
            }

            rw::math::vpu::Vector2 DebugController::GetRightStick() const
            {
                return rw::math::vpu::Vector2(mDebugControllerInfo.mfRightStickXAxis, mDebugControllerInfo.mfRightStickYAxis);
            }
        }
    }
}
