// ===================================================================================
// BrnGui::ColourMenuToggle -- out-of-line bodies.
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX:
//   Clear @0x824E5670, Construct @0x824E8B70, HighlightIndex @0x824EA2A0,
//   HighlightNext @0x824EA1A0, HighlightPrevious @0x824EA220, Select @0x824E56C8,
//   HighlightNeighbours @0x824E8DE8, SetupMenuToggleGradient @0x824EA110,
//   Update @0x824E8D08.
//
// 2026-08-02: HighlightNeighbours landed, and the two "thin forwarder" free functions that
// stood in for the picker's Construct / SetupColourSelectionGradient are GONE -- both were
// declared-but-never-defined, and every other picker call went through a raw
// `*(void***)slot` vtable read on storage nothing initialises. BrnGui::ColourSelection is a
// real type now; every call below is by name.
// ===================================================================================

#include "GameSource/Gui/Flow/Shared/Components/BrnColourMenuToggle.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#define CGS_ARTIST_BRNCOLOURMENUTOGGLE_FILE "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnColourMenuToggle.cpp"
namespace BrnGui
{
    // off_82F27474 -- the five child colour-selection component names, by offset-from-centre.
    // ⭐ ALL FIVE READ OUT OF THE IMAGE 2026-09-07 (issue #3); the four that used to be
    // "pattern" guesses are confirmed byte-for-byte:
    //   0x82F27474 "ItemColourM2"  0x82F27478 "ItemColourM1"  0x82F2747C "ItemColour"
    //   0x82F27480 "ItemColourP1"  0x82F27484 "ItemColourP2"
    const char* ColourMenuToggle::KAC_ITEM_COLOUR_COMPONENT[ColourMenuToggle::KI_NUM_ITEMS] =
    {
        "ItemColourM2",   // [0]
        "ItemColourM1",   // [1]
        "ItemColour",     // [2] (centre)
        "ItemColourP1",   // [3]
        "ItemColourP2",   // [4]
    };

    // off_82F27488 -- per-state apt view-state names, indexed by MenuToggleStates. Update()
    // @0x824E8D08 reads `off_82F27488[v3]` with v3 in 1..4.
    //
    // ⭐⭐ [3]/[4] USED TO BE GUESSED ("Unhighlighted"/"Highlighted") AND WERE WRONG -- that is
    // why the CS_LIVERY colour picker never drew. Read out of the image 2026-09-07 (issue #3):
    //   0x82F27488 -> 0x8204B13C "Invisible"   0x82F2748C -> 0x8204B13C "Invisible"
    //   0x82F27490 -> 0x8206B5A0 "Disabled"    0x82F27494 -> 0x8206B594 "Unselected"
    //   0x82F27498 -> 0x8206B588 "Selected"
    // See the long note on BrnGui::MenuToggle::KAC_STATE_NAMES for the mechanism: the value is
    // the argument of the movie's own gotoAndPlay(), B5MENUITEMCOLOURPICKER.bundle labels its
    // bands `selected`/`unselected`, and an unresolvable label leaves the clip on `invisible`.
    const char* ColourMenuToggle::KAC_STATE_NAMES[ColourMenuToggle::E_MENUTOGGLESTATES_COUNT] =
    {
        "Invisible",     // [0] E_MENUTOGGLESTATES_UNUSED (aliases INVISIBLE's string)
        "Invisible",     // [1] E_MENUTOGGLESTATES_INVISIBLE
        "Disabled",      // [2] E_MENUTOGGLESTATES_DISABLED
        "Unselected",    // [3] E_MENUTOGGLESTATES_UNHIGHLIGHTED
        "Selected",      // [4] E_MENUTOGGLESTATES_HIGHLIGHTED
    };

    // @ 0x824E5670 -- Clear each of the 5 embedded colour selections via their component
    // Clear virtual (vtable slot 6 == byte +0x18). The X360 walks maColourSelection by stride
    // 0x1338 and dispatches (*(*sel + 0x18))(sel).
    void ColourMenuToggle::Clear()
    {
        for (s32 li = 0; li < KI_NUM_ITEMS; ++li)
        {
            maColourSelection[li].Clear();   // picker slot 6 (+0x18)
        }
    }

