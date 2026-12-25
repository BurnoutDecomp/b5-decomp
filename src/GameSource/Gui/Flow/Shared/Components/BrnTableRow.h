#pragma once

// ===================================================================================
// BrnGui::TableRow / BrnGui::TableRowDataSet  -- owning header
//   b5-decomp/src/GameSource/Gui/Flow/Shared/Components/BrnTableRow.h
//   class:BrnGui::TableRow   class:BrnGui::TableRowDataSet
//
// A row of a GUI table: a SelectableGroup whose selectables are an array of up to 16
// TableCell children (each wrapping a text-field or icon component). TableRowDataSet is the
// row's backing data record (16 cells of either text or an integer).
//
// CLASS SHAPE (DecFIGS DWARF GameSource/Gui/Flow/Shared/Components/BrnTableRow.h, gated on
// the X360 ledger). TableRow : public SelectableGroup; layout proven from the X360 ARTIST
// asm (Construct @0x824E6F00, Clear @0x824E4D00, FindState @0x824E4EE8). Member byte offsets
// are guest references; the gate compiles 64-bit, so every member is accessed BY NAME:
//   maCells[16]        row+0x238 .. +0x2F7  (16 TableCell, 0xC bytes each -- by-value)
//   mpData             row+0x2F8            (backing TableRowDataSet*)
//   mePreviousState    row+0x2FC            (last computed TableRowStates; init INVISIBLE)
//   miNumColumns       row+0x300            (s8 live cell count; Construct stores a7)
//   mbEnableShowingAnim row+0x301           (FindState reads it for the SHOWING states)
// (The wrap flag the row toggles lives in the base as SelectableGroup::mbWrapped @+0xA6.)
//
// TableRowDataSet layout proven from Clear @0x824E4F68:
//   maCellData[16]     +0x000 .. +0x3FF  (16 x 64-byte CellData unions; first word set -1)
//   maiCellInt[16]     +0x400 .. +0x43F  (per-cell secondary int word, cleared to 0)
//   mabCellFlags[16]   +0x440 .. +0x44F  (per-cell flag byte, cleared to 0)
//
// macAptStateText / KAC_STATE_NAMES are FILE-STATIC scratch/data in BrnTableRow.cpp
// (DWARF "extern ... BrnTableRow.cpp:24/35"), NOT members -- they are not declared here.
// ===================================================================================

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT_STREAM_AT
#include "GameSource/Gui/Flow/Shared/Components/BrnSelectableGroup.h"   // base (by inheritance)
#include "GameSource/Gui/Flow/Shared/Components/BrnTableCell.h"         // BrnGui::TableCell (by value)
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h"     // CgsGui::StateInterface / GuiComponent
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                         // BrnGui::GuiFlow

namespace BrnGui
{
    class GuiCache;

    // The row's backing data: 16 cells, each either text or an integer.
    struct TableRowDataSet
    {
        static const s32 KI_MAX_CELLS_PER_ROW = 16;
        static const u8  KU_MAX_NAME_LENGTH   = 64;

        // One cell's value: text OR an integer (DWARF BrnTableRow.h:191).
        union CellData
        {
            char    macText[KU_MAX_NAME_LENGTH];   // 64 bytes
            s32     miInt;
        };

        // @0x824E4F68 -- reset every cell: set the value to "unset" (first word -1) and clear
        // the two per-cell side arrays. (DWARF declares void; BrnTableRow.h:198.)
        void Clear();

        const char* GetText(s32 liCell) const;
        s32  GetInteger(s32 liCell) const;
        s32  GetColourValue(s32 liCell) const;   // reads maiCellInt[liCell]   (@0x824E4678)
        bool GetUseColour(s32 liCell) const;     // reads mabCellFlags[liCell] (@0x824E4728)
        void SetText(s32 liCell, const char* lpacText);
        // @0x824834F0 -- store the cell value as an int. Header inline: the assert names this header, and
        // OnlineInstantResultsState::OnEnter inlines it (0x82494680..0x82494694).
        void SetInteger(s32 liCell, s32 liValue)
        {
            CGS_ASSERT_STREAM_AT(liCell >= 0 && liCell < KI_MAX_CELLS_PER_ROW,
                "TableRowDataSet::SetInteger() invalid index specified",
                "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnTableRow.h", 513);

            maCellData[liCell].miInt = liValue;
        }
        void SetColourValue(s32 liCell, s32 liValue);   // writes maiCellInt[liCell]   (@0x824835A0)
        void SetUseColour(s32 liCell, bool lbUseColour);  // writes mabCellFlags[liCell] (@0x82483658)

    private:
        CellData maCellData[KI_MAX_CELLS_PER_ROW];   // +0x000 (each 64 bytes)
        s32      maiCellInt[KI_MAX_CELLS_PER_ROW];   // +0x400 (per-cell secondary int)
        bool     mabCellFlags[KI_MAX_CELLS_PER_ROW]; // +0x440 (per-cell use-colour flag)
    };

