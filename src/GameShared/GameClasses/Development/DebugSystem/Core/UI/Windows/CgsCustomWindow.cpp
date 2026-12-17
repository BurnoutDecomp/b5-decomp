#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Windows/CgsCustomWindow.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenu.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenuManager.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"

#include <cstring>

// CgsDev::DebugUI::CustomWindow + CustomWindowMenuItem. Reconstructed from ARTIST
// (Update 0x82830FD0, Register 0x82829E48, GetMenuPath 0x8281A0F8 and the menu-item
// functions at 0x828169A8/0x82829ED8/0x82829F10/0x82829F78).

namespace CgsDev
{
    namespace DebugUI
    {
        // --- CustomWindowMenuItem ---
        void CustomWindowMenuItem::Prepare(Window* lpWindow)
        {
            MenuItem::Prepare();
            mpWindow = lpWindow;
        }

        void CustomWindowMenuItem::Update(f32 /*lfTimeStep*/, InputEvent leEvent)
        {
            if (leEvent == E_INPUTEVENT_SELECT)
                OpenAsWindow();
        }

        void CustomWindowMenuItem::Render(Debug2DImmediateRender* lpRender, f32 lfX, f32 lfY,
                                          bool lbSelected, f32 lfItemWidth)
        {
            RenderMenuItemText(lpRender, mpWindow->GetCaption(), lfX, lfY, mfWidth, mfHeight,
                               lbSelected, lfItemWidth);
        }

        void CustomWindowMenuItem::ComputeSize()
        {
            ComputeSizeFromText(mpWindow->GetCaption());
        }

        bool CustomWindowMenuItem::IsUseful() const { return true; }

        void CustomWindowMenuItem::GetDisplayName(char* lpcBuffer, s32 liBufferLen) const
        {
            if (liBufferLen <= 0)
                return;
            std::strncpy(lpcBuffer, mpWindow->GetCaption(), static_cast<size_t>(liBufferLen - 1));
            lpcBuffer[liBufferLen - 1] = '\0';
        }

        Window* CustomWindowMenuItem::OpenAsWindow()
        {
            // ARTIST reloads DebugManager::mpInstance after the AddWindow call (0x82829FD8) and holds the
            // global's address, not the UI pointer, across it: GetUI() is evaluated at each use.
            if (!GetUI().IsWindowAdded(mpWindow))
                GetUI().AddWindow(mpWindow);
            GetUI().SetActiveWindow(mpWindow);
            return mpWindow;
        }

        // --- CustomWindow ---
        void CustomWindow::Prepare(f32 lfWidth, f32 lfHeight, const char* lpcCaption,
                                   const char* lpcMenuPath, s32 lxFlags)
        {
            Window::Prepare(lfWidth, lfHeight, lpcCaption, lxFlags);
            mMenuItem.Prepare(this);
            if (lpcMenuPath)
                Register(lpcMenuPath);
        }

        // X360 0x82830FD0 (DWARF local lpMenu :110). ARTIST tests the event once (2, then 3: the jump order of a two-case
        // switch) and keeps no copy of it across the calls. The CLOSE arm is laid out first and the BACK arm's pinned case
        // joins the CLOSE arm's modal tail at 0x82831030, so each arm carries its own pinned / modal test and only BACK
        // opens the menu (0x82831064..0x828310A0).
        void CustomWindow::Update(f32 /*lfTimeStep*/, InputEvent leEvent)
        {
            switch (leEvent)
            {
            case E_INPUTEVENT_CLOSE:
                if (IsPinned())
                {
                    if (!IsModal())
                        GetUI().SetActiveWindow(GetUI().GetNextActiveWindow(this));
                }
                else
                {
                    GetUI().RemoveWindow(this);
                }
                break;
            case E_INPUTEVENT_BACK:
                if (IsPinned())
                {
                    if (!IsModal())
                        GetUI().SetActiveWindow(GetUI().GetNextActiveWindow(this));
                }
                else
                {
                    GetUI().RemoveWindow(this);
                    Menu* lpMenu = GetUI().GetMenuManager().FindMenu(&mMenuItem);
                    if (lpMenu)
                        GetUI().GetMenuManager().Open(lpMenu);
                }
                break;
            default:
                break;
            }
        }

        // X360 0x82829E48 (DWARF parameter lpcPath, no locals): a window not yet in a menu is added
        // under the menu its path names (Menu::AddMenuItem inlined).
        void CustomWindow::Register(const char* lpcPath)
        {
            if (!GetUI().GetMenuManager().FindMenu(&mMenuItem))
                GetUI().GetMenuManager().AddMenuItem(lpcPath, &mMenuItem);
        }

        void CustomWindow::Unregister()
        {
            GetUI().GetMenuManager().RemoveMenuItem(&mMenuItem);
        }

        // X360 0x8281A0F8 (DWARF parameters lpcPathOut / liSize): the buffer is cleared without a size
        // test; the caption is read through its inline accessor (signed cmpwi 0x8281A148) at each use.
        void CustomWindow::GetMenuPath(char* lpcPathOut, s32 liSize)
        {
            Menu* lpMenu = GetUI().GetMenuManager().FindMenu(&mMenuItem);
            if (lpMenu)
                lpMenu->GetPath(lpcPathOut, liSize);
            else
                lpcPathOut[0] = '\0';

            if (GetCaption() && GetCaption()[0])
            {
                DebugUI::SafeStringCat(lpcPathOut, "/", liSize);
                DebugUI::SafeStringCat(lpcPathOut, GetCaption(), liSize);
            }
        }
    }
}
