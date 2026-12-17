#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenuWindow.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenu.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenuManager.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include <cstdio>
#include <cstdlib>
#include <typeinfo>
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Functions/CgsMenuItemFunction.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Functions/CgsFunction.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"

// CgsDev::DebugUI::MenuWindow - the on-screen window that renders an open Menu. The manager-path
// bodies (ctor + Prepare + the Menu accessor) are reconstructed from the DecFIGS DWARF
// (Development/DebugSystem/Core/UI/Menu/CgsMenuWindow.h) and the pool element-ctor + MenuManager
// pairing. The display/navigation virtuals (Update/Render and the path/selected-item overrides that
// draw the menu through Debug2DImmediateRender) are the menu-render follow-on; they are stubbed for
// the vtable link, consistent with the rest of the menu family (Menu/MenuItem rows), and are dead in
// the bounded build (no MenuWindow is ticked or drawn).

namespace CgsDev
{
    namespace DebugUI
    {
        // DecFIGS CgsMenuWindow.cpp:46. ARTIST 0x82829880 loads the pointer
        // at 0x82F319B0 to the string at 0x820DBD84.
        const char* MenuWindow::KPC_EMPTYMENU = "(empty)";

        // Pool element ctor: a freshly pooled window owns no menu until Prepare pairs it with one.
        MenuWindow::MenuWindow()
            : Window()
            , mpMenu(0)
        {
        }

        // MenuManager pairs the pooled window with the Menu it displays. The window is sized 10x10
        // and takes the menu's caption; an empty caption suppresses the caption bar (X360 0x8282EAA8:
        // Window::Prepare(10, 10, macCaption, *macCaption ? 0 : KX_FLAGNOCAPTION) then store mpMenu).
        void MenuWindow::Prepare(Menu* lpMenu)
        {
            // ARTIST (0x8282EAC4 addic. r6,r30,0x10 / beq; lbz 0(r6)) tests the caption pointer itself and
            // passes the same register on: the DWARF lists no local, so GetCaption() is read at each use.
            Window::Prepare(10.0f, 10.0f, lpMenu->GetCaption(),
                            (lpMenu->GetCaption() && *lpMenu->GetCaption() != '\0') ? KX_FLAGNORMAL : KX_FLAGNOCAPTION);
            mpMenu = lpMenu;
        }

        Menu* MenuWindow::GetMenu() const { return mpMenu; }

