#pragma once

// CgsInput::DeviceX360Pad -- the Xbox 360 physical-controller pad device.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (the X360-only device; there is NO DecFIGS
// DWARF entry -- the DecFIGS PS3 build has no X360 pad). Every member offset, every stored
// immediate and every constant below is grounded in this TU's assembly
// (CgsInputDeviceX360Pad.cpp methods @0x828DC578 / 0x828DC800 / 0x828DC870 / 0x828DCB20 /
// 0x828DCB90 / 0x828DC8E8 / 0x828E7AB0). The record is exactly 452 bytes (0x1C4) -- the
// stride InputPads::Construct and GetDebugGamePad use over the four-pad array -- so the
// layout below is byte-exact and replaces the opaque-span placeholder in CgsInputPads.h.
//
// Source path mirrored from the asserts' baked __FILE__:
//   d:\p4\b5_main\burnout\main\code\gameshared\gameclasses\system\input\Devices/X360/CgsInputDeviceX360Pad.cpp

#include "types.hpp"
#include "GameShared/GameClasses/System/Input/CgsInputTypes.h"   // CgsInput::Device::EType
#include "GameShared/GameClasses/System/Input/Devices/CgsInputManager.h"   // CgsInput::Manager::EInputPort (mePort)

#include <xtl.h>    // XINPUT_VIBRATION / XOVERLAPPED / XInputSetState / GetTickCount / CreateEventA
#include <xffb.h>   // XINPUT_FF_EFFECT and the XInputFF* force-feedback calls (the wheel path)

namespace CgsInput
{
    // ---- Number of logical controls / buttons / axes the X360 pad exposes ----
    // Grounded in the range asserts and Construct loops:
    //   IsButtonPressed asserts (lcControl <= 0x1B) and the button-copy loop runs 28 (0x1C)
    //   times -> 28 button-state bytes.  Construct zero-fills 28 control floats (loop count 0x1C).
    //   GetAxisValue asserts (lcAxis <= 5) and reads from a 6-float array -> 6 axes.
    static const u32 KU_NUMBER_OF_BUTTONS  = 28;  // 0x1C, from the button loop / IsButtonPressed assert (<= 0x1B)
    static const u32 KU_NUMBER_OF_CONTROLS = 28;  // 0x1C, from Construct's control-float zero-fill loop
    static const u32 KU_NUMBER_OF_AXES     = 6;   // from GetAxisValue assert (<= 5) and the 6-dword axis loop

    // The device type stored at +0x04 / passed to BindToPort & checked in Update / SetRumble /
    // InputPads::UpdatePadRumble (`cmpwi r11, 2` -> the wheel force-feedback arm) is
    // CgsInput::Device::EType (DWARF CgsInputDevice.h:12, homed in CgsInputTypes.h):
    // E_NO_DEVICE_TYPE 0, E_PAD_DEVICE_TYPE 1, E_WHEEL_DEVICE_TYPE 2 -- the XInput SubType the
    // ManagerX360 scan resolves (XINPUT_DEVSUBTYPE_GAMEPAD 1 / _WHEEL 2). FX-RUMBLE3 2026-09-24:
    // replaces a placeholder EDeviceType whose 0/1 names ("GAMEPAD 0, UNKNOWN 1") were not the
    // DWARF's -- a pad is 1.
    typedef Device::EType EDeviceType;

    // ============================================================================
    // CgsInput::DeviceX360Pad -- 452 bytes (0x1C4).
    //
    // The three XDK records the pad embeds are the XDK's own types (the calls ARTIST makes take
    // them by address): XINPUT_VIBRATION at +0xF4 (XInputSetState / XInputFFSetRumble; SetRumble
    // fills `sth` left -> +0xF4, right -> +0xF6), XOVERLAPPED (28 bytes, hEvent at +0xC; Construct
    // stores the CreateEventA result at +0x104 / +0x120 / +0x13C) and XINPUT_FF_EFFECT at +0x14C
    // (116 bytes -- the memset length at 0x828DC764; the values Construct stores are the spring
    // condition: EffectType 8 = XINPUT_FFEFFECT_CONDITION_SPRING, Axes 4 = XINPUT_FFAXIS_X).
    // ============================================================================
    class DeviceX360Pad : public Device
    {
    public:
        // X360 0x828DC578. Resets all per-pad state and creates the three force-feedback
        // overlapped events. (a2..a5 in the asm are the CreateEventA name args, all 0.)
        void Construct();

        // DWARF CgsInputDevicePS3Pad.cpp:213 `void Release()` (the PS3 pad ends cellPad here). An X360 pad owns
        // nothing to release: ARTIST's InputPads::Release holds no per-pad code.
        inline void Release() {}

