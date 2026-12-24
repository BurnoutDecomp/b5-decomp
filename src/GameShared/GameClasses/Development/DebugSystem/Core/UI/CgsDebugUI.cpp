#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"

#include <string.h>  // strncpy - the X360 SafeStringCopy/SafeStringCat bodies call it directly
#include <cstdlib>
#include <cstdio>
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenu.h"

#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"  // DebugManagerConstructParameters
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsWindow.h"     // Window (mWindowList element - Add/Remove/IsAdded)
#include "GameShared/GameClasses/Core/CgsAssert.h"                                // CGS_ASSERT (Get2DRenderer guard)
#include "GameShared/GameClasses/Development/DebugSystem/Controller/CgsDebugController.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"  // rw::math::vpu::Abs

// Complete element types for the three DebugStaticPool<T>::Allocate instantiations below: the
// pool template (DebugStaticPool, in CgsDebugCollections.h, transitively included via CgsDebugUI.h)
// only reaches the elements by pointer, but the explicit instantiations need the full types.
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/CgsMenuItemVariable.h"  // MenuItemVariable
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenuWindow.h"             // MenuWindow
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/CgsVariable.h"          // VariableMetadata
#define CGS_ARTIST_CGSDEBUGUI_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Core/UI/CgsDebugUI.cpp"
#define CGS_ARTIST_CGSDEBUGUI_HEADER "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Core/UI/CgsDebugUI.h"
// CgsDev::DebugUI::DebugUI - the manager accessors every DebugComponent / manager reaches through
// GetUI(). The X360 reads them as fixed sub-objects of the UI singleton (MenuManager@+228,
// VariableManager@+272, FunctionManager@+332); here they are the named by-value members. The rest of
// the DebugUI surface (window stack, render, console, ...) is the UI follow-on.

namespace CgsDev
{
    namespace DebugUI
    {
        // The accessors are header-inline: neither ARTIST nor PS3 DecFIGS holds a body for any of them.










        // X360 0x8282FA50. Copy the default palette/metrics, seed the cascade position, construct the
        // controller and managers, initialize the console/script/command members, then register the
        // built-in Text Size variable. ScriptInterface::Construct and CommandWindow::Construct retain
        // the typed effects of the X360's inlined alias/binding loops and tail stores.
        void DebugUI::Construct(const DebugManagerConstructParameters* lpConstructParameters)
        {
            // ARTIST 0x8282FA78..0x8282FA88 clears the window state first (the list's Clear is the
            // fourth store, 0x8282FA88); mp2dRender is not stored here.
            mpActiveWindow = 0;
            mbVisible      = false;
            mbRunAutoExec  = true;
            mWindowList.Clear();

            mPalette = Palette::DEFAULT;
            mMetrics = Metrics::DEFAULT;   // X360 memcpy's the default metrics into the UI here

            // X360 seeds the cascade position from the just-copied metrics defaults
            // (lfs f0,0x70(r31) / lfs f13,0x74(r31) -> stfs this+8/this+0xC), i.e. the screen
            // border insets carried in mMetrics after the DEFAULT copy above.
            mfCascadeX     = mMetrics.mfScreenBorderLeft;
            mfCascadeY     = mMetrics.mfScreenBorderTop;

            mController.Construct(&mMetrics);

            mMenuManager.Construct(lpConstructParameters);
            mVariableManager.Construct(lpConstructParameters);
            mFunctionManager.Construct(lpConstructParameters);
            mConsole.Construct(lpConstructParameters);
            mScriptInterface.Construct();
            mCommandWindow.Construct();

            mVariableManager.RegisterVariable(&mMetrics.mfTextSize,
                                              "Core/Debug/Settings", "Text Size");
        }

        // X360 CgsDebugUI.cpp:345 is empty (the debug allocator owns the managers' pool backing).
        void DebugUI::Destruct() {}

