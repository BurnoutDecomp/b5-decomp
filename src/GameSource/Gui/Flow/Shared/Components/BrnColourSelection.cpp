// ===================================================================================
// BrnGui::ColourSelection  -- implementation
//   class:BrnGui::ColourSelection
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX:
//   Construct                    @ 0x824E85D8
//   SetupColourSelectionGradient @ 0x824E9E58
//   SetItemGradient              @ 0x824E8758
//   Update                       @ 0x824E8840
//   GetUint32ColourFromVector4   @ 0x824E8528  (header-inline, BrnColourSelection.h:129)
//
// The component-virtual dispatches the X360 makes on the picker itself (slot 7 == Add,
// slot 12 == HighlightIndex, slot 5 == Update) and on each swatch (slots 0..3 ==
// SetActive / SetHighlightable / SetSelectable / SetHighlighted) are all spelled by name --
// the slot map is the one resolved from .rdata for the sibling components (see the banner
// in BrnMenuToggleGroup.cpp).
//
// LINE LAYOUT: each definition sits on its DecFIGS DWARF line (BrnColourSelection.h dump:
// Construct cpp:42, SetupColourSelectionGradient cpp:134, SetItemGradient cpp:218, Update
// cpp:236), in that order; ARTIST bakes the asserts' __LINE__ (e.g. Update's li r5,0xF7 ==
// 247 @0x824E889C), so the blank lines keep each body on its original lines.
// ===================================================================================
#include "GameSource/Gui/Flow/Shared/Components/BrnColourSelection.h"

#include "SDKs/EATech/include/rw/math/vpu/scalar.h"      // rw::math::vpu::Min / Max
#include "GameShared/GameClasses/Core/CgsAssert.h"        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::SPrintf
#define CGS_ARTIST_BRNCOLOURSELECTION_FILE "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnColourSelection.cpp"
namespace BrnGui
{











