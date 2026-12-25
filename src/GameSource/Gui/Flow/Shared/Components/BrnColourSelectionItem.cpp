// ===================================================================================
// BrnGui::ColourSelectionItem  -- implementation
//   class:BrnGui::ColourSelectionItem
//
//   ColourSelectionItem() @ 0x824F2130 -- installs the class vtable at this+0 and returns.
//   GetGradient()         @ 0x824E5500 -- copies both stored colour pointers out.
// Reconstructed store-for-store from the X360 asm.
// ===================================================================================
#include "GameSource/Gui/Flow/Shared/Components/BrnColourSelectionItem.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#define CGS_ARTIST_FILE_BRNCOLOURSELECTIONITEM_H "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnColourSelectionItem.h"

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnColourSelectionItem.h".

namespace BrnGui
{
    // @ 0x824F2130
    // The X360 ctor installs this class's vtable (off_8207184C) at this+0 and returns; it stores
    // nothing else (the colour pointers / mbIsGradient are left for SetColour / SetGradient to
    // fill in). Because ColourSelectionItem is polymorphic (it overrides Selectable::Select), the
    // compiler emits the vtable store implicitly, so the C++ body is empty.
    // ColourSelectionItem::ColourSelectionItem is implicit: DWARF BrnColourSelectionItem.h:43 lists no declaration line.


    // ---- Select -- an EMPTY override, verified, not assumed -------------------------
    // This class's vtable (off_8207184C) reads
    //   +0x00 Selectable::SetActive        +0x04 Selectable::SetHighlightable
    //   +0x08 Selectable::SetSelectable    +0x0C Selectable::SetHighlighted
    //   +0x10 0x8284CB38                   +0x14 Selectable::Update
    // Slot 4 (+0x10) is Select, and 0x8284CB38 is the image-wide ICF fold of a bare `blr`
    // (193 xrefs -- NOT _purecall): every other slot resolves to the real base body, so the
    // item genuinely overrides Select with an empty one. Declaring it pure would make the
    // class abstract (it is embedded 100-per-picker BY VALUE) and routing it to the base
    // default would run the base's selection behaviour, which the console suppresses here.
    void ColourSelectionItem::Select()
    {
    }
}

#undef CGS_ARTIST_FILE_BRNCOLOURSELECTIONITEM_H
