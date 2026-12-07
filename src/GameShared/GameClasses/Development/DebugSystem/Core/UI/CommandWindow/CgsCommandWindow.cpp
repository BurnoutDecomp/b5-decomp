#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CommandWindow/CgsCommandWindow.h"

#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Console/CgsConsole.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/ScriptInterface/CgsScriptInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"

#include <cstring>

// The interactive console input window. ARTIST behavior is recovered from ProcessInput
// 0x82833908, Render 0x8282A150, ToggleShow 0x828308B0, Update 0x82833DA8,
// UpdatePosition 0x8282F240 and the focus thunks at 0x8282A3E0/0x8282A3F8.
namespace CgsDev
{
    namespace DebugUI
    {
        const f32 CommandWindow::KF_CURSOR_BLINK_TIME = 0.2f;

        CommandWindow::CommandWindow()
            : Window()
            , mfBlinkTime(0.0f)
            , mbCursorBlink(false)
        {
            macInput[0] = '\0';
        }

        void CommandWindow::Construct()
        {
            macInput[0] = '\0';
            mbCursorBlink = false;
            mfBlinkTime = 0.0f;
        }

        void CommandWindow::Render(Debug2DImmediateRender* lpRender)
        {
            Window::Render(lpRender);

            char lacDisplay[192];
            std::strncpy(lacDisplay, macInput, sizeof(lacDisplay) - 1);
            lacDisplay[sizeof(lacDisplay) - 1] = '\0';
            if (mbCursorBlink && std::strlen(lacDisplay) + 1 < KI_MAX_INPUT)
                std::strcat(lacDisplay, "_");

            const Metrics& lrMetrics = GetUI().GetMetrics();
            lpRender->DrawText(lacDisplay,
                               GetX() + lrMetrics.mfScreenBorderLeft,
                               GetY() + lrMetrics.mfWindowBorderSize,
                               lrMetrics.mfTextSize,
                               GetUI().GetPalette().mColourText);
        }

        void CommandWindow::Update(f32 lfTimeStep, InputEvent /*leEvent*/)
        {
            ProcessInput();
            mfBlinkTime += lfTimeStep;
            if (mfBlinkTime > KF_CURSOR_BLINK_TIME)
            {
                mfBlinkTime = 0.0f;
                mbCursorBlink = !mbCursorBlink;
            }
            UpdatePosition();
        }

        void CommandWindow::ToggleShow()
        {
            Console* lpConsole = &GetUI().GetConsole();
            if (!lpConsole->IsEnabled())
                return;

            if (GetUI().GetController().IsKeyboardPresent())
            {
                if (GetUI().IsWindowAdded(this))
                {
                    if (GetUI().GetActiveWindow() == this)
                    {
                        lpConsole->ToggleShow();
                        GetUI().RemoveWindow(this);
                    }
                    else
                    {
                        GetUI().SetActiveWindow(this);
                    }
                    return;
                }

                // ARTIST 0x82830970 loads the 2.0f border multiplier from 0x82001D9C.
                Window::Prepare(GetUI().GetMetrics().mfScreenWidth,
                                GetUI().GetMetrics().mfTextSize + GetUI().GetMetrics().mfWindowBorderSize * 2.0f,
                                0,
                                KX_FLAGNOCAPTION | KX_FLAGNOCASCADE | KX_FLAGNOCLAMPTOSCREEN);
                UpdatePosition();
                GetUI().AddWindow(this);
            }
            lpConsole->ToggleShow();
        }

        bool CommandWindow::IsVisible()
        {
            return GetUI().GetConsole().IsVisible();
        }

        void CommandWindow::OnGetFocus()
        {
            GetUI().GetController().LockKeyboard();
        }

        void CommandWindow::OnLostFocus()
        {
            GetUI().GetController().UnlockKeyboard();
        }

        void CommandWindow::Clear()
        {
            macInput[0] = '\0';
        }

        void CommandWindow::ProcessInput()
        {
            DebugUI& lrUI = GetUI();
            const char lcKey = lrUI.GetController().GetKeyPress();
            switch (lcKey)
            {
            case 0:
                return;
            case 8:
            {
                const size_t luLength = std::strlen(macInput);
                if (luLength)
                    macInput[luLength - 1] = '\0';
                return;
            }
            case 9:
                if (lrUI.GetController().IsShiftPressed())
                {
                    char lacItem[256];
                    GetCurrentItemString(lacItem, sizeof(lacItem));
                    if (std::strlen(macInput) + std::strlen(lacItem) < KI_MAX_INPUT - 1)
                        std::strcat(macInput, lacItem);
                }
                return;
            case 10:
            case 13:
                lrUI.GetScriptInterface().Execute(macInput);
                Clear();
                return;
            case 96:
                Clear();
                ToggleShow();
                return;
            default:
                if (lcKey >= 32 && lcKey < 126)
                {
                    const size_t luLength = std::strlen(macInput);
                    if (luLength < KI_MAX_INPUT - 1)
                    {
                        macInput[luLength] = lcKey;
                        macInput[luLength + 1] = '\0';
                    }
                }
                return;
            }
        }

        void CommandWindow::UpdatePosition()
        {
            Console* lpConsole = &GetUI().GetConsole();
            SetSize(GetWidth(), GetMetrics().mfTextSize + GetMetrics().mfWindowBorderSize * 2.0f);
            SetPosition(0.0f, lpConsole->GetHeight() + GetMetrics().mfWindowBorderSize + lpConsole->GetY());
            ClampToScreen();
        }

        void CommandWindow::GetCurrentItemString(char* lpcBufOut, s32 liSize)
        {
            lpcBufOut[0] = '\0';
            Window* lpConsole = &GetUI().GetConsole();
            Window* lpPrevWindow = GetUI().GetPreviousActiveWindow(lpConsole);
            if (lpPrevWindow == lpConsole || lpPrevWindow == this)
            {
                lpPrevWindow = GetUI().GetPreviousActiveWindow(this);
                if (lpPrevWindow == lpConsole || lpPrevWindow == this)
                    return;
            }

            char lacPath[256];
            char lacItem[256];
            lpPrevWindow->GetMenuPath(lacPath, sizeof(lacPath));
            lpPrevWindow->GetSelectedItemString(lacItem, sizeof(lacItem));

            // ARTIST 0x8282F360–0x8282F428 scans the menu path and inlines CgsCore::StrCat.
            if (lacPath[std::strlen(lacPath) - 1] != '/')
                CgsCore::StrCat(lacPath, sizeof(lacPath), "/");

            CgsCore::SPrintf(lpcBufOut, liSize,
                (std::strchr(lacPath, ' ') || std::strchr(lacItem, ' ')) ? "\"%s%s\"" : "%s%s",
                lacPath, lacItem);
        }

        void CommandWindow::Register(const char* /*lpcName*/) {}
        void CommandWindow::Unregister() {}
    }
}
