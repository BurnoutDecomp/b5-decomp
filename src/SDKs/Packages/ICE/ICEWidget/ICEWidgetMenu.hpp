#ifndef SDKS_PACKAGES_ICE_ICEWIDGET_ICEWIDGETMENU_HPP
#define SDKS_PACKAGES_ICE_ICEWIDGET_ICEWIDGETMENU_HPP

#include "types.hpp"
#include <cstddef>                                            // offsetof
#include "SDKs/Packages/ICE/ICEWidget/ICEWidget.hpp"          // ICE::ICEWidget base
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetMenuItem.hpp"  // ICE::ICEWidgetMenuItem (the row entries)
#include "SDKs/Packages/ICE/ICERender.hpp"                    // ICE::ICERender (Render's parameter)
#include "SDKs/Packages/ICE/ICEMemory.hpp"                    // ICE::ICEMemory::GetMemory (row buffer)

// ============================================================================
// SDKs/Packages/ICE/ICEWidget/ICEWidgetMenu.hpp
//
// ICE::ICEWidgetMenu -- the dev-only ICE camera-take editor's on-screen menu
// widget. A scrollable grid of selectable text cells: a fixed number of rows,
// each row an ICEWidgetMenuItem with up to four text columns. The widget draws
// its own background box, a highlight box behind the selected row, an optional
// scrollbar, and then each visible cell as on-screen text (or an icon for the
// "<ICON>" cell marker). ICEController owns the family: ConstructMenus builds
// each menu, RefreshMenu fills the cells, JoyHandler drives MoveUp/MoveDown, and
// RenderMenus draws them.
//
// The menu's geometry is data-driven by a per-style table family keyed on the
// style index (mu... member at +0x00). Construct seeds the row/column/visible
// counts from that table; GetWidth sums the per-style column widths to size the
// background box. The five tables (row count, visible-line count, column count,
// a "selectable" flag, and the per-column width array) live in the ICE data
// segment and are reached only through the style index, so they are NOT modelled
// as members here -- they are file-local statics in the .cpp keyed by style.
//
// LAYOUT (all offsets PROVEN by the function bodies; pinned with static_assert):
//   miStyle           @0x00  -- style index; the key into the per-style tables.
//   miNumRows         @0x04  -- number of rows (row buffer is miNumRows entries).
//   miNumColumns      @0x08  -- number of columns per row (cells per ICEWidgetMenuItem).
//   miMaxVisibleRows  @0x0C  -- rows shown at once (scroll window height).
//   miScrollTop       @0x10  -- index of the first visible row (scroll position).
//   miSelectedRow     @0x14  -- selected row index, or -1 when this menu is not
//                               selectable (set from the per-style selectable flag).
//   mSelectColour     @0x20  -- the selection box's colour; only written when selectable.
//   mpRows            @0x30  -- ICEWidgetMenuItem* row buffer (miNumRows entries,
//                               164-byte stride), allocated from the ICE edit heap.
//   mfX               @0x34  -- screen-space left edge of the menu.
//   mfY               @0x38  -- screen-space top edge of the menu.
//
// FLAG: there is no layout reference for this widget. Every member NAME follows
//       the project Hungarian convention; every member TYPE/OFFSET is DERIVED from
//       the field accesses across the seven bodies. The roles of the count fields
//       (rows vs columns vs visible vs scroll-top vs selected) are inferred from how
//       Construct seeds them and how Render/Move* consume them.
// ============================================================================

namespace ICE
{

// The menu-string clamp diagnostic: both the widget's cell fill and the controller's RefreshMenu substitute it for a label
// that exceeds the cell stride (one string in BrnICEUnity's single translation unit).
static const char* const KPC_ICE_MENU_TOO_LONG = "<Menu String is too long!>";

