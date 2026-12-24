// CgsInput::DeviceX360Pad -- Xbox 360 physical-controller pad device.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. There is NO DecFIGS DWARF for this class (it is
// X360-only; the DecFIGS build is PS3). Every offset, store and constant below is grounded in
// the X360 assembly of:
//   Construct          @0x828DC578   (EXECUTED in the goal trace)
//   IsButtonPressed    @0x828DC800
//   GetAxisValue       @0x828DC870
//   DeadzoneAxis       @0x828DCB20
//   ClearCachedRumble  @0x828DCB90
//   BindToPort         @0x828DC8E8
//   Update             @0x828E7AB0
// baked __FILE__: ...gameshared\gameclasses\system\input\Devices/X360/CgsInputDeviceX360Pad.cpp
//
// The XInput / force-feedback calls and records are the XDK's own (<xtl.h>, <xffb.h>): ARTIST
// links them from xbox.lib and passes the pad's embedded XINPUT_VIBRATION / XOVERLAPPED /
// XINPUT_FF_EFFECT by address. This file no longer carries prototypes of its own.

#include "GameShared/GameClasses/System/Input/Devices/X360/CgsInputDeviceX360Pad.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (SetRumble's "WHEEL ERROR " assert text)
#include "GameShared/GameClasses/System/CgsHardwareInit.h"     // CgsSystem::HardwareInit::HasDetectedAutomatedTestingFile (IsConnected)
#include "rw/math/fpu/scalar_operation.h"                      // rw::math::fpu::Clamp (SetRumble's wheel-arm fsel pair)
#include "types.hpp"

#include <cmath>     // pow (SetRumble's pad-arm left-motor curve, the CRT pow the X360 calls at 0x828E7A48)
#define CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\input\\Devices/X360/CgsInputDeviceX360Pad.cpp"

namespace CgsInput
{
    // ---- asm-attested constants -------------------------------------------------------------
    static const f32 KF_GAIN_SCALE  = 31.0f;          // BindToPort: mfGain * 31.0 -> XInputFFSetDeviceGain
    static const u32 KU_FF_TIMEOUT_MS = 0x7D0;         // 2000 ms wheel-prime timeout
    static const u32 KU_VALID_BUTTON_MAX  = 0x1B;      // IsButtonPressed: lcControl <= 0x1B
    static const u32 KU_VALID_AXIS_MAX    = 5;         // GetAxisValue: lcAxis <= 5
    static const u32 KU_VALID_PORT_MAX    = 3;         // BindToPort: lcPort <= 3

    // ---- Construct's default deadzone / range parameters, 0x820F78D4..0x820F78EC (read by Construct at
    // 0x828DC608..0x828DC618 through one anchor, the highest referenced slot 0x820F78E4). The image holds the
    // values as named file-scope constants in this order, with the repeats (0.9 at 0x820F78E0 and 0x820F78E8, 0.2
    // at 0x820F78D4 and 0x820F78EC) that a pooled literal would have merged; Construct's own loads of the
    // second 0.9 and 0.2 reuse the first slots (0x828DC62C / 0x828DC634 / 0x828DC638). No DWARF entry exists for
    // this X360-only file, so every name here is PROVISIONAL (no DWARF/PS3/SDK name found).
    static const f32 KF_DEFAULT_BUTTON_THRESHOLD = 0.2f;    // 0x820F78D4
    static const f32 KF_DEFAULT_TRIGGER_OUTER    = 0.95f;   // 0x820F78D8
    static const f32 KF_DEFAULT_TRIGGER_INNER    = 0.05f;   // 0x820F78DC
    static const f32 KF_DEFAULT_STICK_OUTER      = 0.9f;    // 0x820F78E0
    static const f32 KF_DEFAULT_STICK_INNER      = 0.1f;    // 0x820F78E4
    static const f32 KF_DEFAULT_DEADZONE_OUTER   = 0.9f;    // 0x820F78E8
    static const f32 KF_DEFAULT_DEADZONE_INNER   = 0.2f;    // 0x820F78EC

    // SetRumble's top speed follows the defaults in the image (PROVISIONAL name, as above).
    static const f32 KF_MOTOR_SPEED_MAX = 65535.0f;   // 0x820F78F0 = 0x477FFF00 (both SetRumble arms, 0x828E7990 / 0x828E7A5C)

    // 0x82F3471C holds 655350.0f in the image's .data, read by SetRumble at 0x828E7960 through its own lis/lfs: a
    // constant the compiler cannot fold is initialised from a cast (DECISIONS D18; KF_NUM_VISIBLE_TRACKS in the Gui
    // files is the model). PROVISIONAL name (no DWARF/PS3/SDK entry).
    static const s32 KI_WHEEL_RUMBLE_SCALE = 655350;
    static const f32 KF_WHEEL_RUMBLE_SCALE = static_cast<f32>(KI_WHEEL_RUMBLE_SCALE);

