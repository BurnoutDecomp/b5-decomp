#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenuManager.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"      // DebugManagerConstructParameters (pool sizes + allocator)
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenu.h"      // Menu (Prepare/AddMenuItem/GetParent/GetCaption)
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenuWindow.h"

#include <string.h>  // _stricmp

#define CGS_ARTIST_CGSMENUMANAGER_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Core/UI/Menu/CgsMenuManager.cpp"

// CgsDev::DebugUI::MenuManager - the menu-path builder the variable/function managers call before
// registering an item. CreateMenuPath walks a '/'- or '\'-separated path and find-or-creates each
// segment; FindSubMenu matches by (parent, caption) over the pooled menus; CreateMenu allocates +
// prepares a new node and links it under its parent. Grounded in the X360 (CreateMenuPath 0x82829650,
// FindSubMenu 0x82819D20); CreateMenu is reconstructed from that call context + FindSubMenu's lookup
// (a created menu must be in the pool's active list with the right parent+caption to be found next
// time, and linked under its parent to display).
//
// The remaining MenuManager surface (Construct/Destruct/Open/Close/ShowMainMenu) is the
// window/lifecycle follow-on.

namespace CgsDev
{
    namespace DebugUI
    {
        // X360 0x8282E9E8 (CgsMenuManager.cpp:59). Build both pools from the debug manager's latched
        // allocator (DebugManager +0x8170, read for each pool) and allocate the "Development" root menu.
        void MenuManager::Construct(const DebugManagerConstructParameters* lpConstructParameters)
        {
            mMenuPool.Construct(lpConstructParameters->miMenuPoolSize, GetAllocator());
            mWindowPool.Construct(lpConstructParameters->miMenuWindowPoolSize, GetAllocator());
            mMenuPool.Clear();
            mWindowPool.Clear();

            mpMainMenu = CreateMenu("Development", 0);
        }

        // X360 CgsMenuManager.cpp:86 is empty (the debug allocator owns the pool backing).
        void MenuManager::Destruct() {}

        // X360 0x82829650; DWARF CgsMenuManager.cpp:205, locals lpcStart :220 / lpcEnd :221, liLength :233,
        // lacName :237 / lpSubMenu :242. The segment is copied with strncpy (0x828296E0) and terminated at
        // liLength; a missing sub-menu is created under the current parent.
        Menu* MenuManager::CreateMenuPath(const char* lpcPath, Menu* lpParent)
        {
            if (!lpcPath)
                return mpMainMenu;

            if (!lpParent)
                lpParent = mpMainMenu;

            const char* lpcStart = lpcPath;
            const char* lpcEnd = lpcPath;
            while (*lpcStart)
            {
                while (*lpcEnd != '\0' && *lpcEnd != '\\' && *lpcEnd != '/')
                    ++lpcEnd;

                s32 liLength = static_cast<s32>(lpcEnd - lpcStart);
                if (liLength > 0)
                {
                    char lacName[256];
                    strncpy(lacName, lpcStart, liLength);
                    lacName[liLength] = '\0';

                    Menu* lpSubMenu = FindSubMenu(lacName, lpParent);
                    if (!lpSubMenu)
                    {
                        lpParent = CreateMenu(lacName, lpParent);
                        if (!lpParent)
                            return 0;
                    }
                    else
                    {
                        lpParent = lpSubMenu;
                    }
                }

                if (*lpcEnd)
                    ++lpcEnd;
                lpcStart = lpcEnd;
            }

            return lpParent;
        }

        // X360 0x82819D20; DWARF CgsMenuManager.cpp:172, local liIndex :175 only: the active count is
        // re-read each pass and the match is returned by re-reading the pool slot (0x82819D9C).
        Menu* MenuManager::FindSubMenu(const char* lpcName, Menu* lpParent)
        {
            for (s32 liIndex = 0; liIndex < mMenuPool.GetActiveCount(); ++liIndex)
            {
                if (mMenuPool.GetActiveAt(liIndex)->GetParent() == lpParent &&
                    _stricmp(mMenuPool.GetActiveAt(liIndex)->GetCaption(), lpcName) == 0)
                    return mMenuPool.GetActiveAt(liIndex);
            }
            return 0;
        }

        Menu* MenuManager::CreateMenu(const char* lpcName, Menu* lpParent)
        {
            Menu* lpMenu = mMenuPool.Allocate();
            if (!lpMenu)
                return 0;

            lpMenu->Prepare(lpcName, lpParent);
            if (lpParent)
                lpParent->AddMenuItem(lpMenu);

            return lpMenu;
        }

        // DWARF CgsMenuManager.cpp:283, local liIndex :286 only; ARTIST inlines it in Open 0x82830BC8 and
        // Close 0x8282FD90, re-reading the matching pool slot to return it (0x82830C2C).
        MenuWindow* MenuManager::FindMenuWindow(const Menu* lpMenu) const
        {
            for (s32 liIndex = 0; liIndex < mWindowPool.GetActiveCount(); ++liIndex)
            {
                if (mWindowPool.GetActiveAt(liIndex)->GetMenu() == lpMenu)
                    return mWindowPool.GetActiveAt(liIndex);
            }
            return 0;
        }

