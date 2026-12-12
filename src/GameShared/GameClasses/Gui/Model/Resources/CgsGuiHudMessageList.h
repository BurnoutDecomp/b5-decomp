#pragma once

#include "types.hpp"

namespace CgsGui
{
    // DWARF CgsGuiHudMessageList.h:42. The loaded HUD-message-list resource: a size word, the message count and the
    // table of message-name pointers, which the file stores as offsets until FixUp rebases them.
    struct GuiHudMessageListResource
    {
        s32     miResourceSize;     // +0x0 (DWARF h:45)
        s32     miMessageCount;     // +0x4 (DWARF h:46)
        char**  mppcResources;      // +0x8 (DWARF h:47)

        // DWARF h:51 (body CgsGuiHudMessageList.cpp:37): the load-time relocation HudMessageListResourceType::FixUp
        // (ARTIST 0x82846638) tail-calls (ARTIST 0x82846580).
        void FixUp(uint32_t luBase);

        // DWARF h:55: the save-time inverse. ARTIST has no standalone copy: HudMessageListResourceType::FixDown
        // 0x82846648 expands it.
        void FixDown(uint32_t luBase, bool lbEndianSwap);
    };
}
