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

        void CommandWindow::Render(Debug2DImmediateRender* lp2dRender)
        {
            Window::Render(lp2dRender);

            // DecFIGS CgsCommandWindow.cpp:207 declares lacBuffer[101].
            // ARTIST inlines the checked copy and append at 0x8282A168-0x8282A380.
            char lacBuffer[KI_MAX_INPUT + 1];
            CgsCore::StrCpy(lacBuffer, sizeof(lacBuffer), macInput);
            if (mbCursorBlink)
                CgsCore::StrCat(lacBuffer, sizeof(lacBuffer), "_");

            lp2dRender->DrawText(lacBuffer,
                                 GetX() + GetUI().GetMetrics().mfScreenBorderLeft,
                                 GetY() + GetUI().GetMetrics().mfWindowBorderSize,
                                 GetUI().GetMetrics().mfTextSize,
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
            Console* lpConsole = &GetUI().GetConsole();   // DWARF CgsCommandWindow.cpp:141
            if (lpConsole->IsEnabled())
            {
                // Without a keyboard only the console shows: PS3 :150, eight lines before the window test at :158. ARTIST 0x828309A0 joins this
                // call with the last one, and keeps lpConsole in r30.
                if (!GetUI().GetController().IsKeyboardPresent())
                {
                    lpConsole->ToggleShow();
                    return;
                }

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
                Window::Prepare(GetMetrics().mfScreenWidth,
                                GetMetrics().mfTextSize + GetMetrics().mfWindowBorderSize * 2.0f,
                                0,
                                KX_FLAGNOCAPTION | KX_FLAGNOCASCADE | KX_FLAGNOCLAMPTOSCREEN);
                UpdatePosition();
                GetUI().AddWindow(this);
                lpConsole->ToggleShow();
            }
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
            const char lcKey = GetUI().GetController().GetKeyPress();
            // ARTIST 0x82833908: the arms lie in the order 96, 10/13, 9, 8, default (0x82833AD8, 0x82833AEC,
            // 0x82833B04, 0x82833C34, 0x82833C98). DWARF locals lcKey :230, lacTemp :261 (CgsCore::StrCat's inlined
            // assert at 0x82833BCC repeats the length test), lpcEnd :294. Every strlen is re-evaluated, none is cached.
            switch (lcKey)
            {
            case 0:
                return;
            case 96:
                Clear();
                ToggleShow();
                return;
            case 10:
            case 13:
                GetUI().GetScriptInterface().Execute(macInput);
                Clear();
                return;
            case 9:
                if (GetUI().GetController().IsShiftPressed())
                {
                    char lacTemp[256];
                    GetCurrentItemString(lacTemp, sizeof(lacTemp));
                    if (std::strlen(macInput) + std::strlen(lacTemp) < KI_MAX_INPUT - 1)
                        CgsCore::StrCat(macInput, KI_MAX_INPUT, lacTemp);
                }
                return;
            case 8:
                if (std::strlen(macInput) > 0)
                    macInput[std::strlen(macInput) - 1] = '\0';
                return;
            default:
                if (lcKey >= 32 && lcKey < 126)
                {
                    if (std::strlen(macInput) < KI_MAX_INPUT - 1)
                    {
                        char* lpcEnd = macInput + std::strlen(macInput);
                        lpcEnd[0] = lcKey;
                        lpcEnd[1] = '\0';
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

            // ARTIST 0x8282F388 and DecFIGS 0xB23A4C test the terminator at strlen(lacPath).
            if (lacPath[std::strlen(lacPath)] != '/')
                CgsCore::StrCat(lacPath, sizeof(lacPath), "/");

            CgsCore::SPrintf(lpcBufOut, liSize,
                (std::strchr(lacPath, ' ') || std::strchr(lacItem, ' ')) ? "\"%s%s\"" : "%s%s",
                lacPath, lacItem);
        }

        void CommandWindow::Register(const char* /*lpcName*/) {}
        void CommandWindow::Unregister() {}
    }
}
