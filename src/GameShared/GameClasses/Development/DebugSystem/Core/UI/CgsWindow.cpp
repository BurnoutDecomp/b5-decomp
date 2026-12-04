#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsWindow.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                                            // CGS_ASSERT
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"              // DebugManager::GetInstance()
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"                // the DebugUI accessor surface
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"  // CalcTextWidth

#include "rw/math/fpu/scalar_operation.h"                                                // rw::math::fpu::Min (SetSize)
#include <cmath>
#define CGS_ARTIST_CGSWINDOW_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Core/UI/CgsWindow.cpp"
// CgsDev::DebugUI::Window -- the debug-window base: caption/flags/transparency, the screen rect,
// the intrusive list link, and the update/render virtual protocol the DebugUI window stack drives.
//
// HOW THIS TU REACHES THE DEBUG UI. Every accessor below that needs the UI singleton is compiled on
// the X360 as the same two loads:
//     lis  r11, mpInstance@ha ; lwz r11, mpInstance@l(r11) ; lwz r11, 0x140(r11)
// i.e. the DebugManager global, then the UI it owns. `this` is never read by any of them.
// DebugInternal::GetUI() (X360 0x82815F08) is exactly those two loads, but the DecFIGS DWARF
// declares it NON-const, so the const-qualified accessors here (GetMetrics/GetPalette/
// Get2DRenderer/IsActiveWindow) take the static singleton read instead -- which is literally the
// instruction sequence the binary emits. 0x140 / 0x5C / 0x1C are CONSOLE member offsets and are
// never reproduced: the named accessor chain is the host-layout-correct form.
//
// Still growing in (X360 addresses noted so the next pass can pick them up):
//   Render      0x82828F20 -- needs Debug2DImmediateRender::DrawBox/DrawText (vector arguments)
//                             and ScaleColour, whose X360 RGBA is a by-sret struct rather than the
//                             u32 typedef this branch currently has.
//   ScaleColour 0x828160A8 -- same RGBA blocker; deliberately absent from CgsWindow.h.
//   Update / OnGetFocus / OnLostFocus -- the base bodies are empty in the X360 (no out-of-line
//                             address; every override supplies the behaviour).
//   SetCaption / ApplyMovement -- declared by the DWARF (CgsWindow.h:224 / CgsWindow.cpp:311) but
//                             folded away in the X360 image; no call site in the export pins their
//                             bodies, so they are left unwritten rather than guessed.

namespace CgsDev
{
    namespace DebugUI
    {
        // X360 0x8282E4F0. Place the window (cascade unless KX_FLAGNOCASCADE), store the caption /
        // flags / size, clear the transparency and the list link, then widen the window to its
        // caption if the caption is wider than the requested width.
        //
        // The cascade block at 0x8282E524-0x82BE554 is DebugUI::GetCascadePosition inlined: it reads
        // the UI's mfCascadeX/mfCascadeY (DebugUI +0x08/+0x0C) and, when the window HAS a caption,
        // adds mfWindowBorderSize + mfTextSize (metrics +0x04/+0x00) to the Y. Note it tests
        // `8(r31)` -- the window's CURRENT mxFlags, read before the new lxFlags is stored at
        // 0x8282E56C -- which is exactly what passing `this` to GetCascadePosition produces.
        //
        // The caption assert is "mpcCaption" @ CgsWindow.cpp:87 (0x8282E588-0x8282E5B4).
        void Window::Prepare(f32 lfWidth, f32 lfHeight, const char* lpcCaption, s32 lxFlags)
        {
            f32 lfX = 0.0f;
            f32 lfY = 0.0f;
            if ((lxFlags & KX_FLAGNOCASCADE) == 0)
                GetUI().GetCascadePosition(this, lfX, lfY);

            mfX            = lfX;
            mfY            = lfY;
            mpcCaption     = lpcCaption;
            mfWidth        = lfWidth;
            mxFlags        = lxFlags;
            mfHeight       = lfHeight;
            mfTransparency = 0.0f;

            mpDebugLinkedListNext = 0;

            if ((mxFlags & KX_FLAGNOCAPTION) == 0)
            {
                CGS_ASSERT_AT(mpcCaption, "mpcCaption", CGS_ARTIST_CGSWINDOW_FILE, 87);

                const f32 lfCaptionWidth = CalcCaptionWidth();
                if (mfWidth < lfCaptionWidth)
                    mfWidth = lfCaptionWidth;
            }
        }

