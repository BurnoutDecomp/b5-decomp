// ============================================================================
// SDKs/Packages/ICE/ICEWidget/ICEWidgetMenu.cpp
//
// ICE::ICEWidgetMenu -- the dev-only ICE camera-take editor's scrollable menu
// widget. Seven functions:
//
//   * Construct        -- seed the row/column/visible counts + selectable flag
//                         from the per-style tables, store the position, allocate
//                         the row buffer from the ICE edit heap, Prepare each row.
//   * ClearMenuContent -- reset every cell to the empty sentinel.
//   * GetWidth         -- background-box width = margins + per-style column widths.
//   * GetNumNonEmptyItems -- count of rows with at least one non-empty cell.
//   * MoveUp / MoveDown   -- step the selection with wrap, using the count above.
//   * Render           -- draw the background box, the selection highlight, the
//                         scrollbar, and each visible cell (text, or an icon for
//                         the "<ICON>" marker).
//
// ARTIST 8207ABB8: seven menu styles supply row and column counts, selection,
// and column widths. ConstructMenus passes each style index once.
// ============================================================================

#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetMenu.hpp"
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetIcon.hpp"   // ICE::ICEWidgetIcon (the "<ICON>" cell)
#include "SDKs/Packages/ICE/ICEMemory.hpp"                 // ICE::ICEMemory::GetMemory (row buffer)
#include "SDKs/Packages/ICE/ICEMath.hpp"                   // ICE::Matrix4 (RenderPoly context slot)
#include "SDKs/Packages/ICE/ICERender.hpp"                 // ICE::ICERender::RenderPoly / ScrPrintf
#include "rw/core/stdc/stdc.h"                             // rw::core::stdc string wrappers

namespace ICE
{
    // The empty cell's text (extern-declared in the header).
    const char* const KPC_ICE_MENU_EMPTY_CELL = " ";   // ARTIST 0x8207ACCC: one space (20 00), loaded at 0x8252D208

    // ------------------------------------------------------------------------
    // ICEWidgetMenu::Construct
    // ------------------------------------------------------------------------
    void ICEWidgetMenu::Construct(ICEMemory* lpMemory, s32 liStyle, f32 lfX, f32 lfY)
    {
        // Position + style key.
        mfX     = lfX;
        mfY     = lfY;
        miStyle = liStyle;

        miNumRows        = kaMenuStyles[liStyle].miNumRows;
        miMaxVisibleRows = kaMenuStyles[liStyle].miMaxVisibleRows;
        miNumColumns     = kaMenuStyles[liStyle].miNumColumns;

        // Selectable menus start at row 0; non-selectable menus carry -1.
        if (kaMenuStyles[liStyle].mbSelectable)
        {
            miSelectedRow = 0;
        }
        else
        {
            miSelectedRow = -1;
        }

        // Scroll always starts at the top.
        miScrollTop = 0;

        if (miSelectedRow != -1)
        {
            mSelectColour = Vector4(20.0f, 100.0f, 20.0f, 128.0f);
        }

        // Allocate the row buffer from the ICE edit heap (miNumRows entries, one
        // ICEWidgetMenuItem == 164 bytes each), then Prepare each row.
        mpRows = (ICEWidgetMenuItem*)lpMemory->GetMemory(
            (u32)(sizeof(ICEWidgetMenuItem) * miNumRows));
        if (mpRows)
        {
            for (s32 liRow = 0; liRow < miNumRows; ++liRow)
            {
                mpRows[liRow].Prepare(miNumColumns);
            }
        }
    }

    // ------------------------------------------------------------------------
    // ICEWidgetMenu::SetSubMenuPosition
    // ------------------------------------------------------------------------
    void ICEWidgetMenu::SetSubMenuPosition(ICEWidgetMenu* lpSubMenu, s32 liLine)
    {
        lpSubMenu->mfX = GetWidth() + mfX;
        lpSubMenu->mfY = ((f32)liLine * 20.0f /* 0x820054CC, the literal pool */ + mfY) + KF_ICE_MENU_INSET_Y;
    }

    // ------------------------------------------------------------------------
    // ICEWidgetMenu::ClearMenuContent
    // ------------------------------------------------------------------------
    void ICEWidgetMenu::ClearMenuContent()
    {
        for (s32 liRow = 0; liRow < miNumRows; ++liRow)
        {
            for (s32 liCol = 0; liCol < miNumColumns; ++liCol)
            {
                SetValueAt(liRow, liCol, KPC_ICE_MENU_EMPTY_CELL);
            }
        }
    }

    // ------------------------------------------------------------------------
    // ICEWidgetMenu::GetWidth
    // ------------------------------------------------------------------------
    f32 ICEWidgetMenu::GetWidth()
    {
        // The left margin, the style's column widths, the right margin.
        f32 lfWidth = KF_ICE_MENU_MARGIN_X;
        for (s32 liCol = 0; liCol < miNumColumns; ++liCol)
        {
            lfWidth += kaMenuStyles[miStyle].mafColumnWidths[liCol];
        }
        lfWidth += KF_ICE_MENU_MARGIN_X;
        return lfWidth;
    }

    // ------------------------------------------------------------------------
    // ICEWidgetMenu::GetNumNonEmptyItems
    // ------------------------------------------------------------------------
    s32 ICEWidgetMenu::GetNumNonEmptyItems()
    {
        // The last row that has a cell with any text fixes the count.
        for (s32 liRow = miNumRows - 1; liRow >= 0; --liRow)
        {
            for (s32 liCol = 0; liCol < miNumColumns; ++liCol)
            {
                if (rw::core::stdc::StringCompare(GetValueAt(liRow, liCol), KPC_ICE_MENU_EMPTY_CELL) != 0)
                {
                    return liRow + 1;
                }
            }
        }
        return 0;
    }