    // 0x82F34740 holds 20.0f in .data, read by Update at 0x828E8168 and 0x828E8198 (its (s32) is a runtime fctiwz at
    // 0x828E816C): the same cast form. PROVISIONAL name.
    static const s32 KI_FF_MAGNITUDE_SCALE = 20;
    static const f32 KF_FF_MAGNITUDE_SCALE = static_cast<f32>(KI_FF_MAGNITUDE_SCALE);



    // ============================================================================
    // Construct @0x828DC578 (EXECUTED in goal trace). Resets all state, seeds the deadzone/range
    // params, builds the three FF overlapped events, and primes the FF effect descriptor.
    // ============================================================================
    void DeviceX360Pad::Construct()
    {
        mbIsConnected = 0;                               // stb r30, 0x10

        // One loop zeroes the previous / current button bytes and the control floats (0x828DC5A8..0x828DC5C4:
        // two stb and one stfs of the 0.0f at 0x82001CC0 per pass, 28 passes).
        for (u32 i = 0; i < KU_NUMBER_OF_BUTTONS; ++i)
        {
            mabPreviouslyPressedButtons[i] = false;                 // *(v6-28) = 0
            mabCurrentlyPressedButtons[i]     = false;                 // *v6 = 0
            mafButtonValues[i]    = 0.0f;               // *v7++ = 0.0
        }

        // The six axis words are zeroed with integer stores (0x828DC5D8: `stw r9` with r9 = 0).
        memset(mafAxisValues, 0, sizeof(mafAxisValues));

        meType          = Device::E_NO_DEVICE_TYPE;    // stw r30, 4
        mCachedRumble.wLeftMotorSpeed  = 0;            // sth r30, 0xF4
        mCachedRumble.wRightMotorSpeed = 0;            // sth r30, 0xF6
        mePort          = Manager::E_INPUTPORT_INVALID;   // stw -1, 0xF0

        // Deadzone / range params (flt_820F78xx pool @0x828DC608..).
        mfButtonThreshold = KF_DEFAULT_BUTTON_THRESHOLD;   // 0xD4
        mfButtonActivezoneThreshold    = KF_DEFAULT_TRIGGER_OUTER;      // 0xD8
        mfButtonDeadzoneThreshold    = KF_DEFAULT_TRIGGER_INNER;      // 0xDC
        mfTriggerActivezoneThreshold      = KF_DEFAULT_STICK_OUTER;        // 0xE0
        mfTriggerDeadzoneThreshold      = KF_DEFAULT_STICK_INNER;        // 0xE4
        mfAxisActivezoneThreshold   = KF_DEFAULT_DEADZONE_OUTER;     // 0xE8
        mfAxisDeadzoneThreshold   = KF_DEFAULT_DEADZONE_INNER;     // 0xEC

        // The three FF overlapped blocks are zeroed with integer stores, one 7-word loop each
        // (0x828DC63C, 0x828DC658, 0x828DC674), then their events are created.
        memset(&mFFOverlappedRumble, 0, sizeof(XOVERLAPPED));
        memset(&mFFOverlappedGain,   0, sizeof(XOVERLAPPED));
        memset(&mFFOverlappedSpring, 0, sizeof(XOVERLAPPED));

        // CreateEventA(NULL, FALSE, FALSE, NULL) x3; results land in each block's hEvent slot.
        mFFOverlappedRumble.hEvent = CreateEventA(NULL, FALSE, FALSE, NULL);
        mFFOverlappedSpring.hEvent = CreateEventA(NULL, FALSE, FALSE, NULL);
        mFFOverlappedGain.hEvent   = CreateEventA(NULL, FALSE, FALSE, NULL);

        CGS_ASSERT_AT(mFFOverlappedRumble.hEvent != 0, "mFFOverlappedRumble.hEvent != NULL", CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 127);   // line 127
        CGS_ASSERT_AT(mFFOverlappedGain.hEvent   != 0, "mFFOverlappedGain.hEvent != NULL", CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 128);     // line 128
        CGS_ASSERT_AT(mFFOverlappedSpring.hEvent != 0, "mFFOverlappedSpring.hEvent != NULL", CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 129);   // line 129

        mWheelFFSpring.mfOffset = 0.0f;   // 0xC
        mWheelFFSpring.mfStrength = 0.0f;   // 0x8
        mfGain    = 1.0f;    // 0x1C0

        // Prime the FF effect descriptor (XINPUT_FF_EFFECT, 0x828DC764: memset 0x74 bytes), then
        // the spring condition the stores at 0x828DC77C..0x828DC7D0 name.
        memset(&mFFEffect, 0, sizeof(mFFEffect));

        mFFEffect.EffectIndex = 1;                                      // 0x14C
        mFFEffect.EffectType  = XINPUT_FFEFFECT_CONDITION_SPRING;       // 0x150 = 8
        mFFEffect.Axes        = XINPUT_FFAXIS_X;                        // 0x154 = 4
        mFFEffect.Gain        = 255;                                    // 0x158
        mFFEffect.Duration    = 0;                                      // 0x15C
        mFFEffect.StartDelay  = 0;                                      // 0x160
        mFFEffect.LoopCount   = 0;                                      // 0x164
        mFFEffect.Envelope.AttackLevel = 255;                           // 0x168
        mFFEffect.Envelope.FadeLevel   = 255;                           // 0x16C
        mFFEffect.Envelope.AttackTime  = 0;                             // 0x170
        mFFEffect.Envelope.FadeTime    = 0;                             // 0x174
        mFFEffect.ConditionForce[0].CenterOffset         = 0;           // 0x178
        mFFEffect.ConditionForce[0].PositiveCoefficient  = 30;          // 0x17C
        mFFEffect.ConditionForce[0].NegativeCoefficient  = 30;          // 0x180
        mFFEffect.ConditionForce[0].PositiveSaturation   = 255;         // 0x184
        mFFEffect.ConditionForce[0].NegativeSaturation   = 255;         // 0x188
        mFFEffect.ConditionForce[0].Deadband             = 0;           // 0x18C

        mbHasRumble = 0;             // stb r30, 0x11
    }

