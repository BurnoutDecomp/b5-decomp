// ============================================================================
// CgsInput::ManagerX360 -- the Xbox 360 input manager. Reconstructed from
// BURNOUT_X360_ARTIST.XEX (asm authoritative; no DecFIGS DWARF for this X360-only class).
//
// The existing exported methods here are UpdateConnectedDevices (@0x828DC480), BindToPort
// (@0x828E7718) and UnbindFromPort (@0x828E7808); Update is recovered at @0x828F0028. The
// manager reset methods wrap the stores inlined in InputPads::InitializePads/Destruct.
// ============================================================================

#include "GameShared/GameClasses/System/Input/Devices/X360/CgsInputManagerX360.h"
#include "GameShared/GameClasses/System/Input/Devices/X360/CgsInputDeviceX360Pad.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"

// ARTIST's file string for this source's asserts (0x820F9360).
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\input\\Devices/X360/CgsInputManagerX360.cpp"

namespace CgsInput
{
    // The lifecycle stores are inlined in InputPads::InitializePads @0x828E7238
    // and InputPads::Destruct @0x828EFBF0; ARTIST has no separate ManagerX360 constructor or
    // destructor call, so Construct and Destruct are both inline in the header.

    // DWARF CgsInputManagerPS3.cpp:303. ARTIST has no out-of-line copy: InputPads::Update inlines it, with this assert
    // (0x828F86DC: `li r5,0xD1`, message 0x820F9320, file string 0x820F9360 = this file's spelling above).
    CgsInput::Device::EType ManagerX360::GetConnectedDeviceType(Manager::EInputPort lePort)
    {
        CGS_ASSERT_AT((lePort >= E_INPUTPORT_FIRST) && (lePort < E_INPUTPORT_COUNT), "(lePort >= E_INPUTPORT_FIRST) && (lePort < E_INPUTPORT_COUNT)", CGS_ARTIST_FILE, 209);
        return maDevices[lePort].meDeviceType;
    }

    // ============================================================================
    // UpdateConnectedDevices @0x828DC480. Poll each of the four XInput slots. On a failed
    // XInputGetState the slot is cleared. On success: if the slot is already connected (or the
    // capabilities query fails) the existing sub-type is kept; otherwise the freshly-resolved
    // SubType (1 gamepad / 2 wheel) is latched. Any connected slot re-latches its raw state into
    // the record; every other outcome clears both the connected flag and the device type.
    // ============================================================================
    void ManagerX360::UpdateConnectedDevices()
    {
        // ARTIST 0x828DC480: a failed poll clears the slot (0x828DC554 conn, 0x828DC558 type); a slot that is already connected,
        // or whose capabilities query fails, keeps its type only when it has one and the result is 0, else it is cleared
        // (0x828DC52C..0x828DC53C, branch to the clear at 0x828DC4F4); an unknown sub-type stores the type, then clears
        // (0x828DC4F0 / 0x828DC4F4), and every cleared slot ends on the shared type store at 0x828DC558. The port counter
        // compares signed (cmpwi r29,4 at 0x828DC564). X360-only: no DWARF entry; the locals follow the PS3 sibling's
        // liIndex (CgsInputManagerPS3.cpp:443) and the XInput scratch records ARTIST keeps at r1+0x50 / r1+0x60.
        // Measured 26.9 against 0x828DC480: the CFG and the store sequence match, ARTIST's slot pointer base (r31 = the record,
        // r30 = its connected byte) does not (ours bases both on the connected byte); the lrDevice reference this body once
        // carried (40.7) is no DWARF-listed local and is gone.
        for (s32 liIndex = 0; liIndex < static_cast<s32>(KU_NUMBER_OF_INPUT_PORTS); ++liIndex)
        {
            XINPUT_STATE lState;
            u32 luResult = XInputGetState(liIndex, &lState);
            if (luResult == 0)
            {
                XINPUT_CAPABILITIES lCaps;
                if (maDevices[liIndex].mbConnected ||
                    (luResult = XInputGetCapabilities(liIndex, XINPUT_FLAG_GAMEPAD, &lCaps)) != 0)
                {
                    if (maDevices[liIndex].meDeviceType != Device::E_NO_DEVICE_TYPE && luResult == 0)
                    {
                        maDevices[liIndex].mbConnected = 1;
                        XInputGetState(liIndex, &maDevices[liIndex].mState);
                        continue;
                    }
                }
                else
                {
                    // The two sub-type compares are signed (cmpwi 1 / cmpwi 2 at 0x828DC4E0 / 0x828DC4E8).
                    switch (lCaps.SubType)
                    {
                    case XINPUT_DEVSUBTYPE_GAMEPAD:
                        maDevices[liIndex].meDeviceType = Device::E_PAD_DEVICE_TYPE;
                        maDevices[liIndex].mbConnected  = 1;
                        XInputGetState(liIndex, &maDevices[liIndex].mState);
                        continue;
                    case XINPUT_DEVSUBTYPE_WHEEL:
                        maDevices[liIndex].meDeviceType = Device::E_WHEEL_DEVICE_TYPE;
                        maDevices[liIndex].mbConnected  = 1;
                        XInputGetState(liIndex, &maDevices[liIndex].mState);
                        continue;
                    default:
                        maDevices[liIndex].meDeviceType = Device::E_NO_DEVICE_TYPE;   // 0x828DC4F0
                        break;
                    }
                }
                maDevices[liIndex].mbConnected = 0;                                 // 0x828DC4F4
            }
            else
            {
                maDevices[liIndex].mbConnected = 0;                                 // 0x828DC554
            }
            maDevices[liIndex].meDeviceType = Device::E_NO_DEVICE_TYPE;               // 0x828DC558
        }
    }

