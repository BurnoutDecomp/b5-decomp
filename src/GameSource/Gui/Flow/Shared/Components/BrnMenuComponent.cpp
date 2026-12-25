// ===================================================================================
// BrnGui::MenuComponent -- implementation
//   class:BrnGui::MenuComponent
//
// Reconstructed from the X360 ARTIST build. A SelectableGroup over 16 embedded MenuItem
// rows; the group registers the active rows and drives their apt state through
// MenuItem::Update -> GuiComponent::AddOutputAptViewState. Member-by-name access.
// ===================================================================================
#include "GameSource/Gui/Flow/Shared/Components/BrnMenuComponent.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnMenuComponent.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::SPrintf
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h"  // CgsGui::GuiComponent (item base construct/name)
#include "GameSource/Gui/BrnGuiCache.h"                // BrnGui::GuiCache (AppendExpectedAptComponent)

#include <cstring>   // std::strlen (name-length assert)
#define CGS_ARTIST_BRNMENUCOMPONENT_FILE "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnMenuComponent.cpp"
namespace BrnGui
{
    using CgsGui::StateInterface;

    // @0x824FFEF8 -- the console ctor only seeds vtables: the group's primary + GuiComponent
    // branch, and each of the 16 MenuItem sub-objects' Selectable + GuiComponent vtables. All
    // of those are the compiler's own vptr stores here (base and member construction).
    // MenuComponent::MenuComponent is the implicit constructor (see the header); it
    // does not touch miNumMenuItems. These four lines stand where the reconstructed
    // body stood, so the __LINE__ of every assert below keeps its value.
    //

    // @0x824E9320 -- build the menu: name the group, record the row count, then create + name
    // each row.
    void MenuComponent::Construct(const char* lpacName, StateInterface* lpStateInterface,
                                  s32 liCount, const char* lpacParentName, u64 luAptId)
    {
        CGS_ASSERT_STREAM_AT(lpStateInterface != 0, "Invalid stat interface passed", CGS_ARTIST_BRNMENUCOMPONENT_FILE, 47);
        CGS_ASSERT_STREAM_AT(lpacName != 0, "Invalid name passed in", CGS_ARTIST_BRNMENUCOMPONENT_FILE, 48);
        CGS_ASSERT_STREAM_AT(liCount <= KI_MAX_MENU_ITEMS, "Too many items in menu for current setting in SelectableGroup", CGS_ARTIST_BRNMENUCOMPONENT_FILE, 50);

        SelectableGroup::Construct(lpacName, lpStateInterface, lpacParentName, luAptId);
        miNumMenuItems = liCount;
        Clear();   // component vtable slot 6

        for (s32 li = 0; li < miNumMenuItems; ++li)
        {
            // The group name + "_NN" must fit a MenuItem's 64-byte name; checked per row (ARTIST 0x824E94E8).
            CGS_ASSERT_STREAM_AT(std::strlen(GetName()) + 3 < KU_MAX_ITEM_NAME, "Name too long.", CGS_ARTIST_BRNMENUCOMPONENT_FILE, 62);

            char lacItemName[KU_MAX_ITEM_NAME];
            CgsCore::SPrintf(lacItemName, KU_MAX_ITEM_NAME, "%s_%d", lpacName, li);

            maItems[li].Set(lacItemName, li);
            // Construct puts the invalid id back and clears the flags that Set left (ARTIST 0x824E95A8 / 0x824E95AC).
            maItems[li].Construct(lacItemName, lpStateInterface, lpacParentName, Selectable::K_INVALID_ID);
        }
    }

    // @0x824E2C08 -- activate the first liNumActive rows + register them, disable the rest,
    // highlight row 0, apply the wrap flag.
    void MenuComponent::SetupMenu(s32 liItemCount, bool lbWrapped)
    {
        char lacText[256];   // DWARF cpp:81
        s32 liIter;          // DWARF cpp:82

        CGS_ASSERT_STREAM_AT(liItemCount >= 0 && liItemCount <= miNumMenuItems,
    "MenuComponent::GetSelectable() invalid index specified", CGS_ARTIST_BRNMENUCOMPONENT_FILE, 84);

        Clear();   // component vtable slot 6

        for (liIter = 0; liIter < miNumMenuItems; ++liIter)
        {
            // ARTIST 0x824E2CE4..0x824E2CF8: the console builds "MenuItem_<i>" into lacText on every
            // pass (SPrintf(lacText, 0x100, "%s_%d", "MenuItem", i)); nothing reads it afterwards,
            // but DWARF keeps lacText (cpp:81) and the call is not removable.
            CgsCore::SPrintf(lacText, 256, "%s_%d", "MenuItem", liIter);

            if (liIter < liItemCount)
            {
                maItems[liIter].SetActive(true);        // item slot 0
                maItems[liIter].SetHighlightable(true); // item slot 1
                maItems[liIter].SetSelectable(true);    // item slot 2
                Add(&maItems[liIter]);                  // group slot 7
            }
            else
            {
                maItems[liIter].SetActive(false);   // item slot 0
            }
        }

        if (liItemCount > 0)
            HighlightIndex(0);   // group slot 12

        if (lbWrapped != mbWrapped)
        {
            mbWrapped = lbWrapped;
            SetDirty();
        }
        SetDirty();
    }


    // @0x824E6428 -- clear the group + every row.
    void MenuComponent::Clear()
    {
        SelectableGroup::Clear();
        if (mbWrapped)
        {
            mbWrapped = false;
            SetDirty();
        }
        for (s32 li = 0; li < miNumMenuItems; ++li)
            maItems[li].Clear();
    }



    // @0x824E2E38 -- make the row un-highlightable + un-selectable.
    void MenuComponent::DisableSelectable(s32 liIndex)
    {
        MenuItem* lpItem = GetSelectable(liIndex);
        lpItem->SetHighlightable(false);   // item slot 1
        lpItem->SetSelectable(false);      // item slot 2
    }

    // @0x824E4DE0 -- next-row highlight (SelectableGroup::HighlightNext, not quiet).
    bool MenuComponent::HighlightNext()
    {
        return SelectableGroup::HighlightNext(false);
    }

    // @0x824E4DE8 -- previous-row highlight (not quiet).
    bool MenuComponent::HighlightPrevious()
    {
        return SelectableGroup::HighlightPrevious(false);
    }

}

#undef CGS_ARTIST_FILE