    // ============================================================================
    // IsButtonPressed @0x828DC800. Asserts the control index then returns the live state byte.
    // ============================================================================
    bool DeviceX360Pad::IsButtonPressed(u32 luControl) const
    {
        // 0x828DC814..0x828DC828: the range test is computed into a bool (subfic / subfe / clrlwi r30), which
        // the assert tests and the access repeats; its name is the assert's own text (string at 0x820F94A4).
        bool lbValidControl = luControl <= KU_VALID_BUTTON_MAX;
        CGS_ASSERT_AT(lbValidControl, "lbValidControl", CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 455);   // line 455
        if (!lbValidControl)
            return false;
        return mabCurrentlyPressedButtons[luControl];                 // lbz r3, 0x2E(this + luControl): the byte is a bool
    }

    // ============================================================================
    // GetAxisValue @0x828DC870. Asserts the axis index then returns mafAxisValues[luAxis].
    // ============================================================================
    f32 DeviceX360Pad::GetAxisValue(u32 luAxis) const
    {
        // 0x828DC884..0x828DC894: the range test is a bool (subfic / subfe / clrlwi r30) named, as in
        // IsButtonPressed, by the assert's text (0x820F94A4).
        bool lbValidControl = luAxis <= KU_VALID_AXIS_MAX;
        CGS_ASSERT_AT(lbValidControl, "lbValidControl", CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 548);        // line 548
        if (!lbValidControl)
            return 0.0f;                            // 0x828DC8C4: the literal 0.0f at 0x82001CC0
        return mafAxisValues[luAxis];                  // lfsx f1, this + (luAxis+47)*4 == mafAxisValues[luAxis]
    }

    // ============================================================================
    // GetControlValue -- no out-of-line copy on the X360; InputPads::FillRawData @0x828E7350 inlines
    // it: `if (i <= 0x1B) v = pad.mafButtonValues[i] (pad+0x4C) else { "lbValidControl" assert
    // (CgsInputDeviceX360Pad.cpp:304); v = 0.0 }` -- the GetAxisValue shape, one table over.
    // ============================================================================
    f32 DeviceX360Pad::GetControlValue(u32 luControl) const
    {
        bool lbValidControl = luControl <= KU_VALID_BUTTON_MAX;     // named by the assert text (0x820F94A4), as in IsButtonPressed
        CGS_ASSERT_AT(lbValidControl, "lbValidControl", CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 304);   // line 304
        if (!lbValidControl)
            return 0.0f;
        return mafButtonValues[luControl];
    }

    // ============================================================================
    // IsConnected @0x828DC7E0 -- `lbz byte_83085F80 ; cmplwi ; beq +0xC ; li r3,1 ; blr ;
    // lbz r3,0x10(r3) ; blr`: under automated testing (HardwareInit::mbHasDetectedAutomaticTestingFile)
    // every pad reads as connected, otherwise the bound device's own flag.
    // ============================================================================
    bool DeviceX360Pad::IsConnected() const
    {
        if (CgsSystem::HardwareInit::HasDetectedAutomatedTestingFile())
        {
            return true;
        }
        return mbIsConnected;
    }