    // ------------------------------------------------------------------------
    // ICEWidgetMenu::MoveUp
    // ------------------------------------------------------------------------
    void ICEWidgetMenu::MoveUp()
    {
        if (miSelectedRow > 0)
            miSelectedRow--;
        else
            miSelectedRow = GetNumNonEmptyItems() - 1;
    }

    // ------------------------------------------------------------------------
    // ICEWidgetMenu::MoveDown
    // ------------------------------------------------------------------------
    void ICEWidgetMenu::MoveDown()
    {
        // Step down, wrapping to the top once past the last non-empty row.
        if (miSelectedRow < GetNumNonEmptyItems() - 1)
            miSelectedRow++;
        else
            miSelectedRow = 0;
    }

    // ------------------------------------------------------------------------
    // ICEWidgetMenu::Render
    // ------------------------------------------------------------------------
    void ICEWidgetMenu::Render(ICERender* lpRender)
    {
        const s32 liNumItems = GetNumNonEmptyItems();
        if (liNumItems == 0)
        {
            return;   // nothing to draw
        }

        s32 liVisible = liNumItems;
        if (miMaxVisibleRows <= liNumItems)
        {
            liVisible = miMaxVisibleRows;
        }

        // The background box; it is 6 wider when there is a scroll bar.
        f32 lfScrollBarWidth = 0.0f;
        if (liVisible < liNumItems)
        {
            lfScrollBarWidth = 6.0f;
        }

        Poly lPoly;
        {
            lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = mfX;
            lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = (GetWidth() + mfX) + lfScrollBarWidth;
            lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfY;
            lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = ((f32)liVisible * KF_ICE_MENU_ROW_HEIGHT + mfY) + KF_ICE_MENU_MARGIN_Y;
            lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 8.0f;
            const Vector4 lColour(0.0f, 0.0f, 0.0f, 200.0f);
            lpRender->RenderPoly(&lPoly, &lColour, &lColour, &lColour, &lColour);
        }

        if (miSelectedRow >= 0)
        {
            // Keep the selected row inside the scroll window.
            if (miSelectedRow >= miScrollTop + liVisible)
            {
                miScrollTop = miSelectedRow - liVisible + 1;
            }
            else if (miSelectedRow < miScrollTop)
            {
                miScrollTop = miSelectedRow;
            }

            const s32 liRowOnScreen = miSelectedRow - miScrollTop;
            lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = mfX + KF_ICE_MENU_INSET_X;
            lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = (GetWidth() + mfX) - KF_ICE_MENU_INSET_X;
            lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = ((f32)liRowOnScreen * KF_ICE_MENU_ROW_HEIGHT + mfY) + KF_ICE_MENU_INSET_Y;
            lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = ((f32)(liRowOnScreen + 1) * KF_ICE_MENU_ROW_HEIGHT + mfY) + KF_ICE_MENU_INSET_Y;
            lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 7.0f;
            lpRender->RenderPoly(&lPoly, &mSelectColour, &mSelectColour, &mSelectColour, &mSelectColour);

            if (liVisible < liNumItems)
            {
                // The scroll bar: its track, and the thumb inside it.
                const f32 lfLeft   = GetWidth() + mfX;
                const f32 lfTop    = mfY + KF_ICE_MENU_INSET_Y;
                const f32 lfHeight = (f32)liVisible * KF_ICE_MENU_ROW_HEIGHT;
                const f32 lfThumbTop = ((f32)miScrollTop / (f32)liNumItems) * lfHeight;
                {
                    lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfLeft - 2.0f;
                    lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = lfLeft + 6.0f;
                    lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = lfTop - 2.0f;
                    lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = (lfHeight + lfTop) + 2.0f;
                    lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 7.0f;
                    const Vector4 lColour(0.0f, 0.0f, 0.0f, 220.0f);
                    lpRender->RenderPoly(&lPoly, &lColour, &lColour, &lColour, &lColour);
                }
                {
                    lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfLeft;
                    lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = lfLeft + 4.0f /* 0x82004EF4, the literal pool */;
                    lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = lfThumbTop + lfTop;
                    lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = (((f32)liVisible / (f32)liNumItems) * lfHeight + lfThumbTop) + lfTop;
                    lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 6.0f;
                    const Vector4 lColour(255.0f, 255.0f, 100.0f, 0.0f);
                    lpRender->RenderPoly(&lPoly, &lColour, &lColour, &lColour, &lColour);
                }
            }
        }

        // The cells, column by column: an "<ICON>" cell as an icon, any other as text.
        f32 lfColumnX = mfX + KF_ICE_MENU_MARGIN_X;
        for (s32 liCol = 0; liCol < miNumColumns; ++liCol)
        {
            for (s32 liRow = miScrollTop; liRow < ((miScrollTop + liVisible < liNumItems) ? miScrollTop + liVisible : liNumItems); ++liRow)
            {
                const f32 lfRowY = ((f32)(liRow - miScrollTop) * KF_ICE_MENU_ROW_HEIGHT + mfY) + KF_ICE_MENU_INSET_Y;
                if (rw::core::stdc::StringCompare(GetValueAt(liRow, liCol), "<ICON>") == 0)
                {
                    ICEWidgetIcon lIcon;
                    lIcon.Prepare(lfColumnX, lfRowY, KF_ICE_MENU_ICON_WIDTH, KF_ICE_MENU_ICON_HEIGHT);
                    lIcon.Render(lpRender);
                }
                else
                {
                    lpRender->ScrPrintf((s32)lfColumnX, (s32)lfRowY, 16.0f, GetValueAt(liRow, liCol));
                }
            }
            lfColumnX += kaMenuStyles[miStyle].mafColumnWidths[liCol];
        }
    }
}
