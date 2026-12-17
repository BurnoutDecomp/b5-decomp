// ============================================================================
// SDKs/Packages/ICE/ICEWidget/ICEWidgetMenuItem.cpp
//
// ICE::ICEWidgetMenuItem::Prepare -- the dev-only ICE camera-take editor menu
// widget's setup. It fixes the number of active entries (clamped into [0,4]) and
// seeds each active entry's text buffer with a default label, then leaves the
// widget ready for ICEWidgetMenu to populate the real entry strings.
//
// RECONSTRUCTION:
//   * CLAMP -- the requested count is clamped to [0,4]: a negative request yields
//     0 active entries, a request above 4 (the buffer capacity) is capped at 4.
//     The clamped value is stored as miItemCount (+0xA0).
//   * SEED  -- for each of the first miItemCount entries, the default label is
//     copied into that entry's text buffer (macItemText[i]); the write cursor
//     advances one 40-byte entry per iteration. The loop re-reads miItemCount as
//     its bound (it was just stored).
//   * StringCopy returns its destination pointer (strcpy semantics); that leftover
//     return is an incidental artifact of the wrapper, not a logical result, so
//     Prepare returns void (a lifecycle setter).
//
// The default label is the single-space string at ARTIST 0x8207ACCC (read from the image;
// KPC_ICE_MENU_DEFAULT_ITEM_TEXT), seeded into each active entry. The clamp is ICEMath::Clamp.
// FLAG: Prepare's void return type is DERIVED -- a leftover pointer arises only
//       because the string-copy wrapper returns its destination; no caller is
//       known to consume it.
// ============================================================================

#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetMenuItem.hpp"
#include "SDKs/Packages/ICE/ICEMath.hpp"   // ICEMath::Clamp (Prepare's count clamp)
#include "rw/core/stdc/stdc.h"   // rw::core::stdc::StringCopy (strcpy wrapper)

namespace ICE
{
    // The default entry label seeded into each active menu entry.
    static const char* const KPC_ICE_MENU_DEFAULT_ITEM_TEXT = " ";   // ARTIST 0x8207ACCC: one space (20 00), loaded at 0x82530F38

    // ------------------------------------------------------------------------
    // ICEWidgetMenuItem::Prepare
    // ------------------------------------------------------------------------
    void ICEWidgetMenuItem::Prepare(s32 liItemCount)
    {
        // Clamp the requested count into the buffer capacity [0,4].
        miItemCount = ICEMath::Clamp(liItemCount, 0, KI_ICE_MENU_MAX_ITEMS);

        // Seed each active entry's text buffer with the default label.
        for (s32 liIndex = 0; liIndex < miItemCount; ++liIndex)
        {
            rw::core::stdc::StringCopy(macItemText[liIndex], KPC_ICE_MENU_DEFAULT_ITEM_TEXT);
        }
    }
}