        // ARTIST 0x82828ED8 checks the added window's no-focus flag before activating it.
        void DebugUI::AddWindow(Window* lpWindow)
        {
            mWindowList.Add(lpWindow);
            if (!mpActiveWindow && !(lpWindow->GetFlags() & Window::KX_FLAGNOFOCUS))
                SetActiveWindow(lpWindow);
            UpdateCascadePosition(true);
            mbVisible = true;
        }
        void DebugUI::RemoveWindow(Window* lpWindow)
        {
            if (lpWindow == mpActiveWindow)  // FAKEMATCH: ARTIST compares the argument first.
            {
                lpWindow->OnLostFocus();
                mpActiveWindow = GetPreviousActiveWindow(lpWindow);
                if (mpActiveWindow == lpWindow)
                    mpActiveWindow = 0;
                else
                    mpActiveWindow->OnGetFocus();
            }
            mWindowList.Remove(lpWindow);
            UpdateCascadePosition(false);
        }
        bool DebugUI::IsWindowAdded(Window* lpWindow){ return mWindowList.IsAdded(lpWindow); }

        void DebugUI::SetGamePad(CgsDev::DebugManagerPad* lpPad)
        {
            mController.SetGamePad(lpPad);
        }

        const Window* DebugUI::GetActiveWindow() const { return mpActiveWindow; }

        // DWARF CgsDebugUI.cpp GetNextWindow / GetPreviousWindow inline only the list's wrap helpers
        // (GetNextWrap + GetFirst; GetPreviousWrap + IsAdded + GetLast): a null window already maps to the
        // list head through DebugLinkedList::GetNext / GetPrevious (ARTIST GetNextActiveWindow 0x8281AE78).
        Window* DebugUI::GetNextWindow(Window* lpWindow)
        {
            return mWindowList.GetNextWrap(lpWindow);
        }

        Window* DebugUI::GetPreviousWindow(Window* lpWindow)
        {
            return mWindowList.GetPreviousWrap(lpWindow);
        }

        // X360 0x8281AE78; DWARF CgsDebugUI.cpp local lpNextWindow :581. ARTIST does not test the first
        // candidate for null.
        Window* DebugUI::GetNextActiveWindow(Window* lpWindow)
        {
            Window* lpNextWindow = GetNextWindow(lpWindow);
            while (!lpNextWindow->CanActivate())
            {
                if (lpNextWindow == lpWindow)
                    break;
                lpNextWindow = GetNextWindow(lpNextWindow);
            }
            return lpNextWindow;
        }

        // X360 0x8282E448; DWARF CgsDebugUI.cpp:604, local lpPreviousWindow :607.
        Window* DebugUI::GetPreviousActiveWindow(Window* lpWindow)
        {
            Window* lpPreviousWindow = GetPreviousWindow(lpWindow);
            while (!lpPreviousWindow->CanActivate())
            {
                if (lpPreviousWindow == lpWindow)
                    break;
                lpPreviousWindow = GetPreviousWindow(lpPreviousWindow);
            }
            return lpPreviousWindow;
        }

        // DWARF CgsDebugUI.cpp:666: local lpPrevActiveWindow. ARTIST's modal test materialises the bool
        // (0x82822840 li r11,1 / 0x82822848 li r11,0 / clrlwi / cmplwi): HasModalWindow() (DWARF cpp:811)
        // inlined. DecFIGS B23748-B23758 reads the current active window at cpp:685 and keeps
        // that argument for the cleared-focus comparison at cpp:691 (ARTIST 0x82822868).
        void DebugUI::SetActiveWindow(Window* lpWindow)
        {
            Window* lpPrevActiveWindow = mpActiveWindow;
            if (lpWindow)
                CGS_ASSERT_AT(lpWindow->CanActivate(), "lpWindow->CanActivate()", CGS_ARTIST_CGSDEBUGUI_FILE, 672);

            if (HasModalWindow())
                return;

            if (!lpWindow)
            {
                lpWindow = mpActiveWindow;
                mpActiveWindow = GetNextActiveWindow(lpWindow);
                if (lpWindow == mpActiveWindow)
                    mpActiveWindow = 0;
            }
            else
                mpActiveWindow = lpWindow;

            if (lpPrevActiveWindow != mpActiveWindow)
            {
                if (lpPrevActiveWindow)
                    lpPrevActiveWindow->OnLostFocus();
                if (mpActiveWindow)
                    mpActiveWindow->OnGetFocus();
            }
        }

        bool DebugUI::HasModalWindow() const
        {
            return mpActiveWindow && mpActiveWindow->IsModal();
        }

        void DebugUI::GetCascadePosition(const Window* lpWindow, f32& lrfX, f32& lrfY)
        {
            lrfX = mfCascadeX;
            lrfY = mfCascadeY;
            if ((lpWindow->GetFlags() & Window::KX_FLAGNOCAPTION) == 0)
                lrfY += mMetrics.mfWindowBorderSize + mMetrics.mfTextSize;
        }