    // The menu constants and the seven menu styles. ARTIST holds them at 0x8207AB9C..0x8207AC97, before the controller's
    // literals, and the controller reads 5.0f through this copy (0x8207ABAC, 0x8253F4E8): they are declared in this header.
    // The floats at 0x8207AB98..0x8207ABB3 in ARTIST's order; the roles follow the uses in Render and GetWidth. The 4.0f at 0x8207ABB4
    // fills the gap before the aligned kaMenuStyles: it is ICEWidgetWideScrMarker.hpp's.
    // PROVISIONAL NAMES: no DWARF/PS3/SDK name found.
    static const f32 KF_ICE_MENU_ICON_WIDTH  = 20.0f;   // 0x8207AB98
    static const f32 KF_ICE_MENU_ICON_HEIGHT = 18.0f;   // 0x8207AB9C
    static const f32 KF_ICE_MENU_ROW_HEIGHT  = 20.0f;   // 0x8207ABA0
    static const f32 KF_ICE_MENU_MARGIN_X    = 10.0f;   // 0x8207ABA4
    static const f32 KF_ICE_MENU_MARGIN_Y    = 10.0f;   // 0x8207ABA8
    static const f32 KF_ICE_MENU_INSET_Y     = 5.0f;    // 0x8207ABAC
    static const f32 KF_ICE_MENU_INSET_X     = 5.0f;    // 0x8207ABB0

    struct MenuStyle
    {
        s32 miNumRows;
        s32 miMaxVisibleRows;
        s32 miNumColumns;
        u8  mbSelectable;
        f32 mafColumnWidths[KI_ICE_MENU_MAX_ITEMS];
    };

    CGS_STATIC_ASSERT((offsetof(MenuStyle, mbSelectable) == 0x0C), "ARTIST menu selection byte");
    CGS_STATIC_ASSERT((offsetof(MenuStyle, mafColumnWidths) == 0x10), "ARTIST menu column widths");
    CGS_STATIC_ASSERT((sizeof(MenuStyle) == 0x20), "ARTIST menu style stride");
    CGS_STATIC_ASSERT((sizeof(ICEWidgetMenuItem) == 0xA4), "ARTIST menu row stride");

    static const MenuStyle kaMenuStyles[] =
    {
        {  8,  8, 3, 1, { 110.0f, 180.0f, 50.0f, 0.0f } },
        { 10,  5, 2, 1, { 170.0f, 120.0f,  0.0f, 0.0f } },
        { 20,  5, 1, 1, { 100.0f,   0.0f,  0.0f, 0.0f } },
        { 20, 20, 2, 1, { 180.0f,  25.0f,  0.0f, 0.0f } },
        {  3,  3, 1, 1, { 310.0f,   0.0f,  0.0f, 0.0f } },
        {  2,  2, 1, 1, {  50.0f,   0.0f,  0.0f, 0.0f } },
        { 17, 17, 2, 0, { 250.0f, 250.0f,  0.0f, 0.0f } },
    };

    // The empty cell's text: ClearMenuContent writes it to every cell and GetNumNonEmptyItems compares with it.
    extern const char ICE_MENU_EMPTY_STR[];

    struct ICEWidgetMenu : public ICEWidget
    {
        // ------------------------------------------------------------------
        // Build the menu over `lpMemory`: seed the row/column/visible counts and
        // the selectable flag from the per-style tables (keyed on liStyle), store
        // the screen position, allocate the row buffer from the ICE edit heap, and
        // Prepare() each row entry. Defined here: every ARTIST unit that includes this
        // header holds kaMenuStyles (0x820BA630, 0x820C0E60, 0x8200DBF0), which only a
        // body in the header reads.
        // ------------------------------------------------------------------
        void Construct(ICEMemory* lpMemory, s32 liStyle, f32 lfX, f32 lfY)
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

        // ------------------------------------------------------------------
        // Reset every cell back to the empty sentinel (clamping the over-long
        // sentinel to a diagnostic string). OWNED here.
        // ------------------------------------------------------------------
        void ClearMenuContent();

        // ------------------------------------------------------------------
        // The width of the menu's background box: the left/right margins plus the
        // sum of the per-style column widths. The body is in the .cpp: its callers keep `this`, a float and the sub menu
        // in volatile registers across the call (0x82531FC0..EC, 0x82532664..80), which the compiler does only for a
        // function no other object can define.
        // ------------------------------------------------------------------
        f32 GetWidth();
        // ConstructMenus evaluates the Y ahead of the X and then stores the X first (0x82531FC8..0x82531FEC): the arguments of a
        // small inline. PROVISIONAL NAME: no DWARF/PS3/SDK name found.
        void SetPosition(f32 lfX, f32 lfY) { mfX = lfX; mfY = lfY; }

