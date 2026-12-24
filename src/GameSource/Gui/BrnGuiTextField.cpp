// ===================================================================================
// BrnGui::TextField  -- implementation
//   class:BrnGui::TextField
//
//   SetColour  @0x82481E48
//   operator=  @0x824470F0 is the implicit member-wise one
//
// Reconstructed store-for-store from the X360 pseudocode/asm. Member access is by name.
// TextField derives from CgsGui::GuiComponent (see BrnGuiTextField.h); its base name
// region + own members are what the X360 byte-copy at this+0x04 reproduces.
// ===================================================================================
#include "GameSource/Gui/BrnGuiTextField.h"


namespace BrnGui
{
    // @0x82481E48
    void TextField::SetColour(u32 luColour)
    {
        // Store the colour word (X360 stw r6, 0x8C(r31)).
        muTextColour = luColour;

        // Format the colour as an unsigned decimal string into the colour buffer. The X360
        // passes 15 as the SPrintf length (one less than the 16-byte buffer) and the format
        // string "%u" (CgsCore::SPrintf @ this+0x94).
        CgsCore::SPrintf(macColour, KU_MAX_COLOUR_LEN - 1, "%u", luColour);

        // Clear the buffer's final byte (X360 stb r11=0, 0xA3(r31)) and flag the field as
        // using a colour (X360 stb r10=1, 0x124(r31)).
        macColour[KU_MAX_COLOUR_LEN - 1] = 0;
        mbUseColour                      = true;
    }
}