        void DebugUI::UpdateCascadePosition(bool lbOpeningWindow)
        {
            // DWARF CgsDebugUI.cpp:753, locals lfMinX :756 / lfMinY :757 / lfMaxX :758 / lfMaxY :759 /
            // lfDirection :762 (ARTIST 0x82815F18).
            f32 lfMinX = mMetrics.mfScreenBorderLeft;
            f32 lfMinY = mMetrics.mfScreenBorderTop;
            f32 lfMaxX = mMetrics.mfScreenWidth * 0.5f;
            f32 lfMaxY = mMetrics.mfScreenHeight * 0.5f;

            f32 lfDirection = lbOpeningWindow ? 1.0f : -1.0f;
            mfCascadeX += mMetrics.mfCascadeStep * lfDirection;
            mfCascadeY += mMetrics.mfCascadeStep * lfDirection;

            if (mfCascadeX > lfMaxX)
                mfCascadeX = lfMinX;
            else if (mfCascadeX < lfMinX)
                mfCascadeX = lfMaxX;
            if (mfCascadeY > lfMaxY)
                mfCascadeY = lfMinY;
            else if (mfCascadeY < lfMinY)
                mfCascadeY = lfMaxY;
        }

        // DecFIGS CgsDebugUI.cpp:911 and ARTIST 0x828228D0.
        void DebugUI::DockWindow(Window* lpDockWindow, DockEdge leDockEdge)
        {
            CGS_ASSERT_AT(lpDockWindow, "lpDockWindow", CGS_ARTIST_CGSDEBUGUI_FILE, 914);
            if ((lpDockWindow->GetFlags() &
                 (Window::KX_FLAGPINNED | Window::KX_FLAGNOFOCUS | Window::KX_FLAGNOCLAMPTOSCREEN)) != 0)
            {
                return;
            }

            f32 lfStartX;
            f32 lfStartY;
            f32 lfDx;
            f32 lfDy;
            f32 lfAlignX;
            f32 lfAlignY;
            f32 lfStepSign;
            const f32 lfMaxX = mMetrics.mfScreenWidth - mMetrics.mfScreenBorderRight;
            const f32 lfMaxY = mMetrics.mfScreenHeight - mMetrics.mfScreenBorderBottom;

            // ARTIST 0x8282293C..0x8282297C: a four-entry jump table, so the top edge has its own label beside the default;
            // both arms hold the same values and share the block 0x82822A04, after the right edge's.
            switch (leDockEdge)
            {
            case E_DOCKEDGE_TOP:
                lfStartX = mMetrics.mfScreenBorderLeft;
                lfStartY = mMetrics.mfScreenBorderTop;
                lfDx = 1.0f;
                lfDy = 0.0f;
                lfAlignX = 0.0f;
                lfAlignY = 0.0f;
                lfStepSign = 1.0f;
                break;
            case E_DOCKEDGE_BOTTOM:
                lfStartX = mMetrics.mfScreenBorderLeft;
                lfStartY = lfMaxY;
                lfDx = 1.0f;
                lfDy = 0.0f;
                lfAlignX = 0.0f;
                lfAlignY = 1.0f;
                lfStepSign = -1.0f;
                break;
            case E_DOCKEDGE_LEFT:
                lfStartX = mMetrics.mfScreenBorderLeft;
                lfStartY = mMetrics.mfScreenBorderTop;
                lfDx = 0.0f;
                lfDy = 1.0f;
                lfAlignX = 0.0f;
                lfAlignY = 0.0f;
                lfStepSign = 1.0f;
                break;
            case E_DOCKEDGE_RIGHT:
                lfStartX = lfMaxX;
                lfStartY = mMetrics.mfScreenBorderTop;
                lfDx = 0.0f;
                lfDy = 1.0f;
                lfAlignX = 1.0f;
                lfAlignY = 0.0f;
                lfStepSign = -1.0f;
                break;
            default:
                lfStartX = mMetrics.mfScreenBorderLeft;
                lfStartY = mMetrics.mfScreenBorderTop;
                lfDx = 1.0f;
                lfDy = 0.0f;
                lfAlignX = 0.0f;
                lfAlignY = 0.0f;
                lfStepSign = 1.0f;
                break;
            }

            bool lbFailed = false;
            f32 lfX = lfStartX;
            f32 lfY = lfStartY;
            f32 lfMaxWidth = 0.0f;
            f32 lfMaxHeight = 0.0f;
            while (!lbFailed)
            {
                // ARTIST 0x82822A54 loads the 16.0f search tolerance from 0x82004000.
                Window* lpWindow = FindWindowNearPosition(lfX, lfY, lfAlignX, lfAlignY, 16.0f, lpDockWindow);
                if (!lpWindow)
                {
                    lpDockWindow->SetPosition(lfX - lpDockWindow->GetWidth() * lfAlignX,
                        lfY + lpDockWindow->CalcCaptionHeight() - lpDockWindow->GetHeight() * lfAlignY);
                    lpDockWindow->ClampToScreen();
                    break;
                }

                const f32 lfWindowScreenWidth = lpWindow->CalcScreenWidth();
                const f32 lfWindowScreenHeight = lpWindow->CalcScreenHeight();
                if (lfWindowScreenWidth > lfMaxWidth)
                    lfMaxWidth = lfWindowScreenWidth;
                if (lfWindowScreenHeight > lfMaxHeight)
                    lfMaxHeight = lfWindowScreenHeight;

                lfX += lfWindowScreenWidth * lfDx;
                lfY += lfWindowScreenHeight * lfDy;
                if (lfX < mMetrics.mfScreenBorderLeft || lfX > lfMaxX ||
                    lfY < mMetrics.mfScreenBorderTop || lfY > lfMaxY)
                {
                    // The wrap advances across the edge by the largest window (0x82822B18-0x82822B24).
                    lfStartX += lfDy * lfMaxWidth * lfStepSign;
                    lfStartY += lfDx * lfMaxHeight * lfStepSign;
                    lfX = lfStartX;
                    lfY = lfStartY;
                    if (lfX < mMetrics.mfScreenBorderLeft || lfX > lfMaxX ||
                        lfY < mMetrics.mfScreenBorderTop || lfY > lfMaxY)
                        lbFailed = true;
                }
            }
        }