    // ============================================================================
    // DeadzoneAxis @0x828DCB20. Symmetric inner/outer deadzone+range remap of one raw axis.
    // Reads mfAxisActivezoneThreshold (+0xE8) and mfAxisDeadzoneThreshold (+0xEC).
    // ============================================================================
    f32 DeviceX360Pad::DeadzoneAxis(f32 lfRaw) const
    {
        // 0x828DCB34: the positive arm is the fall-through (ble -> the negative arm at 0x828DCB58); both
        // arms leave their shifted value in f0 for the shared remap at 0x828DCB78. The result register f1
        // holds 0.0 from the start (0x828DCB2C) and an out-of-range arm returns it with a conditional blr.
        const f32 lfOuter = mfAxisActivezoneThreshold;
        f32 lfResult = 0.0f;

        if (lfRaw > 0.0f)
        {
            if (lfRaw > lfOuter)
                lfRaw = lfOuter;
            const f32 lfShifted = lfRaw - mfAxisDeadzoneThreshold;
            if (lfShifted >= 0.0f)
                lfResult = (1.0f / (lfOuter - mfAxisDeadzoneThreshold)) * lfShifted;
        }
        else
        {
            if (lfRaw < -lfOuter)
                lfRaw = -lfOuter;
            const f32 lfShifted = mfAxisDeadzoneThreshold + lfRaw;
            if (lfShifted <= 0.0f)
                lfResult = (1.0f / (lfOuter - mfAxisDeadzoneThreshold)) * lfShifted;
        }
        return lfResult;
    }

    // ============================================================================
    // ClearCachedRumble @0x828DCB90. Clears the two cached rumble half-words.
    // ============================================================================
    void DeviceX360Pad::ClearCachedRumble()
    {
        mCachedRumble.wLeftMotorSpeed  = 0;   // sth 0, 0xF4
        mCachedRumble.wRightMotorSpeed = 0;   // sth 0, 0xF6
    }

    // ============================================================================
    // SetRumble @0x828E78D0 (export hole -- ppcdis; FX-RUMBLE3 2026-09-24, G10-D4). The device end of
    // the rumble chain, called by InputPads::UpdatePadRumble with each motor already Clamp'd to [0,1]:
    //   0x828E78F4..0x828E7934  IsConnected() inlined into the "IsConnected()" assert (:679)
    //   0x828E7938..0x828E7940  `lbz 0x10 ; beq exit` -- the RAW flag gates the rest (no autotest OR)
    //   0x828E794C              r26 = the cached LEFT speed, for the failure restore
    //   wheel (meType == 2), 0x828E7958..0x828E7A38:
    //       each motor * 655350.0 (0x82F3471C), fsel-Clamp'd to [0, 65535.0 (0x820F78F0)], fctidz ->
    //       the low halfword stored right (+0xF6) then left (+0xF4); while the rumble overlapped is
    //       pending (+0xF8 == 997) no call is made; else XInputFFSetRumble(mePort, &mCachedRumble,
    //       &mFFOverlappedRumble) -- 0 returns, 997 / 1167 are quiet, anything else asserts
    //       "WHEEL ERROR " << code (:699)
    //   pad, 0x828E7A3C..0x828E7A8C:
    //       left = (f32)pow(left, 1.5 (0x820FA3D0)) * 65535, right = right * 65535 (fctidz, low
    //       halfword, right stored first), XInputSetState(mePort, &mCachedRumble)
    //   0x828E7A90..0x828E7A9C  any non-zero result stores the PREVIOUS LEFT speed into BOTH halves
    //                           (`sth r26,0(r28) ; sth r26,0xF6(r31)` -- a console quirk, kept).
    // ============================================================================
    void DeviceX360Pad::SetRumble(f32 lfLeftMotor, f32 lfRightMotor)
    {
        CGS_ASSERT_AT(IsConnected(), "IsConnected()", CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 679);                                // line 679
        if (!mbIsConnected)
        {
            return;
        }

        const u16 luPreviousLeftMotorSpeed = mCachedRumble.wLeftMotorSpeed;
        u32 luResult;
        if (meType == Device::E_WHEEL_DEVICE_TYPE)
        {
            const f32 lfLeft  = rw::math::fpu::Clamp(lfLeftMotor * KF_WHEEL_RUMBLE_SCALE,  0.0f, KF_MOTOR_SPEED_MAX);   // 0.0f: 0x82001CC0
            const f32 lfRight = rw::math::fpu::Clamp(lfRightMotor * KF_WHEEL_RUMBLE_SCALE, 0.0f, KF_MOTOR_SPEED_MAX);
            mCachedRumble.wRightMotorSpeed = static_cast<u16>(lfRight);
            mCachedRumble.wLeftMotorSpeed  = static_cast<u16>(lfLeft);
            if (mFFOverlappedRumble.InternalLow == ERROR_IO_PENDING)
            {
                mCachedRumble.wLeftMotorSpeed  = luPreviousLeftMotorSpeed;
                mCachedRumble.wRightMotorSpeed = luPreviousLeftMotorSpeed;
                return;
            }
            luResult = XInputFFSetRumble(mePort, &mCachedRumble, &mFFOverlappedRumble);
            if (luResult != ERROR_SUCCESS)
            {
                CGS_ASSERT_STREAM_AT(luResult == ERROR_IO_PENDING || luResult == ERROR_DEVICE_NOT_CONNECTED,
                                     "WHEEL ERROR " << static_cast<s32>(luResult) /* 0x828E7A20: operator<<(int) */, CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 699);   // line 699
            }
        }
        else
        {
            // 0x828E7A48: the CRT pow (double, double); 1.5 is the pooled double literal at 0x820FA3D0.
            lfLeftMotor = static_cast<f32>(pow(static_cast<double>(lfLeftMotor), 1.5));
            mCachedRumble.wLeftMotorSpeed  = static_cast<u16>(lfLeftMotor * KF_MOTOR_SPEED_MAX);
            mCachedRumble.wRightMotorSpeed = static_cast<u16>(lfRightMotor * KF_MOTOR_SPEED_MAX);
            luResult = XInputSetState(mePort, &mCachedRumble);
        }

        if (luResult != ERROR_SUCCESS)
        {
            mCachedRumble.wRightMotorSpeed = luPreviousLeftMotorSpeed;
            mCachedRumble.wLeftMotorSpeed  = luPreviousLeftMotorSpeed;
        }
    }