    // ---- Construct @ 0x824E85D8 -----------------------------------------------------
    void ColourSelection::Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface, const char* lpacParentName, u64 lu64AptId)
    {
        CGS_ASSERT_STREAM_AT(lpacName != 0, "Invalid name", CGS_ARTIST_BRNCOLOURSELECTION_FILE, 44);                      // cpp:44 (streamed)
        CGS_ASSERT_STREAM_AT(lpStateInterface != 0, "Invalid state interface", CGS_ARTIST_BRNCOLOURSELECTION_FILE, 45);   // cpp:45 (streamed)

        SelectableGroup::Construct(lpacName, lpStateInterface, lpacParentName, lu64AptId);

        // The swatch panel carries the picker's own name; the backing plate is "<name>_bk".
        // Both are parented on the SAME parent the picker was given (X360 passes r24 through).
        mColourField.Construct(lpacName, lpStateInterface, lpacParentName);

        char lacBackName[128];
        CgsCore::SPrintf(lacBackName, 127, "%s_bk", lpacName);
        lacBackName[127] = 0;                                           // stb 0, 0x7F(sp)
        mColourFieldOutline.Construct(lacBackName, lpStateInterface, lpacParentName);
    }











































































    // ---- SetupColourSelectionGradient @ 0x824E9E58 ----------------------------------
    void ColourSelection::SetupColourSelectionGradient(s32 liItemCount, bool lbWrapped, const rw::math::vpu::Vector4** lppItemColours1, const rw::math::vpu::Vector4** lppItemColours2, u64* lpIdArray)
    {
        CGS_ASSERT_STREAM_AT(liItemCount <= KI_MAX_ITEMS_PER_SELECTION, "Too many selection items", CGS_ARTIST_BRNCOLOURSELECTION_FILE, 136);   // cpp:136 (streamed; signed `cmpwi r4, 0x64 / ble`)

        SetWrapped(lbWrapped);

        s32 liItemNo;
        s32 liNumItems = rw::math::vpu::Min(liItemCount, KI_MAX_ITEMS_PER_SELECTION);
        for (liItemNo = 0; liItemNo < liNumItems; ++liItemNo)
        {
            maSelectionItems[liItemNo].SetHighlighted(false);
            if (liItemNo < liItemCount)
            {
                maSelectionItems[liItemNo].SetActive(true);
                maSelectionItems[liItemNo].SetHighlightable(true);
                maSelectionItems[liItemNo].SetSelectable(true);
            }
            else
            {
                maSelectionItems[liItemNo].SetActive(false);
                maSelectionItems[liItemNo].SetHighlightable(false);
                maSelectionItems[liItemNo].SetSelectable(false);
            }

            // A swatch without both colours is reset (ARTIST 0x824E9FD8..0x824EA00C).
            if (liItemNo < liItemCount
                && lppItemColours1 != 0 && lppItemColours1[liItemNo] != 0
                && lppItemColours2 != 0 && lppItemColours2[liItemNo] != 0)
            {
                SetItemGradient(liItemNo, lppItemColours1[liItemNo], lppItemColours2[liItemNo]);
            }
            else
            {
                SetItemGradient(liItemNo, 0, 0);
            }

            Add(&maSelectionItems[liItemNo]);
        }

        SetIds(lpIdArray);

        if (liNumItems > 0)
        {
            HighlightIndex(0);
        }

        SetDirty();
        Update();
    }





































    // ---- SetItemGradient @ 0x824E8758 -----------------------------------------------
    void ColourSelection::SetItemGradient(s32 liIndex, const rw::math::vpu::Vector4* lpv4Top, const rw::math::vpu::Vector4* lpv4Bottom)
    {
        CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < KI_MAX_ITEMS_PER_SELECTION, "Invalid index. Setup the ColourSelection first.", CGS_ARTIST_BRNCOLOURSELECTION_FILE, 220);   // cpp:220 (streamed; ARTIST 0x824E8774: signed `cmpwi 0` and `cmpwi 0x64`)

        ColourSelectionItem& lrItem = maSelectionItems[liIndex];
        lrItem.mpcSelectionColour1 = lpv4Top;      // item +0x18
        lrItem.mpcSelectionColour2 = lpv4Bottom;   // item +0x1C
        lrItem.mbIsGradient        = true;         // item +0x20
        lrItem.SetDirty();                         // item +0x0C |= 0x10

        SetDirty();                // picker +0x0C |= 0x10
    }





    // DWARF BrnColourSelection.cpp:278 / :291. ARTIST expands both in ColourMenuToggle::HighlightNeighbours 0x824E8F88..0x824E8FA8.
    void ColourSelection::Hide()
    {
        mColourField.Hide();
        mColourFieldOutline.Hide();
    }

    void ColourSelection::Show()
    {
        mColourField.Show();
        mColourFieldOutline.Show();
    }

    // ---- Update @ 0x824E8840 --------------------------------------------------------
    void ColourSelection::Update()
    {
        if (!IsDirty())
        {
            return;
        }
        const rw::math::vpu::Vector4* lpv4Colour1 = 0;   // both zeroed before the highlight test (ARTIST 0x824E8878/7C)
        const rw::math::vpu::Vector4* lpv4Colour2 = 0;
        if (miHighlightedIndex > -1)
        {
            ColourSelectionItem* lpCurrentlySelected = static_cast<ColourSelectionItem*>(GetHighlighted());
            CGS_ASSERT_AT(lpCurrentlySelected != 0, "lpCurrentlySelected", CGS_ARTIST_BRNCOLOURSELECTION_FILE, 247);   // cpp:247 (li r5,0xF7)

            if (lpCurrentlySelected->mbIsGradient)
            {
                lpCurrentlySelected->GetGradient(&lpv4Colour1, &lpv4Colour2);

                // Converted as call arguments (ARTIST packs colour2 first: right-to-left).
                mColourField.SetGradient(GetUint32ColourFromVector4(lpv4Colour1), GetUint32ColourFromVector4(lpv4Colour2));


            }
            else
            {
                mColourField.SetColour(GetUint32ColourFromVector4(lpCurrentlySelected->mpcSelectionColour1));
            }
        }

        SelectableGroup::Update();
    }
}