        // DecFIGS CgsDebugUI.cpp:1064-1096. ARTIST 0x82817AC8 walks the same list and checks
        // the aligned point against both axes. DockWindow calls it at 0x82822A64.
        Window* DebugUI::FindWindowNearPosition(f32 lfX, f32 lfY, f32 lfAlignX, f32 lfAlignY,
                                                f32 lfTolerance, Window* lpWindowToIgnore)
        {
            for (Window* lpWindow = mWindowList.GetFirst(); lpWindow; lpWindow = mWindowList.GetNext(lpWindow))
            {
                if (lpWindow == lpWindowToIgnore || (lpWindow->GetFlags() & Window::KX_FLAGNOCLAMPTOSCREEN))
                    continue;

                const f32 lfWindowX = lpWindow->GetX() + lpWindow->GetWidth() * lfAlignX;
                const f32 lfWindowY = lpWindow->GetY() + lpWindow->GetHeight() * lfAlignY - lpWindow->CalcCaptionHeight();
                const f32 lfDx = rw::math::vpu::Abs(lfX - lfWindowX);
                const f32 lfDy = rw::math::vpu::Abs(lfY - lfWindowY);
                if (lfDx < lfTolerance && lfDy < lfTolerance)
                    return lpWindow;
            }
            return 0;
        }

        void DebugUI::ShowErrorMessage(const char* lpcMessage)
        {
            mbVisible = true;
            mErrorWindow.Prepare(lpcMessage);
        }

        void DebugUI::SetMetrics(const Metrics& lrMetrics)
        {
            mMetrics = lrMetrics;
        }

        void DebugUI::SetPalette(const Palette& lrPalette)
        {
            mPalette = lrPalette;
        }

        DebugManager& DebugUI::GetDebugManager() const
        {
            return *DebugManager::GetInstance();
        }

