#pragma once

// ===================================================================================
// BrnGui::KeyboardHost  -- owning header
//   b5-decomp/src/GameSource/Gui/BrnGuiKeyboardHost.h
//
// The GUI module's keyboard "host": a tiny holder that owns the pointer to the active
// on-screen GUI keyboard. GuiModule::Prepare latches the keyboard into the host
// (Prepare) and GuiModule::Release clears it (Release). The X360 asserts the
// "lpGuiKeyboard"/"mpGuiKeyboard" pointer-slot pre/post-conditions
// (Gui/BrnGuiModule.h:739 / :754).
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Prepare @ 0x824ED010 -- assert(lpGuiKeyboard != NULL); *(this+4) = lpGuiKeyboard; return 1
//   Release @ 0x824ED078 -- assert(*(this+4) != NULL);     *(this+4) = NULL;          return 1
//
// The keyboard pointer sits at object +0x04, behind the
// vptr of the CgsGui::GuiKeyboardListener base: the host is the listener the keyboard
// reports its result to (KeyboardClosed). All access is by name.
// ===================================================================================

#include "types.hpp"
#include "GameSource/Gui/BrnGuiKeyboard.h"

namespace BrnGui
{
    struct GuiDebugComponent;

    class KeyboardHost : public CgsGui::GuiKeyboardListener
    {
    public:
        // @ 0x824ED010 -- latch the (non-NULL) keyboard pointer. Returns 1 (X360 li r3,1).
        void Construct();
        bool Prepare(BrnGuiKeyboard* lpGuiKeyboard);

        // @ 0x824ED078 -- clear the (must be non-NULL) keyboard pointer. Returns 1.
        bool Release();
        void Destruct();

        // DecFIGS BrnGuiUnity.cpp names the helper. ARTIST 0x824FD514–0x824FD52C
        // uses the same host as the listener and as the owner of the keyboard.
        void ShowKeyboard()
        {
            // GuiKeyboard::Show forwards the strings back to LPCWSTR for XShowKeyboardUI.
            mpGuiKeyboard->Show(
                reinterpret_cast<const CgsGui::CgsUtf16*>(L"Default Text"), // ARTIST 0x82072AB8
                reinterpret_cast<const CgsGui::CgsUtf16*>(L"Title Text"), // ARTIST 0x82072AD4
                reinterpret_cast<const CgsGui::CgsUtf16*>(L"Description Text"), // ARTIST 0x82072AEC
                *this);
        }

    private:
        friend struct GuiDebugComponent;

        // The keyboard finished: log the entered text (or the cancel) to the debug channel.
        virtual void KeyboardClosed(const CgsGui::CgsUtf16* lpResultText);

        BrnGuiKeyboard* mpGuiKeyboard;      // +0x04 -- set by Prepare, cleared by Release
    };
}
