#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiPopupResource.h"

// CgsGui::GuiPopupResource -- the load-time relocation pair for the Popups.pup table.
//
// FixUp rebases the table pointer by the load base, then walks miPopupCount entries and
// rebases each record pointer. FixDown is the exact inverse, entries first and the table
// pointer last (the entries are read through the still-rebased table).
//
// The console steps the table with a 4-byte stride (its pointer width). The shipped
// POPUPS.PUP is transcoded to 8-byte slots, so the stride here is the host pointer stride,
// written as an array subscript on the real member type -- the same treatment as
// GuiHudMessageResource::FixUp.

namespace CgsGui
{
    GuiPopupResource* GuiPopupResource::FixUp(uint32_t luBaseAddress)
    {
        // The stored value is a serialised offset, not yet a pointer: the 32-bit slot is rebased with plain integer
        // arithmetic (ARTIST 0x8284BC38, exact), hence the pointer / integer conversions.
        mppPopupData = reinterpret_cast<GuiPopup**>(
            reinterpret_cast<uintptr_t>(mppPopupData) + luBaseAddress);

        for (s32 liPopupIter = 0; liPopupIter < miPopupCount; ++liPopupIter)
        {
            // Each record pointer is a serialised offset too: the same conversion (ARTIST 0x8284BC38, exact).
            mppPopupData[liPopupIter] = reinterpret_cast<GuiPopup*>(
                reinterpret_cast<uintptr_t>(mppPopupData[liPopupIter]) + luBaseAddress);
        }
        return this;
    }

    // DWARF CgsGuiPopupResource.cpp:98 (locals liTempEnum :102 and liIter :103). The PS3 body (0xB75EF8) is the test of
    // lbEndianSwap (:100) and a loop over miMessageParamsUsed (:113) with nothing left in it: the swap of each message-param
    // enum is absent on the big-endian targets (neither the PS3 nor the ARTIST body swaps a byte). The temp read and the
    // store back are the swap's scaffold (the temp is DWARF's liTempEnum); ARTIST's loop (0x82851F44..0x82851F58) keeps the
    // pointer step and reloads the bound each pass, which a bare read does not leave (the loop is deleted, 21.1) and this
    // pair leaves half of (59.2: ours hoists the bound). ARTIST keeps no out-of-line copy: GuiPopupResource::FixDown inlines it.
    void GuiPopup::FixDown(bool lbEndianSwap)
    {
        if (lbEndianSwap)
        {
            s32 liTempEnum;
            s32 liIter;
            for (liIter = 0; liIter < miMessageParamsUsed; ++liIter)
            {
                liTempEnum = maeMessageParams[liIter];
                maeMessageParams[liIter] = static_cast<PopupParamTypes>(liTempEnum);
            }
        }
    }

    GuiPopupResource* GuiPopupResource::FixDown(uint32_t luBaseAddress, bool lbEndianSwap)
    {
        for (s32 liPopupIter = 0; liPopupIter < miPopupCount; ++liPopupIter)
        {
            mppPopupData[liPopupIter]->FixDown(lbEndianSwap);
            // The inverse of FixUp's rebase: the record pointer goes back to its serialised offset (ARTIST 0x82851F6C..0x82851F74).
            mppPopupData[liPopupIter] = reinterpret_cast<GuiPopup*>(
                reinterpret_cast<uintptr_t>(mppPopupData[liPopupIter]) - luBaseAddress);
        }

        // The table pointer last (ARTIST 0x82851F88..0x82851F90).
        mppPopupData = reinterpret_cast<GuiPopup**>(
            reinterpret_cast<uintptr_t>(mppPopupData) - luBaseAddress);
        return this;
    }
}