    class TableRow : public SelectableGroup
    {
    public:
        static const u8 KU_MAX_NAME_LENGTH    = 64;
        static const s8 KI_MAX_CELLS_PER_ROW  = 16;

        // The row's display state, computed by FindState from its flags (DWARF :149).
        enum TableRowStates
        {
            E_TABLEROWSTATES_UNUSED                = 0,
            E_TABLEROWSTATES_INVISIBLE             = 1,
            E_TABLEROWSTATES_DISABLED              = 2,
            E_TABLEROWSTATES_UNHIGHLIGHTED         = 3,
            E_TABLEROWSTATES_HIGHLIGHTED           = 4,
            E_TABLEROWSTATES_SHOWING_HIGHLIGHTED   = 5,
            E_TABLEROWSTATES_SHOWING_UNHIGHLIGHTED = 6,
            E_TABLEROWSTATES_COUNT                 = 7,
        };

        // @0x824E6F00 -- build the row: validate its arguments, run the base Construct, clear
        // the cell array, then build miNumColumns cells (names formatted "<cellname>_<idx>").
        // PARAM ORDER/ROLES are taken from the X360 ASM (the DWARF labels positions 3 and 7
        // "parentName"/"cellName" but the asm asserts position 3 as the cell name -- "Invalid
        // cell name passed in" -- and forwards position 7 to the base Construct as parentName,
        // so the two are named here by their true asm role).
        void Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                       const char* lpacCellName, CgsGui::GuiComponent** lppComponents,
                       const TableCell::TableCellComponentTypes* lpeComponentTypes,
                       s32 liNumColumns, const char* lpacParentName, u64 luAptId);

        // @0x824E4BF8 -- (re)show the row at a column count, optionally enabling its showing
        // animation. Asserts 0 <= liColumn <= miNumColumns.
        void SetupRow(s32 liColumn, bool lbEnableShowingAnim);

        // Row vtable off_82073140 (written by Table::Table @0x82500F40), read from the ARTIST
        // .rdata: slots 0..3 Selectable's, 4 Select (an empty body, ICF-folded with every
        // other empty `blr`), 5 TableRow::Update, 6 TableRow::Clear, 7..12 SelectableGroup's,
        // then the two the row declares itself: 13 HighlightNext, 14 HighlightPrevious.

        // DWARF BrnTableRow.h:232 -- a row is never selected; slot 4 is `blr` (0x8284CB38).
        virtual void Select() {}

        // @0x824E99C8 -- slot 5.
        virtual void Update();

        // @0x824E4D00 -- reset the row to its empty/invisible state. Slot 6.
        virtual void Clear();

        // @0x824E4DE0 -- highlight the next selectable without the quiet flag: forwards to the
        // base. Slot 13.
        virtual bool HighlightNext();
        // @0x824E4DE8 (ICF-folded with MenuComponent::HighlightPrevious, the same two
        // instructions) -- the mirror. Slot 14.
        virtual bool HighlightPrevious();

        // @0x824E4DF0 -- register the row's apt component, and each cell's component, as
        // expected on the given flow layer.
        void AppendExpectedAptComponent(GuiFlow leFlow, GuiCache* lpGuiCache);

        void SetData(TableRowDataSet* lpData);
        const char* GetText(s32 liCell) const;
        void SetText(s32 liCell, const char* lpacText);
        u32  GetIconState(s32 liCell) const;
        void SetIconState(s32 liCell, u32 luState);

        // @0x82483288 -- &maCells[liIndex]; bounds-checked 0 <= liIndex < 16. Used by SetIconState.
        TableCell* GetSelectable(s32 liIndex);
        // @0x82489210 -- set a cell's colour value + use-colour flag, then dirty.
        void SetColourValue(s32 liColumn, s32 liColour);
        // @0x82489300 -- set a TextField cell's text from a localised string (asserts IsText()).
        void SetLocalisedText(s32 liColumn, const char* lpacText,
                              CgsLanguage::LanguageManager::ParameterFormatType leFormat,
                              s32 liNumParams, const char* const* lppacParams,
                              CgsLanguage::LanguageManager::ParameterFormatType* lpeParamFormats);

        // DWARF BrnTableRow.h:381, header-inline (no ARTIST copy: Table::SetupTable 0x824E6BAC
        // stores the byte straight into the row).
        void SetEnableShowingAnim(bool lbEnable) { mbEnableShowingAnim = lbEnable; }

    private:
        // @0x824E4EE8 -- derive the row's display state from its component flags + previous
        // state + showing-anim flag.
        TableRowStates FindState() const;