    // ============================================================================
    // BindToPort @0x828DC8E8. Binds to a physical port; for a wheel (leType == 2) primes the
    // XInput FF effect inside a 2-second timeout retry loop. Returns false on an invalid port.
    // ============================================================================
    bool DeviceX360Pad::BindToPort(u32 luPort, Device::EType leType)
    {
        // 0x828DC8FC..0x828DC90C: the range test is a bool (subfic / subfe / clrlwi r29), named by the assert's
        // text (string at 0x820F94C4).
        bool lbValidPort = luPort <= KU_VALID_PORT_MAX;
        CGS_ASSERT_AT(lbValidPort, "lbValidPort", CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 1121);           // line 1121
        if (!lbValidPort)
            return false;

        mePort      = static_cast<Manager::EInputPort>(luPort);   // stw a2, 0xF0
        meType      = leType;                      // stw a3, 0x04
        mbIsConnected = true;                        // stb 1, 0x10

        if (leType == Device::E_WHEEL_DEVICE_TYPE)
        {
            const u32 luStartTime = GetTickCount();
            s32 liResult;

            // Reset the wheel until it answers or the two-second window (cmplwi 0x7D0 at 0x828DC988) closes;
            // the timeout test comes before the result test (0x828DC980..0x828DC994).
            do
            {
                liResult = XInputFFResetDevice(mePort, NULL);
                if (GetTickCount() - luStartTime > KU_FF_TIMEOUT_MS)
                    return true;
            } while (liResult != 0);

            // The device gain (a float-to-int cast: fctiwz at 0x828DC9B4) and the motors; both asserts stream
            // the status code after the text at 0x820F94B4 ("Wheel Error ").
            liResult = XInputFFSetDeviceGain(mePort, static_cast<s32>(mfGain * KF_GAIN_SCALE), NULL);
            CGS_ASSERT_STREAM_AT(liResult == 0, "Wheel Error " << liResult, CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 1155);   // line 1155

            liResult = XInputFFEnableMotors(mePort, TRUE, NULL);
            CGS_ASSERT_STREAM_AT(liResult == 0, "Wheel Error " << liResult, CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 1159);   // line 1159

            // Load the spring effect, retrying while the device answers ERROR_TIMEOUT (cmpwi 0x5B4 at
            // 0x828DCAA0) inside the same window.
            do
            {
                liResult = XInputFFSetEffect(mePort, &mFFEffect, 1, NULL);
                if (GetTickCount() - luStartTime > KU_FF_TIMEOUT_MS)
                    return true;
            } while (liResult == ERROR_TIMEOUT);

            // Start effect 1 solo (the {1, 3} pair stored at 0x828DCAB4 / 0x828DCAC4).
            XINPUT_FF_EFFECT_OPERATION lEffectOperation;
            lEffectOperation.EffectIndex = 1;
            lEffectOperation.Operation   = XINPUT_FFOPERATION_SOLO;
            liResult = XInputFFEffectOperation(mePort, &lEffectOperation, 1, 1, NULL);
            CGS_ASSERT_STREAM_AT(liResult == 0, "Wheel Error " << liResult, CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 1185);   // line 1185
        }
        return true;
    }