        // X360 0x82819DB0; DWARF CgsMenuManager.cpp:314, local liIndex :317 only (the match is re-read
        // from the pool, 0x82819E20).
        Menu* MenuManager::FindMenu(const MenuItem* lpMenuItem) const
        {
            for (s32 liIndex = 0; liIndex < mMenuPool.GetActiveCount(); ++liIndex)
            {
                if (mMenuPool.GetActiveAt(liIndex)->IsMenuItemAdded(lpMenuItem))
                    return mMenuPool.GetActiveAt(liIndex);
            }
            return 0;
        }

        MenuWindow* MenuManager::CreateMenuWindow(Menu* lpMenu)
        {
            EnsureFreeMenuWindow();
            MenuWindow* lpWindow = mWindowPool.Allocate();
            if (!lpWindow)
                return 0;

            lpWindow->Prepare(lpMenu);
            GetUI().AddWindow(lpWindow);
            GetUI().SetActiveWindow(lpWindow);
            return lpWindow;
        }

        // X360 0x82830BC8; DWARF CgsMenuManager.cpp:419, local lpWindow :422. A window already open for
        // the menu is activated (the fall-through arm, 0x82830C3C); otherwise a new one is created.
        Window* MenuManager::Open(Menu* lpMenu)
        {
            MenuWindow* lpWindow = FindMenuWindow(lpMenu);
            if (lpWindow)
            {
                GetUI().SetActiveWindow(lpWindow);
                return lpWindow;
            }

            return CreateMenuWindow(lpMenu);
        }

        Window* MenuManager::Open(const char* lpcPath, Menu* lpParent)
        {
            Menu* lpMenu = GetMenuFromPath(lpcPath, lpParent);
            return lpMenu ? Open(lpMenu) : 0;
        }

        void MenuManager::Close(Menu* lpMenu)
        {
            MenuWindow* lpWindow = FindMenuWindow(lpMenu);
            if (!lpWindow)
                return;
            GetUI().RemoveWindow(lpWindow);
            mWindowPool.Free(lpWindow);
        }

        void MenuManager::ShowMainMenu()
        {
            Open(mpMainMenu);
        }

        // X360 0x8282FE30; DWARF CgsMenuManager.cpp:514, local liIndex :523 only, GetFirstActive inlined
        // twice (the test, then the close).
        void MenuManager::EnsureFreeMenuWindow()
        {
            if (mWindowPool.GetFreeCount() > 0)
                return;

            for (s32 liIndex = 0; liIndex < mWindowPool.GetActiveCount(); ++liIndex)
            {
                if (!mWindowPool.GetActiveAt(liIndex)->GetMenu()->IsMenuUseful())
                {
                    Close(mWindowPool.GetActiveAt(liIndex)->GetMenu());
                    return;
                }
            }

            if (mWindowPool.GetFirstActive())
                Close(mWindowPool.GetFirstActive()->GetMenu());
        }

        void MenuManager::AddMenuItem(const char* lpcPath, MenuItem* lpMenuItem)
        {
            Menu* lpMenu = CreateMenuPath(lpcPath, 0);
            if (lpMenu)
                lpMenu->AddMenuItem(lpMenuItem);
        }

        // X360 0x8282FF18; DWARF CgsMenuManager.cpp:553, local lpParent :568. The main menu is never deleted;
        // a deleted menu must be empty (assert at line 562, "lpMenu->IsEmpty()"), is closed, leaves its
        // parent (which deletes the parent in turn once it is empty) and returns to the pool.
        void MenuManager::DeleteMenu(Menu* lpMenu)
        {
            if (lpMenu == mpMainMenu)
                return;

            CGS_ASSERT_AT(lpMenu->IsEmpty(), "lpMenu->IsEmpty()", CGS_ARTIST_CGSMENUMANAGER_FILE, 562);
            Close(lpMenu);

            Menu* lpParent = lpMenu->GetParent();
            if (lpParent)
                RemoveMenuItemFromMenu(lpParent, lpMenu);

            mMenuPool.Free(lpMenu);
        }

        // X360 0x82822EB0; DWARF CgsMenuManager.cpp:615 (Menu::IsEmpty inlined): an emptied menu is deleted.
        void MenuManager::RemoveMenuItemFromMenu(Menu* lpMenu, MenuItem* lpMenuItem)
        {
            lpMenu->RemoveMenuItem(lpMenuItem);
            if (lpMenu->IsEmpty())
                DeleteMenu(lpMenu);
        }

        // DecFIGS CgsMenuManager.cpp:638-647 calls FindMenu, RemoveMenuItem, IsEmpty and
        // DeleteMenu. ARTIST 0x8282FFC8 inlines Menu::RemoveMenuItem and Menu::IsEmpty.
        void MenuManager::RemoveMenuItem(MenuItem* lpMenuItem)
        {
            Menu* lpMenu = FindMenu(lpMenuItem);
            if (lpMenu)
            {
                lpMenu->RemoveMenuItem(lpMenuItem);
                if (lpMenu->IsEmpty())
                    DeleteMenu(lpMenu);
            }
        }