        // X360 0x828DC800. Returns the live state byte of button lcControl (asserts lcControl <= 0x1B).
        bool IsButtonPressed(u32 luControl) const;

        // X360 0x828DC870. Returns axis value luAxis (asserts luAxis <= 5); reads mafAxisValues[luAxis].
        f32 GetAxisValue(u32 luAxis) const;

        // Returns control float luControl (asserts luControl <= 0x1B); reads mafButtonValues[luControl].
        // Inlined into InputPads::FillRawData (the `lbValidControl` assert @ CgsInputDeviceX360Pad.cpp:304
        // and the control read at +0x4C are its body). Declared here so FillRawData calls it by
        // name instead of raw-offset-reading the private control array.
        f32 GetControlValue(u32 luControl) const;

        // X360 0x828E78D0 (export hole; ppcdis -- FX-RUMBLE3 2026-09-24). Push the two motor
        // magnitudes [0,1] to the device: a pad through XInputSetState (left = pow(l, 1.5) * 65535,
        // right = r * 65535), a wheel through XInputFFSetRumble (* 655350.0, clamped to 65535).
        // Called by InputPads::UpdatePadRumble as `pad.SetRumble(lfLeft, lfRight)`.
        void SetRumble(f32 lfLeftMotor, f32 lfRightMotor);

        // DWARF CgsInputDevicePS3Pad.h:277 `Manager::EInputPort GetPort() const`.
        Manager::EInputPort GetPort() const { return mePort; }

        // Device type (meType @ +0x04, the Device base's member); == Device::E_WHEEL_DEVICE_TYPE selects the wheel
        // FF path.
        EDeviceType GetDeviceType() const { return static_cast<EDeviceType>(meType); }

        // X360 0x828DCB20 (DWARF CgsInputDevicePS3Pad.cpp:1294). Applies the symmetric inner/outer deadzone+range
        // remap to one raw axis.
        f32 DeadzoneAxis(f32 lfRaw) const;

        // X360 0x828DCB90 (DWARF CgsInputDevicePS3Pad.cpp:1348 `virtual void ClearCachedRumble()`: the virtual is
        // what puts the vptr at +0x00 and the Device base at +0x04). Clears the two cached rumble half-words
        // (+0xF4/+0xF6).
        virtual void ClearCachedRumble();

        // X360 0x828DC8E8. Binds the device to a physical port (asserts luPort <= 3); for a wheel
        // (leType == 2) primes the XInput force-feedback effect with a 2s timeout retry loop.
        bool BindToPort(u32 luPort, Device::EType leType);

        // X360 0x828E7AB0. Per-frame update: latches button bits, deadzone-maps the axes, copies
        // previous button states, and (for a wheel) pushes the FF effect via XInputFFUpdateEffect.
        void Update(bool lbConnected, s32 lePort, Device::EType leType, const XINPUT_STATE* lpState);

        // X360 0x828DC7E0 (the out-of-line copy; UpdatePadRumble @0x828EFEB8 and SetRumble @0x828E78F4
        // inline it): `lbz byte_83085F80 ; beq -> lbz r3,0x10(this) ; else li r3,1`. byte_83085F80 is
        // CgsSystem::HardwareInit::mbHasDetectedAutomaticTestingFile (InitializeHardware @0x828E05A0
        // sets it at 0x828E089C / 0x828E0918 when an autotest script is found), so under automated
        // testing every pad reads as connected. (FX-RUMBLE3 2026-09-24: this used to return
        // mbIsConnected alone, and CgsInputPads.cpp carried the global as an invented
        // "gbForceRumbleOnDisconnectedPad" of its own.)
        bool IsConnected() const;

    private:
        // Never-called layout pin (defined in the header below) needs member-offset access.
        friend void _DeviceX360Pad_AssertLayout();

        // ManagerX360::UnbindFromPort inlines two writes into this pad (mbIsConnected = 0 @+0x10,
        // mePort = -1 @+0xF0); grant it access instead of forcing a raw-offset write.
        friend class ManagerX360;

        // DWARF CgsInputDevicePS3Pad.cpp:1260: the trigger remap Update expands four times (0x828E7D40..0x828E7F28).
        f32 DeadzoneTrigger(f32 lfValue) const;

        // ---- members: DWARF CgsInputDevicePS3Pad.h:284.., the same class family as the PS3 pad. The record keeps
        // that member order; the X360 pad holds 28 buttons / controls and 6 axes where the PS3 one holds 34 / 10.
        // +0x00 vptr (ClearCachedRumble is virtual), +0x04 Device::meType, +0x08 Device::mWheelFFSpring. ----
        bool mbIsConnected;       // +0x10  DWARF h:284 (Construct = 0)
        bool mbHasRumble;         // +0x11  DWARF h:286 (Construct = 0)