        // ARTIST expands both in ICEController::JoyHandler (the "<Invalid lineID>" string at 0x8253E258, the
        // bounds test and the store at 0x8253ECE8..0x8253ED00).
        const char* GetValueAt(s32 liLine, s32 liColume) const
        {
            if (liLine >= miNumRows || liLine < 0)
                return "<Invalid lineID>";
            return mpRows[liLine].GetEntryAtColume(liColume);
        }
        void SetValueAt(s32 liLine, s32 liColume, const char* lpcText)
        {
            if (liLine < miNumRows && liLine >= 0)
                mpRows[liLine].SetEntryAtColume(liColume, lpcText);
        }
        void SetSelectedItemIndex(s32 liLine)
        {
            if (liLine < miNumRows && liLine >= 0)
                miSelectedRow = liLine;
        }

        // ------------------------------------------------------------------
        // The count of rows that contain at least one non-empty cell, scanning
        // from the last row down (used as the selectable-row count / wrap bound).
        // OWNED here.
        // ------------------------------------------------------------------
        s32 GetNumNonEmptyItems();

        // Place a sub menu to the right of this one, level with a line. PS3 symbol table:
        // ICEWidgetMenu::SetSubMenuPosition(ICEWidgetMenu*, int). ARTIST expands it in ICEController::RefreshMenu
        // (0x82532668..0x82532680).
        void SetSubMenuPosition(ICEWidgetMenu* lpSubMenu, s32 liLine);

        // ------------------------------------------------------------------
        // Move the selection up one row, wrapping to the last non-empty row at the
        // top. OWNED here.
        // ------------------------------------------------------------------
        void MoveUp();

        // ------------------------------------------------------------------
        // Move the selection down one row, wrapping to the first row at the bottom.
        // OWNED here.
        // ------------------------------------------------------------------
        void MoveDown();

        // ------------------------------------------------------------------
        // Draw the menu: background box, selection highlight + scrollbar, then each
        // visible cell as on-screen text (or an icon for the "<ICON>" marker).
        // OWNED here.
        // ------------------------------------------------------------------
        void Render(ICERender* lpRender);

        // --- layout (offsets proven by the seven bodies) ------------------
        s32  miStyle;            // +0x00  style index (key into the per-style tables)
        s32  miNumRows;          // +0x04  number of rows
        s32  miNumColumns;       // +0x08  columns per row
        s32  miMaxVisibleRows;   // +0x0C  rows shown at once (scroll window)
        s32  miScrollTop;        // +0x10  first visible row index
        s32  miSelectedRow;      // +0x14  selected row, or -1 when not selectable
        Vector4 mSelectColour;   // +0x20  the selection box's colour (Construct 0x82531018, Render 0x82534D78)
        ICEWidgetMenuItem* mpRows; // +0x30  row buffer (miNumRows * 164 bytes)
        f32  mfX;                // +0x34  screen-space left edge
        f32  mfY;                // +0x38  screen-space top edge
    };

    // Pin the offsets the bodies touch. The base is empty (EBO), so miStyle lands
    // at offset 0. Offsets through mSelectColour are pointer-width-invariant and are
    // asserted directly. mpRows / mfX / mfY are documented at their 32-bit offsets
    // (+0x30 / +0x34 / +0x38) in the comments above but NOT static_asserted: the
    // single pointer mpRows widens from 4 to 8 bytes on the 64-bit compile host, so
    // the two trailing floats shift +4 there (the same pointer-widening caveat the
    // committed ICEData.hpp records for its post-pointer members). The 32-bit
    // layout the bodies encode is unchanged.
    CGS_STATIC_ASSERT((offsetof(ICEWidgetMenu, miStyle)          == 0x00), "ICEWidgetMenu::miStyle offset");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetMenu, miNumRows)        == 0x04), "ICEWidgetMenu::miNumRows offset");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetMenu, miNumColumns)     == 0x08), "ICEWidgetMenu::miNumColumns offset");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetMenu, miMaxVisibleRows) == 0x0C), "ICEWidgetMenu::miMaxVisibleRows offset");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetMenu, miScrollTop)      == 0x10), "ICEWidgetMenu::miScrollTop offset");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetMenu, miSelectedRow)    == 0x14), "ICEWidgetMenu::miSelectedRow offset");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetMenu, mSelectColour)    == 0x20), "ICEWidgetMenu::mSelectColour offset");
}

#endif // SDKS_PACKAGES_ICE_ICEWIDGET_ICEWIDGETMENU_HPP
