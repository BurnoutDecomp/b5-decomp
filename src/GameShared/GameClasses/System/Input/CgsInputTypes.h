#pragma once

// Input-system result enums. Recovered from the DecFIGS DWARF (CgsInputTypes.h).
#include "types.hpp"

namespace CgsInput
{
    // Number of physical controller pads the input system supports. The pad-index asserts in the
    // input IO accessors + the controller bridges check ports against this (X360 GetPadInfo asserts
    // `iPort < 4`; GetPadInfoForPlayer0 asserts `miPlayer0ControllerPort <= CgsInput::KU_NUMBER_OF_PADS`).
    const u32 KU_NUMBER_OF_PADS = 4;

    enum EBindResult : s32
    {
        E_BINDRESULTOK                 = 0,
        E_BINDRESULTPLAYERALREADYBOUND = 1,
        E_BINDRESULTPORTALREADYBOUND   = 2,
        E_BINDRESULTINVALIDPLAYER      = 3,
        E_BINDRESULTINVALIDPORT        = 4
    };

    enum EUnbindResult : s32
    {
        E_UNBINDRESULTOK            = 0,
        E_UNBINDRESULTINVALIDPLAYER = 1,
        E_UNBINDRESULTPLAYERNOTBOUND = 2
    };

    namespace InputIO
    {
        // CgsInputModuleIO.h -- one action's game-id slots (four signed bytes).
        struct ActionMapping
        {
            // DWARF CgsInputModuleIO.h:413: every slot unmapped. InputPads::Construct runs it per
            // action (PS3 0xCFCE04; ARTIST fuses the rows into one 0x70-byte loop, 0x828EFB2C).
            void Construct()
            {
                for (u32 i = 0; i < 4; ++i)
                {
                    maiGameIds[i] = -1;
                }
            }

            s8 maiGameIds[4];
        };

        // CgsInputModuleIO.h -- the pad-mapping request record carried by the
        // post-world buffer's EventQueue<PadMapping, 4>. The record is 116 bytes (0x74): the
        // AddEvent element stride (`li r5, 0x74` into memcpy, `mulli r11, r11, 0x74`).
        // PostWorldInputBuffer::PostMappingRequest builds it as the target port word followed
        // by a 0x70-byte copy of the caller's mapping table, so this build carries 28
        // ActionMappings (the original header's [34] is the other platform's table).
        class PadMapping
        {
        public:
            static const s32 KI_NUM_ACTION_MAPPINGS = 28;

            s32           miPortId;                            // +0x00 (-1 == every pad)
            ActionMapping maMapping[KI_NUM_ACTION_MAPPINGS];   // +0x04 .. +0x74
        };
    }

    // DWARF CgsInputDevice.h:45 `struct Device`: the base of every input device. It owns the type and the wheel
    // force-feedback spring (h:104 / h:105) and nests the type enum and the spring record. DevicePS3Pad derives
    // from it (CgsInputDevicePS3Pad.h), and the X360 pad lays its +0x04 / +0x08 words out the same way
    // (DeviceX360Pad::Update reads meType at +4 and the spring pair at +8 / +0xC).
    struct Device
    {
        // CgsInput::Device::EType -- DWARF CgsInputDevice.h:48 (verbatim). The type a device is bound with: the
        // XInput SubType the X360 ManagerX360 scan reads (XINPUT_DEVSUBTYPE_GAMEPAD 1, _WHEEL 2) and the
        // `cmpwi r11, 2` wheel test of DeviceX360Pad::Update / SetRumble and InputPads::UpdatePadRumble.
        enum EType : s32
        {
            E_NO_DEVICE_TYPE    = 0,
            E_PAD_DEVICE_TYPE   = 1,
            E_WHEEL_DEVICE_TYPE = 2,
            E_NUM_DEVICE_TYPES  = 3
        };

        // CgsInput::Device::WheelFFSpring -- DWARF CgsInputDevice.h:57: two f32 (mfStrength, mfOffset), 8 bytes. The
        // post-world input pass copies it out of the vehicle output interface (PostWorldInputBuffer::Set/GetWheelFFSpring
        // X360 0x823B0F80 / 0x828E6C80 move exactly two 32-bit words; the producer VehiclePhysics::UpdateDriving
        // writes them with `stfs` at this+0x13D0 / +0x13D4) and republishes it for the rumble/force-feedback driver.
        struct WheelFFSpring
        {
            f32 mfStrength;   // +0x00  DWARF CgsInputDevice.h:59
            f32 mfOffset;     // +0x04  DWARF CgsInputDevice.h:60

            // DWARF CgsInputDevice.h:63; inlined by PostWorldInputBuffer::Construct (DecFIGS CgsInputModuleIO.cpp:91
            // call list) and the race-car output buffer's Construct.
            void Construct()
            {
                mfStrength = 0.0f;
                mfOffset   = 0.0f;
            }
        };

        // DWARF CgsInputDevice.h:100: a plain copy of the spring record into the device (the two-word lwz / stw pair
        // UpdatePadRumble emits at 0x828EFF44..0x828EFF50).
        void SetWheelFFSpring(const WheelFFSpring& lSpring) { mWheelFFSpring = lSpring; }

    protected:
        EType         meType;            // DWARF h:104
        WheelFFSpring mWheelFFSpring;    // DWARF h:105
    };

    // CgsInput::EPadAxis -- DWARF CgsInputDevicePS3Pad.h:84 names the enumerators (E_PADAXIS_FIRST, E_PADAXIS_0_X,
    // E_PADAXIS_0_Y, E_PADAXIS_1_X, E_PADAXIS_1_Y, ..., E_WHEELAXIS_STEERING, E_WHEELAXIS_PEDALS, E_PADAXIS_COUNT).
    // The DWARF build is the PS3 one: it keeps four sensor axes at 4..7 and the wheel axes at 8 / 9 (count 10). The X360
    // pad record holds six axes (DeviceX360Pad's six-word axis table, the six-axis loop of InputPads::FillRawData
    // 0x828E7350 `cmpwi r31,6`), and the controller bridges read the steering and pedal axes at +0x10 / +0x14
    // (GameBridgeControllerToX.cpp: BridgeControllerToWorld 0x823CD890), so on this build they sit at 4 and 5.
    // PROVISIONAL VALUES: the enumerator names are DWARF's; the numbers follow ARTIST's record offsets.
    enum EPadAxis
    {
        E_PADAXIS_FIRST      = 0,
        E_PADAXIS_0_X        = 0,
        E_PADAXIS_0_Y        = 1,
        E_PADAXIS_1_X        = 2,
        E_PADAXIS_1_Y        = 3,
        E_WHEELAXIS_STEERING = 4,
        E_WHEELAXIS_PEDALS   = 5,
        E_PADAXIS_COUNT      = 6
    };
}