        void DebugUI::Update(f32 lfTimeStep)
        {
            // X360 0x82833EE4..0x82833F00 skips when this byte is nonzero, then
            // stores 1 after execution. Construct seeds 1 in ARTIST: preserve its
            // disabled startup-script default; scripts remain available through EXEC.
            if (!mbRunAutoExec)
            {
                mScriptInterface.ExecuteScript("autoexec.txt");
                mbRunAutoExec = true;
            }

            mController.Update(lfTimeStep);
            const InputEvent leEvent = mController.GetInputEvent();
            InputEvent leWindowInputEvent = E_INPUTEVENT_NONE;

            switch (leEvent)
            {
            case E_INPUTEVENT_TOGGLEPIN:
                if (mpActiveWindow)
                    mpActiveWindow->TogglePin();
                break;
            case E_INPUTEVENT_TOGGLECONSOLE:
                mCommandWindow.ToggleShow();
                mbVisible |= mCommandWindow.IsVisible();
                break;
            case E_INPUTEVENT_MAINMENU:
                if (!HasModalWindow())
                {
                    mbVisible = true;
                    mMenuManager.ShowMainMenu();
                }
                break;
            case E_INPUTEVENT_TOGGLEUI:
                if (!HasModalWindow())
                {
                    mbVisible = !mbVisible;
                    if (mbVisible && mWindowList.GetCount() == 0)
                        mMenuManager.ShowMainMenu();
                }
                break;
            case E_INPUTEVENT_NEXTWINDOW:
                // ARTIST 0x828340B4-0x82834100: the modal test comes first and the next window is passed
                // to SetActiveWindow without a null test.
                if (!HasModalWindow() && mpActiveWindow)
                    SetActiveWindow(GetNextActiveWindow(mpActiveWindow));
                break;
            case E_INPUTEVENT_PREVWINDOW:
                if (!HasModalWindow() && mpActiveWindow)
                    SetActiveWindow(GetPreviousActiveWindow(mpActiveWindow));
                break;
            case E_INPUTEVENT_DOCKTOP:
                // ARTIST 0x82834154-0x828341F0: one arm per edge (li r5, 0/1/2/3), no null test on the
                // next window.
                if (mpActiveWindow)
                {
                    DockWindow(mpActiveWindow, E_DOCKEDGE_TOP);
                    SetActiveWindow(GetNextActiveWindow(mpActiveWindow));
                }
                break;
            case E_INPUTEVENT_DOCKBOTTOM:
                if (mpActiveWindow)
                {
                    DockWindow(mpActiveWindow, E_DOCKEDGE_BOTTOM);
                    SetActiveWindow(GetNextActiveWindow(mpActiveWindow));
                }
                break;
            case E_INPUTEVENT_DOCKLEFT:
                if (mpActiveWindow)
                {
                    DockWindow(mpActiveWindow, E_DOCKEDGE_LEFT);
                    SetActiveWindow(GetNextActiveWindow(mpActiveWindow));
                }
                break;
            case E_INPUTEVENT_DOCKRIGHT:
                if (mpActiveWindow)
                {
                    DockWindow(mpActiveWindow, E_DOCKEDGE_RIGHT);
                    SetActiveWindow(GetNextActiveWindow(mpActiveWindow));
                }
                break;
            case E_INPUTEVENT_BACK:
                if (mbVisible)
                    leWindowInputEvent = mController.IsShiftPressed() ? E_INPUTEVENT_CLOSE : leEvent;   // ARTIST 0x82834230 reads +0x36 (mbShiftPressed)
                break;
            default:
                if (mbVisible)
                    leWindowInputEvent = leEvent;
                break;
            }

            for (Window* lpWindow = mWindowList.GetFirst(); lpWindow; lpWindow = mWindowList.GetNext(lpWindow))
                if (lpWindow != mpActiveWindow)
                    lpWindow->Update(lfTimeStep, E_INPUTEVENT_NONE);

            if (mpActiveWindow)
            {
                if (!mpActiveWindow->IsPinned())
                {
                    mpActiveWindow->ApplyMovement(lfTimeStep * mController.GetX2() * mMetrics.mfWindowMoveSpeed,
                                                  lfTimeStep * mController.GetY2() * mMetrics.mfWindowMoveSpeed);
                }
                mpActiveWindow->Update(lfTimeStep, leWindowInputEvent);
            }

            if (mbVisible && mWindowList.GetCount() == 0)
                mbVisible = false;

            mScriptInterface.Update(mController.GetSpecialKeyPress());

        }