    // @ 0x824E8B70 -- name the toggle + wire its state interface / apt id, construct the 5
    // embedded colour selections (each parented on this component's own name buffer), then the
    // title text field, and mark the component loaded.
    void ColourMenuToggle::Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                                     const char* lpacParentName, u64 lu64AptId)
    {
        CGS_ASSERT_STREAM_AT(lpacName != 0, "Invalid name", CGS_ARTIST_BRNCOLOURMENUTOGGLE_FILE, 67);                    // @0x824E8BA8 (cmplwi r21,0)
        CGS_ASSERT_STREAM_AT(lpStateInterface != 0, "Invalid state interface", CGS_ARTIST_BRNCOLOURMENUTOGGLE_FILE, 68); // @0x824E8C14 (cmplwi r22,0)

        // X360: GuiComponent::Construct(this + 0x18, name, stateInterface, parentName).
        CgsGui::GuiComponent::Construct(lpacName, lpStateInterface, lpacParentName);

        SetId(lu64AptId);   // std r19 -> +0x10
        ClearFlags();       // stb 0  -> +0x0C

        // Child colour selections are parented on THIS component's own name buffer
        // (X360 passes r27 == this + 0x1C, the GuiComponent's name).
        const char* lpacChildParent = GetName();

        // DWARF BrnColourMenuToggle.cpp:70 `uint32_t ColourSelectionIndex`.
        for (u32 ColourSelectionIndex = 0; ColourSelectionIndex < KI_NUM_ITEMS; ++ColourSelectionIndex)
        {
            maColourSelection[ColourSelectionIndex].Construct(KAC_ITEM_COLOUR_COMPONENT[ColourSelectionIndex],
                                            lpStateInterface, lpacChildParent, KU64_NO_ID);
        }

        // Title text field: virtual Construct (slot 0) on the embedded TextField @ +0x60C0.
        mTitleText.Construct("TitleText", lpStateInterface, lpacChildParent);

        // ARTIST 0x824E8CFC `stb 1, 0x61E6` = mTitleText's autosize flag (TextField::SetAutoSize is the one
        // call DWARF lists besides the asserts), the same tail as MenuToggle::Construct.
        mTitleText.SetAutoSize(true);
    }

    // @ 0x824EA2A0 -- highlight the requested index on the CENTRE colour selection (vtable
    // slot 12 == byte +0x30). When it reports a change, refresh the neighbour selections and
    // dirty the component. The X360 forwards ONLY r3 == centre selection.
    bool ColourMenuToggle::HighlightIndex(s32 liIndex)
    {
        // ⚠️ See the FLAG on the declaration: the X360 passes NO index here (r4 is left
        // undefined at both the call site and inside). Forwarded explicitly.
        if (GetFocusedSelectionNav()->HighlightIndex(liIndex))   // picker slot 12 (+0x30)
        {
            HighlightNeighbours();
            SetDirty();   // *(this+0xC) |= 0x10
            return true;
        }
        return false;
    }

    // @ 0x824EA1A0
    bool ColourMenuToggle::HighlightNext()
    {
        // Delegate to the focused picker (element [2]) via its SelectableGroup base
        // (vtable slot +0x28 == HighlightNext(quiet=false)).
        if (GetFocusedSelectionNav()->HighlightNext(false))
        {
            HighlightNeighbours();
            SetDirty();   // *(this+0xC) |= 0x10
            return true;
        }
        return false;
    }

    // @ 0x824EA220
    bool ColourMenuToggle::HighlightPrevious()
    {
        // As HighlightNext but vtable slot +0x2C == HighlightPrevious(quiet=false).
        if (GetFocusedSelectionNav()->HighlightPrevious(false))
        {
            HighlightNeighbours();
            SetDirty();   // *(this+0xC) |= 0x10
            return true;
        }
        return false;
    }

    // @ 0x824E56C8 -- plain tail-call of the focused picker's SelectableGroup::Select
    // (vtable slot +0x10). No stack frame, no dirty flag.
    void ColourMenuToggle::Select()
    {
        GetFocusedSelectionNav()->Select();
    }

    // @ 0x824EA110 -- push the title text into mTitleText (@ +0x60C0), then fan a top/bottom
    // colour gradient into each of the five embedded colour selections (stride 0x1338); finally
    // dirty the component. The X360 forwards (count, active, top, bottom, ids) to each picker's
    // SetupColourSelectionGradient -- the title text goes ONLY to the text field.
    void ColourMenuToggle::SetupMenuToggleGradient(s32 liActiveCount, bool lbActive,
                                                   const char* lpacText,
                                                   const rw::math::vpu::Vector4** lppTopColours,
                                                   const rw::math::vpu::Vector4** lppBottomColours,
                                                   u64* lpu64Ids)
    {
        // unk_820046A7 sentinel -> empty string when no title text is supplied.
        if (lpacText != NULL)   // one SetText per arm (ARTIST 0x824EA138..0x824EA150)
        {
            mTitleText.SetText(lpacText);
        }
        else
        {
            mTitleText.SetText("");
        }

        for (s32 li = 0; li < KI_NUM_ITEMS; ++li)
        {
            maColourSelection[li].SetupColourSelectionGradient(
                liActiveCount, lbActive, lppTopColours, lppBottomColours, lpu64Ids);
        }

        SetDirty();   // *(this+0xC) |= 0x10
    }

    // @ 0x824E8DE8 -- re-seat the four flanking pickers around the centre one, then hide the
    // swatch + backing plate of any picker whose highlight has collided with its INNER
    // neighbour's (i.e. the palette has run out on that side).
    //
    // The X360 reads the centre picker's highlighted index at +10173
    // (== 0xA8 + 2*0x1338 + 0xA5) and clamps outward: picker[0] to index-2, picker[1] to
    // index-1 (both floored at 0), picker[3] to index+1 and picker[4] to index+2 (both
    // ceilinged at that picker's own miSelectableCount - 1).
    void ColourMenuToggle::HighlightNeighbours()
    {
        const s32 liCentre = GetHighlightedColourIndex();

        s32 liLeft2 = liCentre - 2;
        if (liLeft2 <= 0)
            liLeft2 = 0;
        maColourSelection[0].HighlightIndex(liLeft2);

        s32 liLeft1 = liCentre - 1;
        if (liLeft1 <= 0)
            liLeft1 = 0;
        maColourSelection[1].HighlightIndex(liLeft1);

        s32 liRight1 = liCentre + 1;
        if (liRight1 >= maColourSelection[3].miSelectableCount - 1)
            liRight1 = maColourSelection[3].miSelectableCount - 1;
        maColourSelection[3].HighlightIndex(liRight1);

        s32 liRight2 = liCentre + 2;
        if (liRight2 >= maColourSelection[4].miSelectableCount - 1)
            liRight2 = maColourSelection[4].miSelectableCount - 1;
        maColourSelection[4].HighlightIndex(liRight2);

        for (s32 li = 0; li < KI_NUM_ITEMS; ++li)
        {
            if (li == KI_CENTRE_ITEM)
                continue;

            // The picker one step further IN: 0->1, 1->2, 3->2, 4->3. The X360 computes it
            // as the signed `(li - 2) / 2 + 2` (division truncating toward zero) and bounds
            // the result with its own assert.
            const s32 liInner = (li - KI_CENTRE_ITEM) / 2 + KI_CENTRE_ITEM;
            CGS_ASSERT_STREAM_AT(static_cast<u32>(liInner) < 6u, "index out of range", CGS_ARTIST_BRNCOLOURMENUTOGGLE_FILE, 441);   // cpp:441

            const bool lbCollided =
                (maColourSelection[li].miHighlightedIndex ==
                 maColourSelection[liInner].miHighlightedIndex);

            maColourSelection[li].mColourField.SetHidden(lbCollided);
            maColourSelection[li].mColourFieldOutline.SetHidden(lbCollided);
        }
    }

    // @ 0x824E8D08 -- lazy apt refresh. When the dirty bit is set: clear it, resolve the
    // current view-state off the Selectable flags (bit0 active / bit2 enabled / bit3 highlighted), re-push
    // the "apt_state" output, then Update every embedded colour selection (vtable slot 5 ==
    // byte +0x14). When not dirty, do nothing.
    void ColourMenuToggle::Update()
    {
        if (!IsDirty())
            return;

        ClearFlag(E_FLAG_DIRTY);   // clear the dirty bit (it was set)

        MenuToggleStates leState;
        if (!IsActive())
            leState = E_MENUTOGGLESTATES_INVISIBLE;
        else if (!IsSelectable())
            leState = E_MENUTOGGLESTATES_DISABLED;
        else if (!IsHighlighted())
            leState = E_MENUTOGGLESTATES_UNHIGHLIGHTED;
        else
            leState = E_MENUTOGGLESTATES_HIGHLIGHTED;

        // X360: CgsGui::GuiComponent::AddOutputAptViewState(this + 0x18, ...).
        AddOutputAptViewState("apt_state", KAC_STATE_NAMES[leState], false);

        // Update each embedded colour selection via its component Update virtual.
        for (s32 li = 0; li < KI_NUM_ITEMS; ++li)
        {
            maColourSelection[li].Update();   // picker slot 5 (+0x14)
        }
    }
}
