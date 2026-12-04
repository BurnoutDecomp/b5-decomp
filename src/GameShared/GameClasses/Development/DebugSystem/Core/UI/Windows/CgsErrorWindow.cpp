#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Windows/CgsErrorWindow.h"

#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"           // GetUI().GetPalette()/GetMetrics()/RemoveWindow
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // Debug2DImmediateRender

#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::Abs / Clamp (DWARF: Render inlines them)

// CgsDev::DebugUI::ErrorWindow - X360 Render (0x8282EF10) / Update (0x828306F0).
//
// Reconstructed store-for-store from the X360 asm. The shared palette colour + the screen metrics
// live in the DebugUI singleton and are reached through named accessors. Construct @0x8282FA74
// places Palette at UI+0x18: UI+0x50 is mColourErrorText, UI+0x54 is mColourErrorWindow.
// Metrics begins at UI+0x5C; UI+0x94 is mfErrorWindowBorder.

namespace CgsDev
{
    namespace DebugUI
    {
        const f32 ErrorWindow::KF_ERRORWINDOWWIDTH = 0.5f;
        const f32 ErrorWindow::KF_ERRORWINDOWHEIGHT = 0.2f;
        const f32 ErrorWindow::KF_ERRORPULSETIME = 1.5f;

        ErrorWindow::ErrorWindow()
            : Window()
            , mpcErrorMessage(0)
            , mfPulse(0.0f)
        {
        }

        // ARTIST's body is folded into the DecFIGS-named implementation at 0xB2CCBC: retain the
        // caller-owned message pointer, create one centred modal window, and leave an already-open
        // error window in place while updating only its text.
        void ErrorWindow::Prepare(const char* lpcErrorMessage)
        {
            mpcErrorMessage = lpcErrorMessage;
            if (GetUI().IsWindowAdded(this))
                return;

            mfPulse = 0.0f;
            const Metrics& lrMetrics = GetMetrics();
            const f32 lfWidth = lrMetrics.mfScreenWidth * KF_ERRORWINDOWWIDTH;
            const f32 lfHeight = lrMetrics.mfScreenHeight * KF_ERRORWINDOWHEIGHT;
            Window::Prepare(lfWidth, lfHeight, 0,
                            KX_FLAGNOCAPTION | KX_FLAGNOBACKGROUND |
                            KX_FLAGMODAL | KX_FLAGNOCASCADE);
            SetPosition((lrMetrics.mfScreenWidth - lfWidth) * 0.5f,
                        (lrMetrics.mfScreenHeight - lfHeight) * 0.5f);
            GetUI().AddWindow(this);
        }

        // X360 0x8282EF10; DWARF (CgsDevelopmentUnity CU) locals lPalette :128, lMetrics :129, lfPulse :132,
        // lColourBorder :135, lfR / lfG / lfB :136..:138, and the inlined rw::math Abs / Clamp (Max) and
        // RGBA::SetRed / SetGreen / SetBlue. The border pulses with |mfPulse| clamped to [0, 255]
        // (0x82001CC0 = 0.0f, 0x82010C20 = 255.0f) scaled by 1/255 (0x82010C1C); the box takes the
        // four-float DrawBox, the text is centred (0x82001DA0 = 0.5f).
        void ErrorWindow::Render(Debug2DImmediateRender* lp2dRender)
        {
            Window::Render(lp2dRender);

            const Palette& lPalette = GetUI().GetPalette();
            const Metrics& lMetrics = GetUI().GetMetrics();

            f32 lfPulse = rw::math::fpu::Clamp(rw::math::fpu::Abs(mfPulse), 0.0f, 255.0f) * (1.0f / 255.0f);

            RGBA lColourBorder = lPalette.mColourErrorText;
            f32 lfR = lColourBorder.GetRed() * lfPulse;
            f32 lfG = lColourBorder.GetGreen() * lfPulse;
            f32 lfB = lColourBorder.GetBlue() * lfPulse;
            lColourBorder.SetRed(static_cast<u8>(lfR));
            lColourBorder.SetGreen(static_cast<u8>(lfG));
            lColourBorder.SetBlue(static_cast<u8>(lfB));

            lp2dRender->DrawBox(GetX(), GetY(), GetX() + GetWidth(), GetY() + GetHeight(),
                                lPalette.mColourErrorWindow);
            lp2dRender->DrawFrame(GetX(), GetY(), GetX() + GetWidth(), GetY() + GetHeight(),
                                  lColourBorder, lMetrics.mfErrorWindowBorder);
            lp2dRender->DrawTextInBox(mpcErrorMessage, GetX(), GetY() + lMetrics.mfErrorWindowBorder,
                                      GetX() + GetWidth(), GetY() + GetHeight(), lMetrics.mfTextSize,
                                      lPalette.mColourErrorText, 0.5f);
        }

        // X360 0x828306F0. Advance the colour pulse each frame; close on the next confirm/back/close.
        //   - SELECT(1)/BACK(2)/CLOSE(3) removes this window from the stack.
        //   - mfPulse += lfTimeStep * 341.33334 (a 0..512 saw sweep; flt_820DDF2C).
        //   - when it passes 255 it wraps back by 512.
        void ErrorWindow::Update(f32 lfTimeStep, InputEvent leEvent)
        {
            if (leEvent == E_INPUTEVENT_BACK ||
                leEvent == E_INPUTEVENT_SELECT ||
                leEvent == E_INPUTEVENT_CLOSE)
            {
                GetUI().RemoveWindow(this);
            }

            mfPulse += lfTimeStep * 341.33334f;   // flt_820DDF2C
            if (mfPulse > 255.0f)                  // flt_82010C20
                mfPulse -= 512.0f;                 // flt_820DDF28
        }
    }
}
