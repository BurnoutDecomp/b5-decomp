#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiHudMessageList.h"

// CgsGui::GuiHudMessageListResource, from BURNOUT_X360_ARTIST.XEX 0x82846580 and DWARF
// CgsGuiHudMessageList.cpp:37 (FixUp) / :5x (FixDown). The same load-time relocation as
// GuiHudMessageResource::FixUp, with the table pointer at +8 and the entry count at +4.

namespace CgsGui
{
    // DWARF CgsGuiHudMessageList.cpp:37 `void FixUp(uint32_t luBase)`, local liFileIter (:41); ARTIST 0x82846580
    // reads miMessageCount at each loop test (0x828465BC: lwz r9,4(r3)), so the count is no hoisted local.
    void GuiHudMessageListResource::FixUp(uint32_t luBase)
    {
        // Cast evidence: the stored words are serialised file offsets, not pointers yet (ARTIST 0x8284658C
        // `add r10,r4,r10`, 0x828465B4 `add r8,r8,r4`), so the rebase is integer arithmetic on the raw value.
        mppcResources = reinterpret_cast<char**>(reinterpret_cast<uintptr_t>(mppcResources) + luBase);

        for (int32_t liFileIter = 0; liFileIter < miMessageCount; ++liFileIter)
        {
            // Same evidence: the entry is a serialised offset until this add (0x828465B4).
            mppcResources[liFileIter] = reinterpret_cast<char*>(reinterpret_cast<uintptr_t>(mppcResources[liFileIter]) + luBase);
        }
    }

    // DWARF CgsGuiHudMessageList.cpp (:57 liFileIter): the save-time inverse of FixUp. ARTIST has no standalone copy:
    // HudMessageListResourceType::FixDown 0x82846648 expands it (the entries first, read through the still-rebased
    // table, then the table pointer). The endian flag has no work on the big-endian target.
    void GuiHudMessageListResource::FixDown(uint32_t luBase, bool lbEndianSwap)
    {
        (void)lbEndianSwap;

        // Cast evidence: the entries are subtracted as raw words (ARTIST 0x82846674 `subf r7,r8,r7`), as FixUp's add.
        for (int32_t liFileIter = 0; liFileIter < miMessageCount; ++liFileIter)
        {
            mppcResources[liFileIter] = reinterpret_cast<char*>(reinterpret_cast<uintptr_t>(mppcResources[liFileIter]) - luBase);
        }

        // Cast evidence: the table pointer goes back to the serialised offset (ARTIST 0x8284668C `subf r11,r8,r11`).
        mppcResources = reinterpret_cast<char**>(reinterpret_cast<uintptr_t>(mppcResources) - luBase);
    }
}