        // X360 0x82830C68 (DWARF CgsMenuWindow.cpp:100 leMenuItemEvent, :116 lpParent, :180-182 lfBorder / lfWidth /
        // lfHeight, :193 / :225 lpMenuItem, :212 lfCaptionWidth; calls Menu::IsEmpty, DebugLinkedList GetFirst / GetNext,
        // rw::math::vpu::Max<float> x2, Window::GetWidth, Menu::GetParent). ARTIST switches on (event - 1) through a seven
        // entry jump table (0x82830CB0): BACK and CLOSE close or hand over the window, CURSORUP / CURSORDOWN move the
        // selection, and only SELECT / CURSORLEFT / CURSORRIGHT reach the selected row (r28 = the event, 0x82830DD4);
        // every other event reaches it as NONE. The layout then recomputes the window size and updates the rows.
        void MenuWindow::Update(f32 lfTimeStep, InputEvent leEvent)
        {
            InputEvent leMenuItemEvent = E_INPUTEVENT_NONE;

            switch (leEvent)
            {
            case E_INPUTEVENT_BACK:
                // 0x82830CCC..0x82830D60: the window is never laid out again after BACK.
                if (IsPinned())
                {
                    if (!IsModal())
                        GetUI().SetActiveWindow(GetUI().GetNextActiveWindow(this));
                }
                else
                {
                    Menu* lpParent = mpMenu->GetParent();
                    GetUI().GetMenuManager().Close(mpMenu);
                    if (lpParent)
                        GetUI().GetMenuManager().Open(lpParent);
                }
                return;

            case E_INPUTEVENT_CLOSE:
                // 0x82830D64..0x82830DB8: CLOSE falls through to the layout.
                if (IsPinned())
                {
                    if (!IsModal())
                        GetUI().SetActiveWindow(GetUI().GetNextActiveWindow(this));
                }
                else
                {
                    GetUI().GetMenuManager().Close(mpMenu);
                }
                break;

            case E_INPUTEVENT_CURSORUP:
                mpMenu->SelectPreviousMenuItem();
                break;
            case E_INPUTEVENT_CURSORDOWN:
                mpMenu->SelectNextMenuItem();
                break;
            case E_INPUTEVENT_SELECT:
            case E_INPUTEVENT_CURSORLEFT:
            case E_INPUTEVENT_CURSORRIGHT:
                leMenuItemEvent = leEvent;
                break;
            default:
                break;
            }

            // The border is read once (0x82830DF8 / 0x82830DFC, 2.0f at 0x82001D9C); the metrics are re-read through
            // the debug UI at each later use, as the DWARF lists no metrics local.
            const f32 lfBorder = GetMetrics().mfWindowBorderSize * 2.0f;
            f32 lfWidth;
            f32 lfHeight;

            if (mpMenu->IsEmpty())
            {
                lfWidth = Get2DRenderer()->CalcTextWidth(KPC_EMPTYMENU, GetMetrics().mfTextSize) + lfBorder;
                lfHeight = GetMetrics().mfTextSize;
            }
            else
            {
                lfWidth = 0.0f;
                lfHeight = 0.0f;
                for (MenuItem* lpMenuItem = mpMenu->mMenuItems.GetFirst(); lpMenuItem;
                     lpMenuItem = mpMenu->mMenuItems.GetNext(lpMenuItem))
                {
                    if (lpMenuItem->IsVisible())
                    {
                        lpMenuItem->ComputeSize();
                        lfHeight = lpMenuItem->GetHeight() + lfHeight;
                        lfWidth = rw::math::vpu::Max(lfWidth, lpMenuItem->GetWidth() + lfBorder);
                    }
                }
            }

            if (GetCaption() && (GetFlags() & KX_FLAGNOCAPTION) == 0)
            {
                const f32 lfCaptionWidth =
                    Get2DRenderer()->CalcTextWidth(GetCaption(), GetMetrics().mfTextSize) + lfBorder;
                lfWidth = rw::math::vpu::Max(lfCaptionWidth, lfWidth);
            }

            if (lfWidth < GetWidth() && GetWidth() - lfWidth < 8.0f)
                lfWidth = GetWidth();
            SetSize(lfWidth, lfHeight + lfBorder);

            for (MenuItem* lpMenuItem = mpMenu->mMenuItems.GetFirst(); lpMenuItem;
                 lpMenuItem = mpMenu->mMenuItems.GetNext(lpMenuItem))
                if (lpMenuItem != mpMenu->mpCurrentMenuItem)
                    lpMenuItem->Update(lfTimeStep, E_INPUTEVENT_NONE);

            if (mpMenu->mpCurrentMenuItem)
                mpMenu->mpCurrentMenuItem->Update(lfTimeStep, leMenuItemEvent);
        }

        // X360 0x828297F0. Window chrome first, followed by each visible menu row at the client inset.
        void MenuWindow::Render(Debug2DImmediateRender* lp2dRender)
        {
            Window::Render(lp2dRender);

            f32 lfX = GetX() + GetMetrics().mfWindowBorderSize;
            f32 lfY = GetY() + GetMetrics().mfWindowBorderSize;

            if (mpMenu->IsEmpty())
            {
                // ARTIST 0x82829888 reads DebugUI +0x3C (Palette +0x24).
                lp2dRender->DrawText(KPC_EMPTYMENU, lfX, lfY, GetMetrics().mfTextSize,
                                     GetPalette().mColourDisabledText);
            }
            else
            {
                for (MenuItem* lpMenuItem = mpMenu->mMenuItems.GetFirst(); lpMenuItem;
                     lpMenuItem = mpMenu->mMenuItems.GetNext(lpMenuItem))
                {
                    if (lpMenuItem->IsVisible())
                    {
                        // ARTIST 0x82829918 uses the border scale at 0x82001D9C.
                        lpMenuItem->Render(lp2dRender, lfX, lfY, lpMenuItem == mpMenu->mpCurrentMenuItem,
                                           GetWidth() - GetMetrics().mfWindowBorderSize * 2.0f);
                        lfY += lpMenuItem->GetHeight();
                    }
                }
            }
        }

        void MenuWindow::GetMenuPath(char* lpcBuffer, s32 liBufferLen)
        {
            mpMenu->GetPath(lpcBuffer, liBufferLen);
        }
        // X360 0x82816560: forward to the open menu's selected row. If the menu has a current item
        // it tail-calls that item's GetItemString (Menu::GetSelectedItemString does exactly this);
        // otherwise it writes an empty string. No buffer guard in the binary.
        void MenuWindow::GetSelectedItemString(char* lpcBuffer, s32 liBufferLen) const
        {
            mpMenu->GetSelectedItemString(lpcBuffer, liBufferLen);
        }
    }
}