        bool MenuManager::IsMenuItemAdded(MenuItem* lpMenuItem) const
        {
            return FindMenu(lpMenuItem) != 0;
        }

        // X360 0x82819E30; DWARF CgsMenuManager.cpp:345, locals lpcStart :360 / lpcEnd :361, liLength :373,
        // lacName :377 / lpSubMenu :382. A null or empty path is the main menu (0x82819F14); a segment
        // with no matching sub-menu fails the lookup.
        Menu* MenuManager::GetMenuFromPath(const char* lpcPath, Menu* lpParent)
        {
            if (!lpcPath || !*lpcPath)
                return mpMainMenu;

            if (!lpParent)
                lpParent = mpMainMenu;

            const char* lpcStart = lpcPath;
            const char* lpcEnd = lpcPath;
            while (*lpcStart)
            {
                while (*lpcEnd != '\0' && *lpcEnd != '\\' && *lpcEnd != '/')
                    ++lpcEnd;

                s32 liLength = static_cast<s32>(lpcEnd - lpcStart);
                if (liLength > 0)
                {
                    char lacName[256];
                    strncpy(lacName, lpcStart, liLength);
                    lacName[liLength] = '\0';

                    Menu* lpSubMenu = FindSubMenu(lacName, lpParent);
                    if (!lpSubMenu)
                        return 0;
                    lpParent = lpSubMenu;
                }

                if (*lpcEnd)
                    ++lpcEnd;
                lpcStart = lpcEnd;
            }
            return lpParent;
        }

        // X360 0x82819F20: the containing menu's path, or the empty string (callers append the leaf).
        void MenuManager::GetMenuItemPath(const MenuItem* lpMenuItem, char* lpcPathOut, s32 liSize)
        {
            Menu* lpMenu = FindMenu(lpMenuItem);
            if (lpMenu)
            {
                lpMenu->GetPath(lpcPathOut, liSize);
            }
            else
            {
                lpcPathOut[0] = '\0';
            }
        }

        void MenuManager::ReplaceMenuItem(MenuItem* lpOld, MenuItem* lpNew)
        {
            Menu* lpMenu = FindMenu(lpOld);
            if (lpMenu)
                lpMenu->ReplaceMenuItem(lpOld, lpNew);
        }

        // X360 0x82829758; DWARF CgsMenuManager.cpp:731 (parameters lpMenuItemReference / lpMenuItem, locals
        // lpMenuReference :734 / lpMenu :735). ARTIST tests neither lookup for null.
        void MenuManager::MoveItemAfter(MenuItem* lpMenuItemReference, MenuItem* lpMenuItem)
        {
            Menu* lpMenuReference = FindMenu(lpMenuItemReference);
            Menu* lpMenu = FindMenu(lpMenuItem);
            if (lpMenuReference != lpMenu)
                lpMenu->RemoveMenuItem(lpMenuItem);
            lpMenuReference->AddMenuItemAfter(lpMenuItemReference, lpMenuItem);
        }

        void MenuManager::SplitPath(const char* lpcMenuItemPath, char* lpcPath,
                                    char* lpcMenuItem, s32 liSize)
        {
            // DWARF CgsMenuManager.cpp:761, local lpcTemp :767 and two strrchr calls; ARTIST inlines it in
            // OpenWindowFromPath 0x82819F80: the whole path is copied first, then split at its last '/'
            // (else its last '\\'); with no separator the path is the item name and the menu path is empty.
            DebugUI::SafeStringCopy(lpcPath, lpcMenuItemPath, liSize);
            char* lpcTemp = strrchr(lpcPath, '/');
            if (!lpcTemp)
                lpcTemp = strrchr(lpcPath, '\\');

            if (!lpcTemp)
            {
                DebugUI::SafeStringCopy(lpcMenuItem, lpcPath, liSize);
                lpcPath[0] = '\0';
            }
            else
            {
                *lpcTemp = '\0';
                DebugUI::SafeStringCopy(lpcMenuItem, lpcTemp + 1, liSize);
            }
        }

        // X360 0x82819F80; DWARF CgsMenuManager.cpp:803, locals lacPath :806 / lacMenuItem :807,
        // lpMenu :811, lpMenuItem :818.
        Window* MenuManager::OpenWindowFromPath(const char* lpcMenuItemPath)
        {
            char lacPath[256];
            char lacMenuItem[256];
            SplitPath(lpcMenuItemPath, lacPath, lacMenuItem, sizeof(lacPath));

            Menu* lpMenu = GetMenuFromPath(lacPath, 0);
            if (!lpMenu)
                return 0;

            MenuItem* lpMenuItem = lpMenu->FindMenuItemByName(lacMenuItem);
            if (!lpMenuItem)
                return 0;

            return lpMenuItem->OpenAsWindow();
        }
    }
}