        // The window is the UI's active one. X360 Window::Render @0x82828F90-0x82828FA4 inlines this:
        // `lwz r10,0x140(r10)` (the UI) -> `lwz r10,0(r10)` (mpActiveWindow, the UI's first member)
        // -> `cmplw r10,r31` against `this`, choosing the active-caption colour when they match.
        bool Window::IsActiveWindow() const
        {
            return DebugManager::GetInstance()->GetUI().GetActiveWindow() == this;
        }

        void Window::ApplyMovement(f32 lfDeltaX, f32 lfDeltaY)
        {
            mfX += lfDeltaX;
            mfY += lfDeltaY;
            ClampToScreen();
        }

        // X360 0x8282E600. Grow the requested width to the caption width, store both, clamp each to
        // the screen extent plus a fixed 100.0f slack, then re-clamp the position to the screen.
        //
        // DWARF (CgsDevelopmentUnity, CgsWindow.cpp:336 / :339): locals lMetrics and lfMinWidth, and two
        // inlined rw::math::*::Min<float> calls. The two clamps are the SDK's fsel Min (fsel frD,frA,frB,frC
        // picks frB when frA >= 0):
        //   0x8282E664/0x8282E668  fsubs f11,f12,f13 ; fsel f13,f11,f13,f12  -> Min(mfWidth,  limit)
        //   0x8282E67C/0x8282E680  fsubs f12,f13,f0  ; fsel f0,f12,f0,f13    -> Min(mfHeight, limit)
        // 100.0f is flt_820049E0 (the same constant LogWindow::Construct @0x8281A1F8 loads). The Min operands are
        // the members just stored (ARTIST copies them with fmr f12/f13 before the fsubs; reading the locals gives no copy).
        void Window::SetSize(f32 lfWidth, f32 lfHeight)
        {
            const Metrics& lMetrics = GetMetrics();

            const f32 lfMinWidth = CalcCaptionWidth();
            if (lfWidth < lfMinWidth)
                lfWidth = lfMinWidth;

            mfWidth  = lfWidth;
            mfHeight = lfHeight;

            mfWidth  = rw::math::fpu::Min(mfWidth, lMetrics.mfScreenWidth + 100.0f);
            mfHeight = rw::math::fpu::Min(mfHeight, lMetrics.mfScreenHeight + 100.0f);

            ClampToScreen();
        }

        void Window::SetPosition(f32 lfX, f32 lfY) { mfX = lfX; mfY = lfY; }

        void Window::SetCaption(const char* lpcCaption)
        {
            mpcCaption = lpcCaption;
            if ((mxFlags & KX_FLAGNOCAPTION) == 0)
            {
                CGS_ASSERT(mpcCaption, "mpcCaption");
                const f32 lfCaptionWidth = CalcCaptionWidth();
                if (mfWidth < lfCaptionWidth)
                    mfWidth = lfCaptionWidth;
            }
        }

        // The on-screen footprint: the client rect plus the border on both sides (unless the window
        // has no border) and, for the height, the caption strip on top. Attested by DebugUI::DockWindow
        // @0x82822A70-0x82822ACC, which inlines all three of these for the window it is docking
        // against: `lfs f12,0x18(r3)` + `if (!(flags & 4)) fmadds f12, mfWindowBorderSize, 2.0, f12`
        // for the width, the same for the height at +0x1C, then `fadds f13, <caption height>, f13`.
        f32 Window::CalcScreenWidth()
        {
            f32 lfWidth = mfWidth;
            if ((mxFlags & KX_FLAGNOBORDER) == 0)
                lfWidth += GetMetrics().mfWindowBorderSize * 2.0f;
            return lfWidth;
        }