        void DebugUI::Render()
        {
            if (!mp2dRender || !mbVisible)
                return;

            for (Window* lpWindow = mWindowList.GetFirst(); lpWindow; lpWindow = mWindowList.GetNext(lpWindow))
                if (lpWindow != mpActiveWindow && !lpWindow->IsHidden()
                    && (lpWindow->GetFlags() & Window::KX_FLAGNOFOCUS) == 0)
                    lpWindow->Render(mp2dRender);

            for (Window* lpWindow = mWindowList.GetFirst(); lpWindow; lpWindow = mWindowList.GetNext(lpWindow))
                if (lpWindow != mpActiveWindow && !lpWindow->IsHidden()
                    && (lpWindow->GetFlags() & Window::KX_FLAGNOFOCUS) != 0)
                    lpWindow->Render(mp2dRender);

            // ARTIST 82817A60 draws an active window last whenever one is set.
            if (mpActiveWindow)
                mpActiveWindow->Render(mp2dRender);
        }

        // X360 0x828221A8 (CgsDebugUI.h:246). Asserts the 2D immediate renderer has been wired
        // (DebugManager::ConstructRenderer calls Set2DRenderer at boot) then returns it. Every
        // window/menu/log ComputeSize-style measure path reaches the font metrics through here.
        Debug2DImmediateRender* const DebugUI::Get2DRenderer() const
        {
            CGS_ASSERT_AT(mp2dRender != NULL, "mp2dRender != NULL", CGS_ARTIST_CGSDEBUGUI_HEADER, 246);
            return mp2dRender;
        }

        void DebugUI::Set2DRenderer(Debug2DImmediateRender* lpRender)  { mp2dRender = lpRender; }

        // Bounded string helpers (MakeFullPath/menu-path building use these). Always null-terminate
        // within the buffer. Mirrors the X360: on a NULL source or a buffer length <= 1 it still writes
        // the terminator byte (it never dereferences a NULL source), otherwise strncpy's up to len-1
        // bytes and terminates. DWARF names the parameters lpcDst/lpcSrc/liSize and gives
        // SafeStringCopy no local: the terminator index is the decremented size (ARTIST
        // 0x82815FE0 keeps liSize - 1 in one register for strncpy and the store).
        void DebugUI::SafeStringCopy(char* lpcDst, const char* lpcSrc, s32 liSize)
        {
            if (lpcSrc && liSize > 1)
            {
                --liSize;
                strncpy(lpcDst, lpcSrc, liSize);
                lpcDst[liSize] = '\0';
            }
            else
            {
                *lpcDst = '\0';
            }
        }

        void DebugUI::SafeStringCat(char* lpcDst, const char* lpcSrc, s32 liSize)
        {
            const s32 liLength = static_cast<s32>(strlen(lpcDst));
            SafeStringCopy(lpcDst + liLength, lpcSrc, liSize - liLength);
        }

    }

    // ---- DebugStaticPool<T>::Allocate instantiations -----------------------------------------
    // The three pool-allocate entry points the debug-UI managers drive (X360 ARTIST):
    //   * DebugStaticPool<MenuItemVariable>::Allocate @0x82827B10 - called by
    //       VariableManager::RegisterVariable when it pools the rendered menu-item row.
    //   * DebugStaticPool<MenuWindow>::Allocate       @0x82827700 - called by
    //       MenuManager::CreateMenuWindow when it pools a new menu window.
    //   * DebugStaticPool<VariableMetadata>::Allocate @0x82827D18 - called by
    //       VariableManager::SetMetadata when it pools an attribute record.
    // Each asm is the same shape: pop the last free slot (mFree, a LIFO DebugStaticArray at
    // this+8: i16 miCount@+2, T** mppItems@+4), null-guard it, push it onto the active list
    // (mActive.Add - the trailing `_::Add` call), and return it. That body is the single generic
    // DebugStaticPool<T>::Allocate in CgsDebugCollections.h; these are the explicit instantiations
    // for the three element types, NOT a redefinition of the generic. Explicit instantiation must
    // live in the template's home namespace (CgsDev::Internal), not in DebugUI.
    namespace Internal
    {
        template DebugUI::MenuItemVariable* DebugStaticPool<DebugUI::MenuItemVariable>::Allocate();
        template DebugUI::MenuWindow*       DebugStaticPool<DebugUI::MenuWindow>::Allocate();
        template DebugUI::VariableMetadata* DebugStaticPool<DebugUI::VariableMetadata>::Allocate();
    }
}

#undef CGS_ARTIST_CGSDEBUGUI_HEADER
