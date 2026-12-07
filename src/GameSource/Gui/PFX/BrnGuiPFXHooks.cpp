#include "GameSource/Gui/PFX/BrnGuiPFXHooks.h"
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr

// Reconstructed from BURNOUT_X360_ARTIST.XEX.
//   BrnGui::PFXHook::FixDown @ 0x8250AFD8  (called by
//   CgsResource::PFXHookBundleResourceType::FixDown when a hook bundle is
//   serialised back out)
//
// FixDown un-relocates the hook's node table: it walks the mpaNodes[] pointer
// array (each entry is a relocated 32-bit PFXHookNode address) and subtracts the
// base value from each node's mpGroup link and from each table entry, then from
// the mpaNodes table pointer itself -- turning runtime addresses back into
// file-relative offsets. The asm reads miNodeCount (@0x38) / mpaNodes (@0x34),
// subtracts a2 from *(node+4)=mpGroup and from each table slot, then mpaNodes.

namespace BrnGui
{
    // The three pointer types a hook rebases are exactly the RwPtr helper instances DWARF lists for the unit
    // (_compile/BrnGuiUnity.cpp: RwPtrAddBasePtr<PFXHookNode*> :858, <PFXGroup> :1252, <PFXHookNode> :1268 and the
    // RwPtrSubtractBasePtr instances :2244 / :2252 / :2260): the node table, each table entry and each node's
    // group link. The helper takes the load base as a pointer (ptrnative.h:109 / :119), the hook's parameter is
    // the u32 `luBaseValue` (DWARF BrnGuiPFXHooks.cpp:163 / :120), hence the cast at each call. The bundle's own
    // tables (PFXHook** / PFXGroup**) and their entries have no helper instance in the list and stay plain
    // arithmetic in BrnGuiPFXHooksResource.cpp.
    // Measured in BrnGuiUnity.cpp: this spelling makes PFXHookBundleResourceType::FixUp 0x8250B038 exact (it was
    // 95.0 with plain arithmetic: ARTIST's `add r7,r5,r7` swaps sit on the group sites) and keeps both FixDown
    // bodies exact. The helper bodies are unchanged (RwPtrToOffset(ptr) +/- offset, as ptrnative.h gives them).

    // @ 0x8250B038 (inlined into PFXHookBundleResourceType::FixUp through the BrnGuiUnity
    // build; no ARTIST copy): relocate the node table, then each entry, then each node's
    // group link, by the load base. DWARF local liIndex (cpp:176).
    void PFXHook::FixUp(uint32_t luBaseValue)
    {
        mpaNodes = rw::RwPtrAddBasePtr<PFXHookNode*>(mpaNodes, reinterpret_cast<const void*>(luBaseValue));
        for (int32_t liIndex = 0; liIndex < miNodeCount; ++liIndex)
        {
            mpaNodes[liIndex] = rw::RwPtrAddBasePtr<PFXHookNode>(mpaNodes[liIndex], reinterpret_cast<const void*>(luBaseValue));
            mpaNodes[liIndex]->mpGroup =
                rw::RwPtrAddBasePtr<PFXGroup>(mpaNodes[liIndex]->mpGroup, reinterpret_cast<const void*>(luBaseValue));
        }
    }

    // @ 0x8250AFD8: the reverse, the group link before its node and the table last.
    // DWARF local liIndex (cpp:122).
    void PFXHook::FixDown(uint32_t luBaseValue)
    {
        for (int32_t liIndex = 0; liIndex < miNodeCount; ++liIndex)
        {
            mpaNodes[liIndex]->mpGroup =
                rw::RwPtrSubtractBasePtr<PFXGroup>(mpaNodes[liIndex]->mpGroup, reinterpret_cast<const void*>(luBaseValue));
            mpaNodes[liIndex] = rw::RwPtrSubtractBasePtr<PFXHookNode>(mpaNodes[liIndex], reinterpret_cast<const void*>(luBaseValue));
        }
        mpaNodes = rw::RwPtrSubtractBasePtr<PFXHookNode*>(mpaNodes, reinterpret_cast<const void*>(luBaseValue));
    }
}