        f32 Window::CalcScreenHeight()
        {
            f32 lfHeight = mfHeight;
            if ((mxFlags & KX_FLAGNOBORDER) == 0)
                lfHeight += GetMetrics().mfWindowBorderSize * 2.0f;
            return lfHeight + CalcCaptionHeight();
        }

        // X360 0x828291F0. A caption-less window measures zero; otherwise the caption text is measured
        // through the debug 2D renderer at the metrics text size (`lfs f1,0x5C(r31)` == the UI's
        // Metrics sub-object +0x00 == mfTextSize). The assert is "GetCaption()" @ CgsWindow.cpp:483.
        f32 Window::CalcCaptionWidth()
        {
            if ((mxFlags & KX_FLAGNOCAPTION) != 0)
                return 0.0f;

            CGS_ASSERT_AT(GetCaption(), "GetCaption()", CGS_ARTIST_CGSWINDOW_FILE, 483);

            return Get2DRenderer()->CalcTextWidth(GetCaption(), GetMetrics().mfTextSize);
        }

        // The caption strip: the text line plus a border above and below, or nothing at all when the
        // window is caption-less. Attested by DockWindow @0x82822AA8-0x82822ACC -- `rlwinm r11,r10,0,30,30`
        // (the 0x02 KX_FLAGNOCAPTION bit) selecting between 0.0f and
        // `fmadds f0, mfWindowBorderSize, 2.0, mfTextSize`.
        f32 Window::CalcCaptionHeight()
        {
            if ((mxFlags & KX_FLAGNOCAPTION) != 0)
                return 0.0f;

            const Metrics& lrMetrics = GetMetrics();
            return lrMetrics.mfTextSize + (lrMetrics.mfWindowBorderSize * 2.0f);
        }

        // Keep the window inside the debug-UI screen rect (X360 0x82817B90, verified instruction-for-
        // instruction against the two sites where ScriptCommand_Window inlines it, 0x828319E4-0x82831A54
        // and 0x82831ACC-0x82831B3C). KX_FLAGNOCLAMPTOSCREEN windows (the Console) opt out entirely --
        // `rlwinm r11,r11,0,22,22` masks bit 22 big-endian == 0x200, then `bnelr`.
        //
        // The clamp pairs are the four fsel instructions; fsel frD,frA,frB,frC picks frB when frA >= 0:
        //   0x82817BD0  fsel f0,f10,f0,f12  -> lower bound: pick (borderLeft - width) when it is >= mfX
        //   0x82817BD8  fsel f0,f12,f0,f13  -> upper bound: keep the value while (screenW - borderR) >= it
        // and the same pair at 0x82817BFC/0x82817C04 for Y with borderTop/mfHeight/screenH/borderBottom.
        void Window::ClampToScreen()
        {
            if ((mxFlags & KX_FLAGNOCLAMPTOSCREEN) != 0)
                return;

            const Metrics& lrMetrics = GetMetrics();

            const f32 lfMinX = lrMetrics.mfScreenBorderLeft - mfWidth;
            const f32 lfMaxX = lrMetrics.mfScreenWidth - lrMetrics.mfScreenBorderRight;
            const f32 lfX    = (mfX > lfMinX) ? mfX : lfMinX;
            mfX = (lfX < lfMaxX) ? lfX : lfMaxX;

            const f32 lfMinY = lrMetrics.mfScreenBorderTop - mfHeight;
            const f32 lfMaxY = lrMetrics.mfScreenHeight - lrMetrics.mfScreenBorderBottom;
            const f32 lfY    = (mfY > lfMinY) ? mfY : lfMinY;
            mfY = (lfY < lfMaxY) ? lfY : lfMaxY;
        }

