// ===================================================================================
// BrnGui::ButtonIconComponent  -- implementation
//   class:BrnGui::ButtonIconComponent
//
// Construct  @ 0x824E20E8
// SetButton  @ 0x824E2138
//   Control flow and stores reconstructed store-for-store from the X360 pseudocode/asm.
//
// The two identifier tables below are private class statics (DWARF: maButtonIdentifiers
// @ BrnButtonIcon.cpp:28, maStateIdentifiers @ :48, both `const const char *[16]`), read out of
// the image: maButtonIdentifiers at 0x8206B790 (16 pointers), maStateIdentifiers at 0x8206B7D0
// ("Active", "Highlighted", "Pressed", "Unselectable", then twelve zero words).
// ===================================================================================
// ARTIST 0x82CD0EE8..0x82CD0EFC.
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"
#include "GameSource/Gui/Flow/Shared/Components/BrnButtonIcon.h"

namespace BrnGui
{
    // off_8206B790 -- glyph identifier per pad button (DWARF BrnButtonIcon.cpp:28). [0]="up" is
    // asm-attested; the table is read out of the image (0x8206B790, 16 pointers) and agrees with the
    // frame labels of the B5ControllerButtons Apt clip, in enum order.
    const char* const ButtonIconComponent::maButtonIdentifiers[16] =
    {
        "up",         // E_PADBUTTON_UP
        "down",       // E_PADBUTTON_DOWN
        "left",       // E_PADBUTTON_LEFT
        "right",      // E_PADBUTTON_RIGHT
        "select",     // E_PADBUTTON_SELECT
        "back",       // E_PADBUTTON_BACK
        "option0",    // E_PADBUTTON_OPTION0
        "option1",    // E_PADBUTTON_OPTION1
        "lshoulder",  // E_PADBUTTON_LSHOULDER
        "rshoulder",  // E_PADBUTTON_RSHOULDER
        "ltrigger",   // E_PADBUTTON_LTRIGGER
        "rtrigger",   // E_PADBUTTON_RTRIGGER
        "start",      // E_PADBUTTON_START
        "lthumb",     // E_PADBUTTON_LTHUMB
        "rthumb",     // E_PADBUTTON_RTHUMB
        "invisible",  // E_PADBUTTON_INVISIBLE
    };

    // off_8206B7D0 -- visual-state identifier (DWARF BrnButtonIcon.cpp:48, `const char *[16]`). Read out of
    // the image: 0x8206B7D0 holds "Active", "Highlighted", "Pressed", "Unselectable" and then twelve zero
    // words (the rest of the 16 slots). The earlier tree carried "" for [1..3] as placeholders.
    const char* const ButtonIconComponent::maStateIdentifiers[16] =
    {
        "Active",        // E_PADBUTTON_STATE_ACTIVE
        "Highlighted",   // E_PADBUTTON_STATE_HIGLIGHTED
        "Pressed",       // E_PADBUTTON_STATE_PRESSED
        "Unselectable",  // E_PADBUTTON_STATE_UNSELECTABLE
    };

    // @ 0x824E20E8
    void ButtonIconComponent::Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                                        const char* lpacParentName)
    {
        // bl CgsGui__GuiComponent__Construct
        CgsGui::GuiComponent::Construct(lpacName, lpStateInterface, lpacParentName);

        meButton = E_PADBUTTON_INVISIBLE;  // li r10, 0xF ; stw r10, 0x8C(r31)

        // AddOutputAptViewState(this, "apt_button", &unk_820046A7, 0) -- the invisible glyph is the
        // empty string (0x820046A7 is the terminator of "%s"), not the table's "invisible" slot [15].
        AddOutputAptViewState("apt_button", "", false);
    }

    // @ 0x824E2138
    void ButtonIconComponent::SetButton(EPadButton leButton, EPadButtonState leState)
    {
        meButton = leButton;  // stw r11, 0x8C(r31)

        // AddOutputAptViewState(this, "apt_button", off_8206B790[button], 0)
        AddOutputAptViewState("apt_button", maButtonIdentifiers[leButton], false);

        // AddOutputAptViewState(this, "apt_state", off_8206B7D0[state], 0)
        AddOutputAptViewState("apt_state", maStateIdentifiers[leState], false);
    }
}
