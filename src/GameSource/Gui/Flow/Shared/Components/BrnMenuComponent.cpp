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

        // The group name + "_NN" must fit a MenuItem's 64-byte name (invariant; the console
        // re-checks it per row).
        CGS_ASSERT_STREAM_AT(std::strlen(GetName()) + 3 < KU_MAX_ITEM_NAME, "Name too long.", CGS_ARTIST_BRNMENUCOMPONENT_FILE, 62);

        for (s32 li = 0; li < miNumMenuItems; ++li)
        {
            char lacItemName[KU_MAX_ITEM_NAME];
            CgsCore::SPrintf(lacItemName, KU_MAX_ITEM_NAME, "%s_%d", lpacName, li);

            maItems[li].Set(lacItemName, li);
            maItems[li].CgsGui::GuiComponent::Construct(lacItemName, lpStateInterface, lpacParentName);
            // Reset the row to the "unused" baseline (the Set above seeded a transient id/state).
            maItems[li].SetId(Selectable::K_INVALID_ID);   // std -> mId (low 0xFFFFFFFF)
            maItems[li].ClearFlags();                       // stb 0 -> mxFlags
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

    // @0x8241EA88 -- retext the row at liIndex.
    void MenuComponent::SetText(s32 liIndex, const char* lpacText)
    {
        CGS_ASSERT_STREAM_AT(GetSelectable(liIndex) != 0, "Invalid selectable specified", CGS_ARTIST_FILE, 138);
        CGS_ASSERT_STREAM_AT(lpacText != 0, "Invalid text specified", CGS_ARTIST_FILE, 139);
        MenuItem* lpItem = GetSelectable(liIndex);
        lpItem->SetText(lpacText);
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

    // @0x8240FE20 -- bounds-check [0,16), return the row pointer.
    MenuItem* MenuComponent::GetSelectable(s32 liIndex)
    {
        CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < KI_MAX_MENU_ITEMS, "MenuComponent::GetSelectable() invalid index specified", CGS_ARTIST_FILE, 171);

        return static_cast<MenuItem*>(SelectableGroup::GetSelectable(liIndex));
    }

    // @0x82488FC0 -- set the row's id + dirty it.
    MenuItem* MenuComponent::SetId(s32 liIndex, u64 luId)
    {
        CGS_ASSERT_STREAM_AT(GetSelectable(liIndex) != 0, "Invalid selectable specified", CGS_ARTIST_FILE, 156);
        MenuItem* lpItem = GetSelectable(liIndex);
        lpItem->SetId(luId);
        lpItem->SetDirty();
        return lpItem;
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

    // @0x824E2DE0 -- register every LIVE row's apt component name with the loading-screen
    // cache, so the owning screen's AreAllAptComponentsInitialised gate waits for the menu.
    // The X360 walks miNumMenuItems (`lwz +0x10B8`) rows from maItems[0]'s GuiComponent name
    // (`this + 596` == +0x238 + 0x1C) at the 0xE8 MenuItem stride, and hands each name to
    // the name-hashing GuiCache::AppendExpectedAptComponent overload (sub_824F87C0, which
    // measures the string and calls StateLoadingHelper::AppendExpectedAptComponent with its
    // CRC). Rows beyond miNumMenuItems are never registered -- the loop bound is the count
    // Construct wrote, not KI_MAX_MENU_ITEMS.
    void MenuComponent::AppendExpectedAptComponent(GuiFlow leFlow, GuiCache* lpGuiCache)
    {
        for (s32 liRow = 0; liRow < miNumMenuItems; ++liRow)
        {
            lpGuiCache->AppendExpectedAptComponent(
                leFlow, maItems[liRow].CgsGui::GuiComponent::GetName());
        }
    }
}

#undef CGS_ARTIST_FILE
