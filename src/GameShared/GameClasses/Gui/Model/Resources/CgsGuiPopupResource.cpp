#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiPopupResource.h"
#include "rw/core/base/endianswap.h"   // rw::EndianSwap (FixDown)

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

    // DWARF CgsGuiPopupResource.cpp:98 (locals liTempEnum :102 and liIter :103, both outside the loop of :113). The PS3 body
    // (0xB75EF8) is the test of lbEndianSwap (:100) and an empty loop over miMessageParamsUsed (:113): rw::EndianSwap is empty on
    // the big-endian targets. ARTIST (0x82851F34..0x82851F58, inlined in GuiPopupResource::FixDown) reloads the count each pass, so
    // enum members outside the loop go through liTempEnum too; which ones is read from the record: every member wider than a byte
    // is swapped here, those before the parameters in lines :104..:112. Any one of the four enums alone gives the same code.
    void GuiPopup::FixDown(bool lbEndianSwap)
    {
        if (lbEndianSwap)
        {
            s32 liTempEnum;
            s32 liIter;
            rw::EndianSwap(mNameId);
            liTempEnum = meStyle;
            rw::EndianSwap(liTempEnum);
            meStyle = static_cast<PopupStyle>(liTempEnum);
            liTempEnum = meIcon;
            rw::EndianSwap(liTempEnum);
            meIcon = static_cast<PopupIcons>(liTempEnum);
            for (liIter = 0; liIter < miMessageParamsUsed; ++liIter)
            {
                liTempEnum = maeMessageParams[liIter];
                rw::EndianSwap(liTempEnum);
                maeMessageParams[liIter] = static_cast<PopupParamTypes>(liTempEnum);
            }
            rw::EndianSwap(miMessageParamsUsed);
            liTempEnum = meButton1Param;
            rw::EndianSwap(liTempEnum);
            meButton1Param = static_cast<PopupParamTypes>(liTempEnum);
            liTempEnum = meButton2Param;
            rw::EndianSwap(liTempEnum);
            meButton2Param = static_cast<PopupParamTypes>(liTempEnum);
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