    // ============================================================================
    // Update @0x828F0028. The native loop walks the bound-pad pointer table, then uses each
    // non-null pad's stored port (+0xF0) to select the slot record. It calls DeviceX360Pad::Update
    // with the slot's connected flag, saved port, type and state pointer in that order.
    // ============================================================================
    void ManagerX360::Update()
    {
        for (s32 liIndex = 0; liIndex < static_cast<s32>(KU_NUMBER_OF_INPUT_PORTS); ++liIndex)
        {
            if (mapBoundPads[liIndex] != 0)
            {
                const Manager::EInputPort lePort = mapBoundPads[liIndex]->GetPort();
                mapBoundPads[liIndex]->Update(maDevices[lePort].mbConnected,
                                              lePort,
                                              maDevices[lePort].meDeviceType,
                                              &maDevices[lePort].mState);
            }
        }
    }
















































































































































    // ============================================================================
    // BindToPort @0x828E7718. Bind port lePort to physical pad lpPad. Returns true (and binds)
    // only when the slot record has a resolved device type; false otherwise.
    // ============================================================================
    bool ManagerX360::BindToPort(DeviceX360Pad* lpPad, Manager::EInputPort lePort)
    {
        CGS_ASSERT_AT(lpPad, "lpPad", CGS_ARTIST_FILE, 288);
        CGS_ASSERT_AT((lePort >= E_INPUTPORT_FIRST) && (lePort < E_INPUTPORT_COUNT), "(lePort >= E_INPUTPORT_FIRST) && (lePort < E_INPUTPORT_COUNT)", CGS_ARTIST_FILE, 289);
        CGS_ASSERT_AT(mapBoundPads[lePort] == 0, "mapBoundPads[lePort] == NULL", CGS_ARTIST_FILE, 290);

        if (maDevices[lePort].meDeviceType == Device::E_NO_DEVICE_TYPE)
            return false;

        mapBoundPads[lePort] = lpPad;                                    // stwx lpPad, mapBoundPads[lePort]
        ++miNumBoundPads;                                                // ++*(this+0x70)
        lpPad->BindToPort(lePort, maDevices[lePort].meDeviceType);       // pad.BindToPort(lePort, subType)
        return true;
    }


















    // ============================================================================
    // UnbindFromPort @0x828E7808. Unbind port lePort from lpPad: clear the pad's connected flag
    // and bound-port (two inlined writes into the pad's private members), clear the bound-pad
    // table slot, and decrement the bound count.
    // ============================================================================
    void ManagerX360::UnbindFromPort(DeviceX360Pad* lpPad, Manager::EInputPort lePort)
    {
        CGS_ASSERT_AT(lpPad, "lpPad", CGS_ARTIST_FILE, 325);
        CGS_ASSERT_AT((lePort >= E_INPUTPORT_FIRST) && (lePort < E_INPUTPORT_COUNT), "(lePort >= E_INPUTPORT_FIRST) && (lePort < E_INPUTPORT_COUNT)", CGS_ARTIST_FILE, 326);
        CGS_ASSERT_AT(mapBoundPads[lePort] == lpPad, "mapBoundPads[lePort] == lpPad", CGS_ARTIST_FILE, 327);

        lpPad->mbIsConnected = 0;             // *(lpPad+0x10) = 0
        lpPad->mePort      = Manager::E_INPUTPORT_INVALID;   // *(lpPad+0xF0) = -1
        mapBoundPads[lePort] = 0;     // v4[lePort+24] = 0
        --miNumBoundPads;                   // --*(this+0x70)
    }
}

#undef CGS_ARTIST_FILE
