#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenu.h"

#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenuManager.h"

#include <string.h>

#define CGS_ARTIST_CGSMENU_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Core/UI/Menu/CgsMenu.cpp"

// CgsDev::DebugUI::Menu - the menu-path bodies: Prepare initialises a node (caption + parent +
// empty item list), AddMenuItem appends a row and makes it current if none is (matching the X360
// MenuManager register inline: mMenuItems.Add(item) then "if no current, set current"), and the
// parent/caption accessors back MenuManager::FindSubMenu. The display/navigation surface
// (Update/Render/Select*/GetPath/...) is the menu-render follow-on.

namespace CgsDev
{
    namespace DebugUI
    {
        Menu::Menu()
            : mpParent(0)
            , mpCurrentMenuItem(0)
        {
            macCaption[0] = '\0';
            mMenuItems.Clear();
        }

        // ARTIST inlines it in MenuManager::CreateMenu 0x828295B8: the caption is a SafeStringCopy
        // (strncpy of KI_MAXMENUNAME - 1 bytes and a terminator, or an empty string for a null caption).
        void Menu::Prepare(const char* lpcCaption, Menu* lpParent)
        {
            DebugUI::SafeStringCopy(macCaption, lpcCaption, KI_MAXMENUNAME);

            mpParent          = lpParent;
            mpCurrentMenuItem = 0;
            mMenuItems.Clear();
        }

        void Menu::AddMenuItem(MenuItem* lpMenuItem)
        {
            mMenuItems.Add(lpMenuItem);
            if (!mpCurrentMenuItem)
                mpCurrentMenuItem = lpMenuItem;
        }


        // X360 0x82832268: selecting a menu row opens that menu, first closing the parent's window when
        // the parent is no longer useful.
        void Menu::Update(f32 /*lfTimeStep*/, InputEvent leEvent)
        {
            if (leEvent == E_INPUTEVENT_SELECT)
            {
                if (mpParent && !mpParent->IsMenuUseful())
                    GetUI().GetMenuManager().Close(mpParent);
                GetUI().GetMenuManager().Open(this);
            }
        }

        void Menu::Render(Debug2DImmediateRender* lpRender, f32 lfX, f32 lfY,
                          bool lbSelected, f32 lfItemWidth)
        {
            RenderMenuItemText(lpRender, macCaption, lfX, lfY,
                               mfWidth, mfHeight, lbSelected, lfItemWidth);
        }

        void Menu::ComputeSize()
        {
            ComputeSizeFromText(macCaption);
        }

        void Menu::GetDisplayName(char* lpcBuffer, s32 liBufferLen) const
        {
            // X360 0x82816488: the SafeStringCopy of the caption, inlined.
            DebugUI::SafeStringCopy(lpcBuffer, macCaption, liBufferLen);
        }

        Window* Menu::OpenAsWindow()
        {
            return GetUI().GetMenuManager().Open(this);
        }

        void Menu::GetPath(char* lpcBuffer, s32 liBufferLen)
        {
            // ARTIST 0x82816434 tests the GetParent() value itself (signed cmpwi).
            if (!GetParent())
            {
                lpcBuffer[0] = '\0';
                return;
            }
            GetParent()->GetPath(lpcBuffer, liBufferLen);
            DebugUI::SafeStringCat(lpcBuffer, "/", liBufferLen);
            DebugUI::SafeStringCat(lpcBuffer, macCaption, liBufferLen);
        }

        void Menu::RemoveMenuItem(MenuItem* lpMenuItem)
        {
            if (mpCurrentMenuItem == lpMenuItem)
            {
                mpCurrentMenuItem = mMenuItems.GetNextWrap(lpMenuItem);
                if (mpCurrentMenuItem == lpMenuItem)
                    mpCurrentMenuItem = 0;
            }
            mMenuItems.Remove(lpMenuItem);
        }

        bool Menu::IsMenuItemAdded(const MenuItem* lpMenuItem) const { return mMenuItems.IsAdded(lpMenuItem); }

        void Menu::ReplaceMenuItem(MenuItem* lpOld, MenuItem* lpNew)
        {
            mMenuItems.Replace(lpOld, lpNew);
            if (mpCurrentMenuItem == lpOld)
                mpCurrentMenuItem = lpNew;
        }

        // X360 0x82829398 (DWARF parameters lpMenuItemReference / lpMenuItem): the reference item must be
        // in this menu (assert at line 296, message "IsMenuItemAdded(lpMenuItemReference)" 0x820DD95C).
        void Menu::AddMenuItemAfter(MenuItem* lpMenuItemReference, MenuItem* lpMenuItem)
        {
            CGS_ASSERT_AT(IsMenuItemAdded(lpMenuItemReference), "IsMenuItemAdded(lpMenuItemReference)",
                          CGS_ARTIST_CGSMENU_FILE, 296);
            mMenuItems.AddAfter(lpMenuItemReference, lpMenuItem);
        }

        // X360 0x82819C98; DWARF CgsMenu.cpp local lpStart :456. Step (wrapping) until a visible item, or until
        // the walk returns to the starting item; the current item is updated at every step.
        MenuItem* Menu::SelectNextMenuItem()
        {
            MenuItem* lpStart = mpCurrentMenuItem;
            do
            {
                mpCurrentMenuItem = mMenuItems.GetNextWrap(mpCurrentMenuItem);
            } while (mpCurrentMenuItem != lpStart && !mpCurrentMenuItem->IsVisible());
            return mpCurrentMenuItem;
        }

        // X360 0x82829430; DWARF CgsMenu.cpp local lpStart :478. Step (wrapping) until a visible item, or until
        // the walk returns to the starting item; the current item is updated at every step.
        MenuItem* Menu::SelectPreviousMenuItem()
        {
            MenuItem* lpStart = mpCurrentMenuItem;
            do
            {
                mpCurrentMenuItem = mMenuItems.GetPreviousWrap(mpCurrentMenuItem);
            } while (mpCurrentMenuItem != lpStart && !mpCurrentMenuItem->IsVisible());
            return mpCurrentMenuItem;
        }

        bool Menu::IsMenuUseful() const
        {
            for (MenuItem* lpItem = mMenuItems.GetFirst(); lpItem; lpItem = mMenuItems.GetNext(lpItem))
                if (lpItem->IsUseful())
                    return true;
            return false;
        }

        MenuItem* Menu::FindMenuItemByName(const char* lpcName)
        {
            char acName[256];
            for (MenuItem* lpItem = mMenuItems.GetFirst(); lpItem; lpItem = mMenuItems.GetNext(lpItem))
            {
                lpItem->GetDisplayName(acName, sizeof(acName));
                if (_stricmp(acName, lpcName) == 0)
                    return lpItem;
            }
            return 0;
        }

        void Menu::GetSelectedItemString(char* lpcBuffer, s32 liBufferLen) const
        {
            if (mpCurrentMenuItem)
                mpCurrentMenuItem->GetItemString(lpcBuffer, liBufferLen);
            else
                lpcBuffer[0] = '\0';
        }
    }
}