        // The palette has no out-of-line address -- the X360 inlines it at every use. Window::Render
        // @0x82828F58-0x82828FB0 reads the colour slots straight out of the UI singleton
        // (`mpInstance -> +0x140 -> +0x1C/+0x20/+0x24/+0x28/+0x2C/+0x38/+0x3C/+0x40/+0x44`), i.e. the
        // palette is a sub-object of the DebugUI exactly like the metrics are, reached by the same
        // singleton read GetMetrics uses.
        const Palette& Window::GetPalette() const
        {
            return DebugManager::GetInstance()->GetUI().GetPalette();
        }

        // X360 0x82816140 -- three instructions: `mpInstance` -> `+0x140` (the UI) -> `addi r3,r11,0x5C`
        // (the address of its Metrics sub-object).
        const Metrics& Window::GetMetrics() const
        {
            return DebugManager::GetInstance()->GetUI().GetMetrics();
        }

        // Attested by CalcCaptionWidth @0x82829260-0x82829274: the same singleton read, then a call to
        // DebugUI::Get2DRenderer (0x828221A8), which asserts "mp2dRender != NULL" and returns it.
        Debug2DImmediateRender* Window::Get2DRenderer() const
        {
            return DebugManager::GetInstance()->GetUI().Get2DRenderer();
        }

        // X360 0x828160A8. Window transparency is applied to the packed colour's alpha byte;
        // inactive and disabled windows receive the original opacity multipliers.
        RGBA Window::ScaleColour(RGBA lColour) const
        {
            // ARTIST 828160D0..82816124 rounds each scalar operation in f32:
            // normalize the alpha, apply state/opacity, then multiply by 255. The disabled test reads the
            // flag word directly (0x828160EC clrlwi/cmpwi: no IsEnabled() bool is materialised).
            f32 lfAlpha = static_cast<f32>(lColour.GetAlpha()) * 0.0039215689f;
            if (!IsActiveWindow())
                lfAlpha *= 0.9f;
            if ((mxFlags & KX_FLAGDISABLED) != 0)
                lfAlpha *= 0.25f;
            lfAlpha *= 1.0f - mfTransparency;
            lfAlpha *= 255.0f;

            // f32 -> u8: fctidz, stfd, then lbz of the low byte (0x82816128..0x82816130).
            lColour.SetAlpha(static_cast<u8>(lfAlpha));   // rlwimi, 0x82816134
            return lColour;
        }

        // The base virtuals. Update/OnGetFocus/OnLostFocus are empty in the X360 image (no out-of-line
        // address survives; every derived window supplies the behaviour). Render 0x82828F20 has a real
        // body -- see the file header for why it is not written yet.
        void Window::Update(f32 /*lfTimeStep*/, InputEvent /*leEvent*/) {}