    // ============================================================================
    // Update @0x828E7AB0. Per-frame: validate connection, latch the XINPUT button bits into the
    // control floats, deadzone-map the triggers and thumbsticks, copy current->prev button states
    // and recompute the current button bytes, then (for a wheel) push the FF effect.
    //
    // The decompiler's a6..a12 doubles are FP register-spill artifacts (DeadzoneAxis takes one
    // float); the real parameters are (lbConnected, lePort, leType, lpState).
    // ============================================================================
    void DeviceX360Pad::Update(bool lbConnected, s32 lePort, Device::EType leType, const XINPUT_STATE* lpState)
    {
        CGS_ASSERT_AT(lbConnected, "lbConnected", CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 754);                          // line 754
        CGS_ASSERT_AT(IsConnected(), "IsConnected()", CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 755);                      // line 755
        CGS_ASSERT_AT(mePort == lePort, "mePort == lePort", CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 756);                // line 756
        CGS_ASSERT_AT(meType == leType, "meType == leType", CGS_ARTIST_CGSINPUTDEVICEX360PAD_FILE, 757);                // line 757

        // The 14 digital controls, one statement each (0x828E7B90..0x828E7D2C: a reload of wButtons, an
        // rlwinm mask and a pair of stfs per control). 1.0f is 0x82001C98 and 0.0f 0x82001CC0.
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_UP)
            mafButtonValues[0] = 1.0f;   // 0x4C
        else
            mafButtonValues[0] = 0.0f;
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN)
            mafButtonValues[1] = 1.0f;   // 0x50
        else
            mafButtonValues[1] = 0.0f;
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT)
            mafButtonValues[2] = 1.0f;   // 0x54
        else
            mafButtonValues[2] = 0.0f;
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT)
            mafButtonValues[3] = 1.0f;   // 0x58
        else
            mafButtonValues[3] = 0.0f;
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_START)
            mafButtonValues[4] = 1.0f;   // 0x5C
        else
            mafButtonValues[4] = 0.0f;
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_BACK)
            mafButtonValues[5] = 1.0f;   // 0x60
        else
            mafButtonValues[5] = 0.0f;
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_LEFT_THUMB)
            mafButtonValues[6] = 1.0f;   // 0x64
        else
            mafButtonValues[6] = 0.0f;
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_RIGHT_THUMB)
            mafButtonValues[7] = 1.0f;   // 0x68
        else
            mafButtonValues[7] = 0.0f;
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_A)
            mafButtonValues[8] = 1.0f;   // 0x6C
        else
            mafButtonValues[8] = 0.0f;
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_B)
            mafButtonValues[9] = 1.0f;   // 0x70
        else
            mafButtonValues[9] = 0.0f;
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_X)
            mafButtonValues[10] = 1.0f;   // 0x74
        else
            mafButtonValues[10] = 0.0f;
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_Y)
            mafButtonValues[11] = 1.0f;   // 0x78
        else
            mafButtonValues[11] = 0.0f;
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER)
            mafButtonValues[12] = 1.0f;   // 0x7C
        else
            mafButtonValues[12] = 0.0f;
        if (lpState->Gamepad.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER)
            mafButtonValues[13] = 1.0f;   // 0x80
        else
            mafButtonValues[13] = 0.0f;

        // Trigger bytes scale by 1/255 (0x82010C1C), clamp to the stick range and remap [inner, outer] to
        // [0, 1] (0x828E7D40..0x828E7DD4 wheel arm, 0x828E7E94..0x828E7F28 pad arm).
        if (meType == Device::E_WHEEL_DEVICE_TYPE)
        {
            f32 lfLeftTrigger = static_cast<f32>(lpState->Gamepad.bLeftTrigger) * 0.0039215689f;   // 0x82010C1C
            if (lfLeftTrigger > mfTriggerActivezoneThreshold)
                lfLeftTrigger = mfTriggerActivezoneThreshold;
            lfLeftTrigger -= mfTriggerDeadzoneThreshold;
            if (lfLeftTrigger < 0.0f)
                lfLeftTrigger = 0.0f;
            else
                lfLeftTrigger = (1.0f / (mfTriggerActivezoneThreshold - mfTriggerDeadzoneThreshold)) * lfLeftTrigger;
            mafButtonValues[25] = lfLeftTrigger;   // 0xB0

            f32 lfRightTrigger = static_cast<f32>(lpState->Gamepad.bRightTrigger) * 0.0039215689f;   // 0x82010C1C
            if (lfRightTrigger > mfTriggerActivezoneThreshold)
                lfRightTrigger = mfTriggerActivezoneThreshold;
            lfRightTrigger -= mfTriggerDeadzoneThreshold;
            if (lfRightTrigger < 0.0f)
                lfRightTrigger = 0.0f;
            else
                lfRightTrigger = (1.0f / (mfTriggerActivezoneThreshold - mfTriggerDeadzoneThreshold)) * lfRightTrigger;
            mafButtonValues[24] = lfRightTrigger;  // 0xAC

            mafAxisValues[5] = mafButtonValues[24] - mafButtonValues[25];                     // 0xD0

            // Steering: the signed thumb value scales by 1/32767 (positive, 0x820AA8F8) or 1/32768 (negative,
            // 0x820ADBE8) and clamps to [0, 1] or [-1, 0] (-1.0f is 0x820037C8). The inactive half of the
            // control pair takes the stale axis value read at 0x828E7DE8, as the asm does.
            const s16 lsThumbLX = lpState->Gamepad.sThumbLX;
            if (lsThumbLX > 0)
            {
                mafButtonValues[27] = mafAxisValues[0];                                   // 0xB8
                mafButtonValues[26] = 0.0f;                                               // 0xB4
                mafAxisValues[4] = rw::math::fpu::Clamp(static_cast<f32>(lsThumbLX) * 0.000030518509f, 0.0f, 1.0f);    // 0xCC; 1/32767 is 0x820AA8F8
            }
            else
            {
                mafButtonValues[26] = -mafAxisValues[0];                                  // 0xB4
                mafButtonValues[27] = 0.0f;                                               // 0xB8
                mafAxisValues[4] = rw::math::fpu::Clamp(static_cast<f32>(lsThumbLX) * 0.000030517578f, -1.0f, 0.0f);   // 0xCC; 1/32768 is 0x820ADBE8
            }
            mafAxisValues[0] = 0.0f;     // 0xBC
            mafButtonValues[14]  = 0.0f;     // 0x84
            mafButtonValues[15]  = 0.0f;     // 0x88
            mafButtonValues[19]  = 0.0f;     // 0x98
            mafButtonValues[18]  = 0.0f;     // 0x94
        }
        else
        {
            f32 lfLeftTrigger = static_cast<f32>(lpState->Gamepad.bLeftTrigger) * 0.0039215689f;   // 0x82010C1C
            if (lfLeftTrigger > mfTriggerActivezoneThreshold)
                lfLeftTrigger = mfTriggerActivezoneThreshold;
            lfLeftTrigger -= mfTriggerDeadzoneThreshold;
            if (lfLeftTrigger < 0.0f)
                lfLeftTrigger = 0.0f;
            else
                lfLeftTrigger = (1.0f / (mfTriggerActivezoneThreshold - mfTriggerDeadzoneThreshold)) * lfLeftTrigger;
            mafButtonValues[14] = lfLeftTrigger;   // 0x84

            f32 lfRightTrigger = static_cast<f32>(lpState->Gamepad.bRightTrigger) * 0.0039215689f;   // 0x82010C1C
            if (lfRightTrigger > mfTriggerActivezoneThreshold)
                lfRightTrigger = mfTriggerActivezoneThreshold;
            lfRightTrigger -= mfTriggerDeadzoneThreshold;
            if (lfRightTrigger < 0.0f)
                lfRightTrigger = 0.0f;
            else
                lfRightTrigger = (1.0f / (mfTriggerActivezoneThreshold - mfTriggerDeadzoneThreshold)) * lfRightTrigger;
            mafButtonValues[15] = lfRightTrigger;  // 0x88

            // Left stick X through DeadzoneAxis (0x828E7F2C..0x828E7FA4): 1/32767 positive, 1/32768 negative.
            const s16 lsThumbLX = lpState->Gamepad.sThumbLX;
            f32 lfAxis;
            if (lsThumbLX > 0)
            {
                lfAxis = DeadzoneAxis(static_cast<f32>(lsThumbLX) * 0.000030518509f);   // 0x820AA8F8
                mafButtonValues[18] = 0.0f;      // 0x94
                mafButtonValues[19] = lfAxis;    // 0x98
            }
            else
            {
                lfAxis = DeadzoneAxis(static_cast<f32>(lsThumbLX) * 0.000030517578f);   // 0x820ADBE8
                mafButtonValues[19] = 0.0f;      // 0x98
                mafButtonValues[18] = -lfAxis;   // 0x94
            }
            mafAxisValues[0] = lfAxis;   // 0xBC
            mafAxisValues[5] = 0.0f;     // 0xD0
            mafAxisValues[4] = 0.0f;     // 0xCC
            mafButtonValues[25]  = 0.0f;     // 0xB0
            mafButtonValues[24]  = 0.0f;     // 0xAC
            mafButtonValues[27]  = 0.0f;     // 0xB8
            mafButtonValues[26]  = 0.0f;     // 0xB4
        }

        // The other three thumb axes always go through DeadzoneAxis, one block each (0x828E7FC0..0x828E80EC).
        const s16 lsThumbLY = lpState->Gamepad.sThumbLY;
        f32 lfAxisLY;
        if (lsThumbLY > 0)
        {
            lfAxisLY = DeadzoneAxis(static_cast<f32>(lsThumbLY) * 0.000030518509f);     // 0x820AA8F8
            mafButtonValues[17] = 0.0f;      // 0x90
            mafButtonValues[16] = lfAxisLY;  // 0x8C
        }
        else
        {
            lfAxisLY = DeadzoneAxis(static_cast<f32>(lsThumbLY) * 0.000030517578f);     // 0x820ADBE8
            mafButtonValues[16] = 0.0f;      // 0x8C
            mafButtonValues[17] = -lfAxisLY; // 0x90
        }
        mafAxisValues[1] = lfAxisLY;     // 0xC0

        const s16 lsThumbRX = lpState->Gamepad.sThumbRX;
        f32 lfAxisRX;
        if (lsThumbRX > 0)
        {
            lfAxisRX = DeadzoneAxis(static_cast<f32>(lsThumbRX) * 0.000030518509f);     // 0x820AA8F8
            mafButtonValues[22] = 0.0f;      // 0xA4
            mafButtonValues[23] = lfAxisRX;  // 0xA8
        }
        else
        {
            lfAxisRX = DeadzoneAxis(static_cast<f32>(lsThumbRX) * 0.000030517578f);     // 0x820ADBE8
            mafButtonValues[23] = 0.0f;      // 0xA8
            mafButtonValues[22] = -lfAxisRX; // 0xA4
        }
        mafAxisValues[2] = lfAxisRX;     // 0xC4

        const s16 lsThumbRY = lpState->Gamepad.sThumbRY;
        f32 lfAxisRY;
        if (lsThumbRY > 0)
        {
            lfAxisRY = DeadzoneAxis(static_cast<f32>(lsThumbRY) * 0.000030518509f);     // 0x820AA8F8
            mafButtonValues[21] = 0.0f;      // 0xA0
            mafButtonValues[20] = lfAxisRY;  // 0x9C
        }
        else
        {
            lfAxisRY = DeadzoneAxis(static_cast<f32>(lsThumbRY) * 0.000030517578f);     // 0x820ADBE8
            mafButtonValues[20] = 0.0f;      // 0x9C
            mafButtonValues[21] = -lfAxisRY; // 0xA0
        }
        mafAxisValues[3] = lfAxisRY;     // 0xC8

        // Previous / current button bytes (0x828E80FC..0x828E8130): a control above the threshold is down.
        for (u32 i = 0; i < KU_NUMBER_OF_BUTTONS; ++i)
        {
            mabPreviouslyPressedButtons[i] = mabCurrentlyPressedButtons[i];
            if (mafButtonValues[i] > mfButtonThreshold)
                mabCurrentlyPressedButtons[i] = true;
            else
                mabCurrentlyPressedButtons[i] = false;
        }

        // Wheel force feedback (0x828E8134..0x828E81EC): while the spring overlapped is not pending, centre
        // the spring on the clamped Y rumble and set both coefficients from the X rumble.
        if (meType == Device::E_WHEEL_DEVICE_TYPE && mFFOverlappedSpring.InternalLow != ERROR_IO_PENDING)
        {
            if (mbHasRumble)
            {
                mFFEffect.ConditionForce[0].CenterOffset = 0;                         // 0x178
                mFFEffect.ConditionForce[0].NegativeCoefficient =
                    mFFEffect.ConditionForce[0].PositiveCoefficient = static_cast<s32>(KF_FF_MAGNITUDE_SCALE);   // 0x82F34740
            }
            else
            {
                mFFEffect.ConditionForce[0].CenterOffset = static_cast<s32>(
                    rw::math::fpu::Clamp(mWheelFFSpring.mfOffset * -200.0f, -100.0f, 100.0f));      // -200.0f 0x820FA3F8, -100.0f 0x82057DD8, 100.0f 0x820049E0
                mFFEffect.ConditionForce[0].NegativeCoefficient =
                    mFFEffect.ConditionForce[0].PositiveCoefficient = static_cast<s32>(mWheelFFSpring.mfStrength * KF_FF_MAGNITUDE_SCALE);   // 0x82F34740
            }
            XInputFFUpdateEffect(mePort, &mFFEffect,
                                 XINPUT_FFFLAG_EFFECT | XINPUT_FFFLAG_ENVELOPE | XINPUT_FFFLAG_PARAMETERS | XINPUT_FFAXIS_X,   // 0x704 (0x828E81D8)
                                 &mFFOverlappedSpring);
        }
    }
}
