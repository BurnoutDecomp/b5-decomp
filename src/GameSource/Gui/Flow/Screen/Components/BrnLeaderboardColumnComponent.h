#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h"   // CgsGui::GuiComponent (base)

// BrnGui::LeaderboardColumnComponent - one column of the leaderboard table: it drives
// the column's apt view states (title, highlight/you rows, optional half-width flag,
// then up to eight per-cell texts in order). DWARF home
// BrnLeaderboardColumnComponent.h:43. This TU bodies Construct/Init/SetCell/FinaliseColumn.
// FinaliseColumn (DWARF cpp:130) has no ARTIST copy: it is expanded at its callers.
namespace BrnGui
{
    struct LeaderboardTableComponent;   // owns the columns by value and drives their cell cursor

    struct LeaderboardColumnComponent : public CgsGui::GuiComponent
    {
        // DWARF BrnLeaderboardColumnComponent.h:72.
        static const s8 KI_MAX_CELLS = 8;

        // @0x824194C8 (this TU, DWARF cpp:54) -- base Construct + reset the cell cursor.
        virtual void Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                               const char* lpacParentName);

        // @0x82419500 (this TU, DWARF cpp:75) -- push the column header view states.
        void Init(const char* lpcTitle, s8 liHighlight, s8 liYourIndex, s32 liHalfWidth);

        // @0x824195E8 (this TU, DWARF cpp:111) -- push the next cell's text (bounded by
        // KI_MAX_CELLS) and advance the cursor.
        void SetCell(const char* lpcCellText);

        // DWARF cpp:130 -- push the "apt_CellsUsed" count; ARTIST expands it at every caller.
        void FinaliseColumn();

    private:
        // The per-cell apt view-state names ("apt_Cell_<n>"); all eight
        // entries of the .data pointer table read back from the image.
        static const char* KAPC_CELL_STRINGS[KI_MAX_CELLS];

        s8 miCellCount;   // DWARF h:76 (X360 +0x8C, right after the GuiComponent base)
    };
}