        // ---- button state ----
        bool mabPreviouslyPressedButtons[KU_NUMBER_OF_BUTTONS]; // +0x12 .. 0x2D  DWARF h:288 (28)
        bool mabCurrentlyPressedButtons[KU_NUMBER_OF_BUTTONS];  // +0x2E .. 0x49  DWARF h:294 (28)
        u8   mau8Pad4A[2];                                      // +0x4A .. 0x4B  alignment to the f32 control array

        // ---- control values ----
        f32 mafButtonValues[KU_NUMBER_OF_CONTROLS];   // +0x4C .. 0xBB  DWARF h:298 (28)

        // ---- axis values ----
        f32 mafAxisValues[KU_NUMBER_OF_AXES];         // +0xBC .. 0xD3  DWARF h:302 (6); GetAxisValue reads here

        // ---- thresholds (Construct seeds these; DWARF h:304..:317) ----
        f32 mfButtonThreshold;            // +0xD4 = 0.2   (control > this => button pressed)
        f32 mfButtonActivezoneThreshold;  // +0xD8 = 0.95
        f32 mfButtonDeadzoneThreshold;    // +0xDC = 0.05
        f32 mfTriggerActivezoneThreshold; // +0xE0 = 0.9
        f32 mfTriggerDeadzoneThreshold;   // +0xE4 = 0.1
        f32 mfAxisActivezoneThreshold;    // +0xE8 = 0.9   DeadzoneAxis outer
        f32 mfAxisDeadzoneThreshold;      // +0xEC = 0.2   DeadzoneAxis inner

        Manager::EInputPort mePort;   // +0xF0 = -1   DWARF h:319, bound physical port (BindToPort sets, Update checks)
        XINPUT_VIBRATION mCachedRumble; // +0xF4 = {0,0} the motor record SetRumble hands the XDK

        // ---- force-feedback overlapped blocks (Construct zero-fills + CreateEventA into each) ----
        XOVERLAPPED mFFOverlappedRumble; // +0xF8  (28 bytes; hEvent stored @+0x104)
        XOVERLAPPED mFFOverlappedGain;   // +0x114 (28 bytes; hEvent stored @+0x120)
        XOVERLAPPED mFFOverlappedSpring; // +0x130 (28 bytes; hEvent stored @+0x13C)

        // ---- force-feedback effect descriptor ----
        XINPUT_FF_EFFECT mFFEffect;      // +0x14C (116 bytes)

        // ---- gain ----
        f32 mfGain;               // +0x1C0 = 1.0         FF device gain (BindToPort multiplies by 31.0)
    };
}

// Layout pin: never-called helper so any drift in a member offset is a compile error.
// (offsetof on a standard-layout struct; constants are the asm-attested byte offsets.)
#include <cstddef>
namespace CgsInput
{
    inline void _DeviceX360Pad_AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(XINPUT_VIBRATION) == 4), "XINPUT_VIBRATION must be 4 bytes");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mCachedRumble) == 0xF4), "mCachedRumble @ +0xF4");
        CGS_STATIC_ASSERT((sizeof(XOVERLAPPED) == 28), "overlapped block must be 28 bytes");
        CGS_STATIC_ASSERT((sizeof(XINPUT_FF_EFFECT)   == 116), "FF effect must be 116 bytes (0x74)");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, meType)              == 0x04), "meType @ +0x04");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mbIsConnected)         == 0x10), "mbIsConnected @ +0x10");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mbHasRumble)      == 0x11), "mbHasRumble @ +0x11");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mabPreviouslyPressedButtons)      == 0x12), "mabPreviouslyPressedButtons @ +0x12");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mabCurrentlyPressedButtons)          == 0x2E), "mabCurrentlyPressedButtons @ +0x2E");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mafButtonValues)         == 0x4C), "mafButtonValues @ +0x4C");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mafAxisValues)       == 0xBC), "mafAxisValues @ +0xBC");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mfAxisActivezoneThreshold)     == 0xE8), "mfAxisActivezoneThreshold @ +0xE8");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mfAxisDeadzoneThreshold)     == 0xEC), "mfAxisDeadzoneThreshold @ +0xEC");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mePort)              == 0xF0), "mePort @ +0xF0");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mFFOverlappedRumble) == 0xF8), "rumble overlapped @ +0xF8");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mFFOverlappedSpring) == 0x130), "spring overlapped @ +0x130");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mFFEffect)           == 0x14C), "FF effect @ +0x14C");
        CGS_STATIC_ASSERT((offsetof(DeviceX360Pad, mfGain)              == 0x1C0), "mfGain @ +0x1C0");
        CGS_STATIC_ASSERT((sizeof(DeviceX360Pad) == 452), "DeviceX360Pad must be 452 bytes (0x1C4)");
    }
}
