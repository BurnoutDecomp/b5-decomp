#pragma once

// ===================================================================================
// BrnGui::MenuComponent -- owning header
//   b5-decomp/src/GameSource/Gui/Flow/Shared/Components/BrnMenuComponent.h
//   class:BrnGui::MenuComponent
//
// A menu component: a BrnGui::SelectableGroup over 16 embedded BrnGui::MenuItem rows. The
// console object is SelectableGroup (0x238) followed by MenuItem maItems[16] (@+0x238,
// 0xE8 stride) and the row count miNumMenuItems (@+0x10B8). Reconstructed from the X360
// ARTIST build (semantic parity by named members; the x64 gate widens pointers, so the
// guest offsets in the comments are documentary).
//
// Vtable off_82074068, read from the ARTIST .rdata: 0..3 Selectable's, 4/5 SelectableGroup's
// Select/Update, 6 MenuComponent::Clear, 7..12 SelectableGroup's, 13 HighlightNext
// (@0x824E4DE0, ICF-folded with TableRow::HighlightNext), 14 HighlightPrevious (@0x824E4DE8).
// ===================================================================================

#include "types.hpp"
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameSource/Gui/Flow/Shared/Components/BrnSelectableGroup.h"  // base
#include "GameSource/Gui/Flow/Shared/Components/BrnMenuItem.h"         // embedded row
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                        // BrnGui::GuiFlow (AppendExpectedAptComponent selector; complete enum needed to pass by value)

namespace CgsGui { struct StateInterface; }

namespace BrnGui
{
    // The apt-component cache (BrnGuiCache.h). Pointer-only in AppendExpectedAptComponent
    // below, so a forward declaration is enough -- same as BrnMenuToggle.h does.
    class GuiCache;

    struct MenuComponent : public SelectableGroup
    {
        static const s32 KI_MAX_MENU_ITEMS = 16;   // GetSelectable's fixed index bound
        static const s32 KU_MAX_ITEM_NAME  = 64;   // "<name>_<i>" build buffer

        // Implicit ctor (DecFIGS: on the class line, h:54). ARTIST's copy @0x824FFEF8 only
        // stores the vptrs of the group and its 16 rows; miNumMenuItems is left alone.

        // @0x824E9320 -- name the group, record the row count, build + name each of liCount
        // MenuItem rows ("<name>_<i>"). liArgParent/luAptId feed SelectableGroup::Construct.
        void Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                       s32 liCount, const char* lpacParentName, u64 luAptId);

        // @0x824E2C08 -- activate the first liNumActive rows (Active/Highlightable/Selectable +
        // register them), disable the rest, highlight row 0, set the wrap flag.
        void SetupMenu(s32 liItemCount, bool lbWrapped);

        // @0x8241EA88 -- set the localisation-key text of the row at liIndex (-> MenuItem::SetText).
        void SetText(s32 liIndex, const char* lpacText);

        // @0x824E6428 -- clear the group + reset every row. Slot 6.
        virtual void Clear();

        // @0x8240FE20 -- bounds-check [0,16), return the row pointer (a MenuItem*).
        MenuItem* GetSelectable(s32 liIndex);

        // @0x82488FC0 -- set the row's id + dirty it; returns the row.
        MenuItem* SetId(s32 liIndex, u64 luId);

        // @0x824E2E38 -- make the row un-highlightable + un-selectable.
        void DisableSelectable(s32 liIndex);

        // @0x824E4DE0 -- move the highlight to the next row (SelectableGroup::HighlightNext,
        // not quiet). Slot 13, a new virtual.
        virtual bool HighlightNext();
        // @0x824E4DE8 -- move the highlight to the previous row (not quiet). Slot 14.
        virtual bool HighlightPrevious();

        // @0x824E2DE0 -- register each row's apt name with the loading-screen cache. The old
        // "deferred" note here is STALE: GuiCache::AppendExpectedAptComponent(GuiFlow, const
        // char*) has since landed (BrnGuiCache.h:231) and BrnTableRow.cpp:193/203 already calls
        // it. Declared-only here; the body belongs to the MenuComponent TU. Callers include
        // OnlineGameRoomPlayerInfo::SetExpectedLobbyComponents (@0x82484F14 / @0x82484F28) and
        // SetExpectedPauseComponents (@0x82485048).
        void AppendExpectedAptComponent(GuiFlow leFlow, GuiCache* lpGuiCache);

        MenuItem maItems[KI_MAX_MENU_ITEMS];   // +0x238 (16 rows, 0xE8 stride)
        s32      miNumMenuItems;               // +0x10B8 (rows created by Construct)
    };
}

#ifndef CGS_ARTIST_BRNMENUCOMPONENT_H_FILE
#define CGS_ARTIST_BRNMENUCOMPONENT_H_FILE "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnMenuComponent.h"   // the header-inline accessors' assert path
#endif

namespace BrnGui {
    // @0x8241EA88 -- retext the row at liIndex.
    inline void MenuComponent::SetText(s32 liIndex, const char* lpacText)
    {
        CGS_ASSERT_STREAM_AT(GetSelectable(liIndex) != 0, "Invalid selectable specified", CGS_ARTIST_BRNMENUCOMPONENT_H_FILE, 138);
        CGS_ASSERT_STREAM_AT(lpacText != 0, "Invalid text specified", CGS_ARTIST_BRNMENUCOMPONENT_H_FILE, 139);
        MenuItem* lpItem = GetSelectable(liIndex);
        lpItem->SetText(lpacText);
    }

    // @0x8240FE20 -- bounds-check [0,16), return the row pointer.
    inline MenuItem* MenuComponent::GetSelectable(s32 liIndex)
    {
        CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < KI_MAX_MENU_ITEMS, "MenuComponent::GetSelectable() invalid index specified", CGS_ARTIST_BRNMENUCOMPONENT_H_FILE, 171);

        return static_cast<MenuItem*>(SelectableGroup::GetSelectable(liIndex));
    }

    // @0x82488FC0 -- set the row's id + dirty it.
    inline MenuItem* MenuComponent::SetId(s32 liIndex, u64 luId)
    {
        CGS_ASSERT_STREAM_AT(GetSelectable(liIndex) != 0, "Invalid selectable specified", CGS_ARTIST_BRNMENUCOMPONENT_H_FILE, 156);
        MenuItem* lpItem = GetSelectable(liIndex);
        lpItem->SetId(luId);
        return lpItem;
    }
}


namespace BrnGui {
    // @0x824E2DE0 -- register every LIVE row's apt component name with the loading-screen
    // cache, so the owning screen's AreAllAptComponentsInitialised gate waits for the menu.
    // The X360 walks miNumMenuItems (`lwz +0x10B8`) rows from maItems[0]'s GuiComponent name
    // (`this + 596` == +0x238 + 0x1C) at the 0xE8 MenuItem stride, and hands each name to
    // the name-hashing GuiCache::AppendExpectedAptComponent overload (sub_824F87C0, which
    // measures the string and calls StateLoadingHelper::AppendExpectedAptComponent with its
    // CRC). Rows beyond miNumMenuItems are never registered -- the loop bound is the count
    // Construct wrote, not KI_MAX_MENU_ITEMS.
    inline void MenuComponent::AppendExpectedAptComponent(GuiFlow leFlow, GuiCache* lpGuiCache)
    {
        for (s32 liRow = 0; liRow < miNumMenuItems; ++liRow)
        {
            lpGuiCache->AppendExpectedAptComponent(
                leFlow, maItems[liRow].CgsGui::GuiComponent::GetName());
        }
    }
}
