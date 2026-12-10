#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenuItem.h"

#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"

// CgsDev::DebugUI::MenuItem - base ctor + size accessors. The update/render/size virtual protocol is
// the menu-render follow-on; stubbed here so the class vtable links (this code is dead in the
// loading-screen build - no menu is ticked or drawn during loading). GetDisplayName/GetItemString
// write an empty string so a stub call leaves the caller buffer valid.

namespace CgsDev
{
    namespace DebugUI
    {
        // MenuItem::MenuItem is compiler-generated (DWARF CgsMenuItem.h:58, no body line).

        // Prepare resets the layout extents + intrusive list link. The X360 inlines these three
        // base stores into every derived ::Prepare (e.g. MenuItemVariableLineGraph::Prepare @0x828167C0
        // does stfs 0->+4/+8, stw 0->+0xC); mpDebugLinkedListNext is private to MenuItem, so the base
        // owns the reset. Not dead here - derived Prepare bodies are reconstructed and depend on it.
        void MenuItem::Prepare()
        {
            mfWidth = 0.0f;
            mfHeight = 0.0f;
            mpDebugLinkedListNext = 0;
        }

        f32  MenuItem::GetWidth() const  { return mfWidth; }
        f32  MenuItem::GetHeight() const { return mfHeight; }
        void MenuItem::SetWidth(f32 lfWidth)   { mfWidth = lfWidth; }
        void MenuItem::SetHeight(f32 lfHeight) { mfHeight = lfHeight; }

        // --- render/size virtuals: menu-render follow-on (stubbed for link) ---
        void    MenuItem::Update(f32, InputEvent) {}
        void    MenuItem::Render(Debug2DImmediateRender*, f32, f32, bool, f32) {}
        void    MenuItem::ComputeSize() {}
        bool    MenuItem::IsUseful() const  { return true; }
        bool    MenuItem::IsVisible() const { return true; }
        void    MenuItem::GetDisplayName(char* lpcBuffer, s32 liBufferLen) const { if (liBufferLen > 0) lpcBuffer[0] = '\0'; }
        void    MenuItem::GetItemString(char* lpcBuffer, s32 liBufferLen) const  { if (liBufferLen > 0) lpcBuffer[0] = '\0'; }
        Window* MenuItem::OpenAsWindow() { return 0; }

        // ARTIST 0x82829504-0x82829560 passes a box from opposite corners.
        // At 0x82829564-0x82829594 it reloads the metrics for the caption.
        void MenuItem::RenderMenuItemText(Debug2DImmediateRender* lp2dRender, const char* lpcCaption,
                                          f32 lfX, f32 lfY, f32 /*lfWidth*/, f32 lfHeight,
                                          bool lbHighlight, f32 lfMenuWidth)
        {
            const Palette& lPalette = GetPalette();
            const Metrics& lMetrics = GetMetrics();
            const f32 lfBorder = lMetrics.mfWindowBorderSize;
            RGBA lColourText;

            if (lbHighlight)
            {
                lColourText = lPalette.mColourHighlightText;
                lp2dRender->DrawBox(lfX - lfBorder, lfY - lfBorder,
                                    lfX + lfBorder + lfMenuWidth, lfY + lfBorder + lfHeight,
                                    lPalette.mColourHighlight);
            }
            else
                lColourText = lPalette.mColourText;

            lp2dRender->DrawText(lpcCaption, lfX, lfY, GetMetrics().mfTextSize, lColourText);
        }

        void MenuItem::RenderMenuItemBackground(Debug2DImmediateRender* lpRender,
                                                f32 lfX, f32 lfY, f32 /*lfWidth*/, f32 lfHeight,
                                                bool lbSelected, f32 lfItemWidth)
        {
            if (!lbSelected)
                return;

            const f32 lfBorder = GetMetrics().mfWindowBorderSize;
            const Vector2 lv2Position(lfX - lfBorder, lfY - lfBorder);
            const Vector2 lv2Size(lfItemWidth + lfBorder * 2.0f,
                                     lfHeight + lfBorder * 2.0f);
            lpRender->DrawBox(lv2Position, lv2Size, GetPalette().mColourHighlight);
        }

        void MenuItem::ComputeSizeFromText(const char* lpcCaption)
        {
            // DWARF CgsMenuItem.cpp:154 supplies the text size used across the renderer calls.
            const f32 lfTextSize = GetMetrics().mfTextSize;
            mfWidth = Get2DRenderer()->CalcTextWidth(lpcCaption, lfTextSize);
            mfHeight = lfTextSize;
        }

        const Palette& MenuItem::GetPalette() const
        {
            return DebugManager::GetInstance()->GetUI().GetPalette();
        }

        const Metrics& MenuItem::GetMetrics() const
        {
            return DebugManager::GetInstance()->GetUI().GetMetrics();
        }

        Debug2DImmediateRender* MenuItem::Get2DRenderer() const
        {
            return DebugManager::GetInstance()->GetUI().Get2DRenderer();
        }
    }
}