        // X360 0x82828F20. Draw the client background, frame and optional caption with the
        // state-selected palette colours. The frame includes the caption strip above the client.
        void Window::Render(Debug2DImmediateRender* lpRender)
        {
            const Palette& lrPalette = GetPalette();
            const Metrics& lrMetrics = GetMetrics();

            RGBA lCaptionColour;
            RGBA lBackgroundColour;
            RGBA lCaptionTextColour;
            RGBA lFrameColour;
            if (!IsEnabled())
            {
                lCaptionColour = lrPalette.mColourDisabled;
                lBackgroundColour = lrPalette.mColourWindow;
                lCaptionTextColour = lrPalette.mColourDisabledText;
                lFrameColour = lrPalette.mColourDisabledText;
            }
            else if (IsPinned())
            {
                lCaptionColour = lrPalette.mColourPinned;
                lBackgroundColour = lrPalette.mColourPinned;
                lCaptionTextColour = lrPalette.mColourPinnedText;
                lFrameColour = lrPalette.mColourBorder;
            }
            else
            {
                lCaptionColour = IsActiveWindow() ? lrPalette.mColourActiveCaption : lrPalette.mColourCaption;
                lBackgroundColour = lrPalette.mColourWindow;
                lCaptionTextColour = lrPalette.mColourCaptionText;
                lFrameColour = lrPalette.mColourBorder;
            }

            // Only the caption and client background pass through ScaleColour.
            // Preserve their call order before the first draw (82828FBC/8FD0).
            lCaptionColour = ScaleColour(lCaptionColour);
            lBackgroundColour = ScaleColour(lBackgroundColour);
            if ((mxFlags & KX_FLAGNOCAPTION) != 0)
            {
                if ((mxFlags & KX_FLAGNOBACKGROUND) == 0)
                {
                    const f32 lfRight = mfWidth + mfX;
                    const f32 lfBottom = mfHeight + mfY;
                    const Vector2 lv2Position(mfX, mfY);
                    const Vector2 lv2Size(lfRight - mfX, lfBottom - mfY);
                    lpRender->DrawBox(lv2Position, lv2Size, lBackgroundColour);
                }
                if ((mxFlags & KX_FLAGNOBORDER) == 0)
                    lpRender->DrawFrame(mfX, mfY, mfX + mfWidth, mfY + mfHeight,
                                        lFrameColour, lrMetrics.mfWindowBorderSize);
                return;
            }

            const f32 lfCaptionHeight = lrMetrics.mfTextSize + lrMetrics.mfWindowBorderSize * 2.0f;
            if ((mxFlags & KX_FLAGNOBACKGROUND) == 0)
            {
                const f32 lfRight = mfWidth + mfX;
                const f32 lfBottom = mfHeight + mfY;
                const Vector2 lv2Position(mfX, mfY);
                const Vector2 lv2Size(lfRight - mfX, lfBottom - mfY);
                lpRender->DrawBox(lv2Position, lv2Size, lBackgroundColour);
            }

            if ((mxFlags & KX_FLAGNOBORDER) == 0)
                lpRender->DrawFrame(mfX, mfY - lfCaptionHeight, mfX + mfWidth, mfY + mfHeight,
                                    lFrameColour, lrMetrics.mfWindowBorderSize);

            const f32 lfCaptionTop = mfY - lfCaptionHeight;
            const f32 lfCaptionRight = mfX + mfWidth;
            const Vector2 lv2CaptionPosition(mfX, lfCaptionTop);
            const Vector2 lv2CaptionSize(lfCaptionRight - mfX, mfY - lfCaptionTop);
            lpRender->DrawBox(lv2CaptionPosition, lv2CaptionSize, lCaptionColour);
            lpRender->DrawText(mpcCaption, mfX,
                               mfY - lfCaptionHeight + lrMetrics.mfWindowBorderSize,
                               lrMetrics.mfTextSize, lCaptionTextColour);
        }
        void Window::OnGetFocus() {}
        void Window::OnLostFocus() {}

        // X360 0x82816158 -- the whole function is `li r11,0 ; stb r11,0(r4) ; blr`: the base window
        // has no menu path, so it returns the empty string and ignores the buffer length. There is no
        // null/length guard in the binary. The real paths come from the overrides
        // (MenuWindow::GetMenuPath 0x828164F0, CustomWindow::GetMenuPath 0x8281A0F8).
        void Window::GetMenuPath(char* lpcBuffer, s32 /*liBufferLen*/)
        {
            lpcBuffer[0] = 0;
        }

        // No separate X360 address: the body is byte-identical to GetMenuPath above (write the
        // terminator, return), so the linker's identical-code folding collapsed the two and IDA kept
        // only the GetMenuPath name at 0x82816158. MenuWindow::GetSelectedItemString (0x82816560)
        // is the override that produces a real string.
        void Window::GetSelectedItemString(char* lpcBuffer, s32 /*liBufferLen*/) const
        {
            lpcBuffer[0] = 0;
        }
    }
}