        TableCell        maCells[16];          // row+0x238 (by value, 0xC bytes each)
        TableRowDataSet* mpData;               // row+0x2F8
        TableRowStates   mePreviousState;      // row+0x2FC
        s8               miNumColumns;         // row+0x300
        bool             mbEnableShowingAnim;  // row+0x301
    };
}

#ifndef CGS_ARTIST_BRNTABLEROW_H_FILE
#define CGS_ARTIST_BRNTABLEROW_H_FILE "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnTableRow.h"   // the header-inline accessors' assert path
#endif

namespace BrnGui {
    // @0x82483288 -- return a pointer to the row's cell at liIndex (&maCells[liIndex]).
    // stride 0xC, base row+0x238. Bounds-checked 0 <= liIndex < 16.
    inline TableCell* TableRow::GetSelectable(s32 liIndex)
    {
        CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < KI_MAX_CELLS_PER_ROW,
            "TableRow::GetSelectable() invalid index specified", CGS_ARTIST_BRNTABLEROW_H_FILE, 395); // X360 line 395

        return &maCells[liIndex];
    }

    // @0x824E4468 -- attach the row's backing data set and dirty the component.
    inline void TableRow::SetData(TableRowDataSet* lpData)
    {
        CGS_ASSERT_STREAM_AT(lpData != 0, "TableRow::SetData() Invalid DataSet", CGS_ARTIST_BRNTABLEROW_H_FILE, 271); // X360 line 271

        mpData = lpData;
        SetDirty();
    }

    // @0x824890E8 -- set a cell's text directly in the backing data set and dirty the component.
    inline void TableRow::SetText(s32 liCell, const char* lpacText)
    {
        CGS_ASSERT_STREAM_AT(mpData != 0, "TableRow::SetText() Row data not set", CGS_ARTIST_BRNTABLEROW_H_FILE, 302); // X360 line 302
        CGS_ASSERT_STREAM_AT(lpacText != 0, "invalid text specified", CGS_ARTIST_BRNTABLEROW_H_FILE, 303);             // X360 line 303

        mpData->SetText(liCell, lpacText);

        SetDirty();
    }

    // @0x82489210 -- set a cell's colour: drive the cell's text-field colour and record the
    // value + "use colour" flag in the backing data set, then dirty the component.
    inline void TableRow::SetColourValue(s32 liColumn, s32 liColour)
    {
        CGS_ASSERT_STREAM_AT(mpData != 0, "TableRow::SetText() Row data not set", CGS_ARTIST_BRNTABLEROW_H_FILE, 320); // X360 line 320 (shared string)

        maCells[liColumn].SetColourValue(static_cast<u32>(liColour));
        mpData->SetColourValue(liColumn, liColour);
        mpData->SetUseColour(liColumn, true);

        SetDirty();
    }

    // @0x82489300 -- set a cell's text from a localised string. Only valid on TextField cells
    // (asserts maCells[liColumn].meComponentType == TEXTFIELD, via the public IsText() accessor).
    // Formats the localised text into the cell's text field, then mirrors the resolved text
    // into the backing data set. (No dirty flag raised -- matches the X360.)
    inline void TableRow::SetLocalisedText(s32 liColumn, const char* lpacText,
                                    CgsLanguage::LanguageManager::ParameterFormatType leFormat,
                                    s32 liNumParams, const char* const* lppacParams,
                                    CgsLanguage::LanguageManager::ParameterFormatType* lpeParamFormats)
    {
        CGS_ASSERT_STREAM_AT(mpData != NULL, "TableRow::SetLocalisedText() Row data not set",
                             CGS_ARTIST_BRNTABLEROW_H_FILE, 345);
        CGS_ASSERT_STREAM_AT(lpacText != NULL, "invalid text specified", CGS_ARTIST_BRNTABLEROW_H_FILE, 346);
        CGS_ASSERT_STREAM_AT(maCells[liColumn].IsText(),
            "Trying to set localised text to something that is not a textfield in TableRow::SetLocalisedText()",
            CGS_ARTIST_BRNTABLEROW_H_FILE, 347);

        TableCell& lrCell = maCells[liColumn];
        lrCell.SetLocalisedText(lpacText, leFormat, liNumParams, lppacParams, lpeParamFormats);
        mpData->SetText(liColumn, lrCell.GetText());
    }

    // @0x824894C8 -- set a cell's icon state: record the integer state in the backing data
    // set (validated against the row's cells) and dirty the component.
    inline void TableRow::SetIconState(s32 liCell, u32 luState)
    {
        CGS_ASSERT_STREAM_AT(mpData != 0, "TableRow::SetText() Row data not set", CGS_ARTIST_BRNTABLEROW_H_FILE, 378); // X360 line 378 (shared string)
        CGS_ASSERT_STREAM_AT(GetSelectable(liCell) != 0, "Invalid selectable specified", CGS_ARTIST_BRNTABLEROW_H_FILE, 379); // X360 line 379

        mpData->SetInteger(liCell, static_cast<s32>(luState));

        SetDirty();
    }

    // @0x824E4518 -- return a pointer to the cell's text buffer (X360 liCell*64 ==
    // &maCellData[liCell]).
    inline const char* TableRowDataSet::GetText(s32 liCell) const
    {
        CGS_ASSERT_STREAM_AT(liCell >= 0 && liCell < KI_MAX_CELLS_PER_ROW,
            "TableRowDataSet::GetText() invalid index specified", CGS_ARTIST_BRNTABLEROW_H_FILE, 439); // X360 line 439

        return maCellData[liCell].macText;
    }

    // @0x824E45C8 -- read the cell value as an int (through the CellData union's leading word).
    inline s32 TableRowDataSet::GetInteger(s32 liCell) const
    {
        CGS_ASSERT_STREAM_AT(liCell >= 0 && liCell < KI_MAX_CELLS_PER_ROW,
            "TableRowDataSet::GetInteger() invalid index specified", CGS_ARTIST_BRNTABLEROW_H_FILE, 453); // X360 line 453

        return maCellData[liCell].miInt;
    }

    // @0x824E4678 -- read the per-cell secondary int word maiCellInt[liCell] (byte 0x400 +
    // liCell*4). NB: the X360 asserts with the GetInteger() message text (shared string).
    inline s32 TableRowDataSet::GetColourValue(s32 liCell) const
    {
        CGS_ASSERT_STREAM_AT(liCell >= 0 && liCell < KI_MAX_CELLS_PER_ROW,
            "TableRowDataSet::GetInteger() invalid index specified", CGS_ARTIST_BRNTABLEROW_H_FILE, 467); // X360 line 467

        return maiCellInt[liCell];
    }

    // @0x824E4728 -- read the per-cell flag byte mabCellFlags[liCell] as the "use colour"
    // flag. NB: the X360 asserts with the GetInteger() message text (shared string).
    inline bool TableRowDataSet::GetUseColour(s32 liCell) const
    {
        // ARTIST 0x824E4790 streams GetInteger's message (line 481) and returns the flag byte
        // as it is stored (lbz, no compare): the array holds bools.
        CGS_ASSERT_STREAM_AT(liCell >= 0 && liCell < KI_MAX_CELLS_PER_ROW,
            "TableRowDataSet::GetInteger() invalid index specified", CGS_ARTIST_BRNTABLEROW_H_FILE, 481);

        return mabCellFlags[liCell];
    }

    // @0x82483340 -- format text into the cell's value buffer (&maCellData[liCell]).
    inline void TableRowDataSet::SetText(s32 liCell, const char* lpacText)
    {
        CGS_ASSERT_STREAM_AT(liCell >= 0 && liCell < KI_MAX_CELLS_PER_ROW,
            "TableRowDataSet::SetText() invalid index specified", CGS_ARTIST_BRNTABLEROW_H_FILE, 496);
        CGS_ASSERT_STREAM_AT(lpacText != NULL,
            "TableRowDataSet::SetValue() invalid text specified", CGS_ARTIST_BRNTABLEROW_H_FILE, 497);
        CGS_ASSERT_STREAM_AT(std::strlen(lpacText) < KU_MAX_NAME_LENGTH,
            "TableRowDataSet::SetText() Text too long", CGS_ARTIST_BRNTABLEROW_H_FILE, 498);

        CgsCore::SPrintf(maCellData[liCell].macText, KU_MAX_NAME_LENGTH, "%s", lpacText);
    }

    // @0x824835A0 -- store a colour value into the per-cell secondary int word maiCellInt[liCell]
    // (byte 0x400 + liCell*4).
    inline void TableRowDataSet::SetColourValue(s32 liCell, s32 liValue)
    {
        CGS_ASSERT_STREAM_AT(liCell >= 0 && liCell < KI_MAX_CELLS_PER_ROW,
            "TableRowDataSet::SetColourValue() invalid index specified", CGS_ARTIST_BRNTABLEROW_H_FILE, 528); // X360 line 528

        maiCellInt[liCell] = liValue;
    }

    // @0x82483658 -- store the "use colour" flag byte mabCellFlags[liCell] (0x440 + liCell).
    inline void TableRowDataSet::SetUseColour(s32 liCell, bool lbUseColour)
    {
        CGS_ASSERT_STREAM_AT(liCell >= 0 && liCell < KI_MAX_CELLS_PER_ROW,
            "TableRowDataSet::SetUseColour() invalid index specified", CGS_ARTIST_BRNTABLEROW_H_FILE, 542);

        mabCellFlags[liCell] = lbUseColour;   // X360 stb value, 0x440(this + index)
    }
}
