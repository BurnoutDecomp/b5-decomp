#pragma once

// Attrib::Gen::junkyardlocators -- generated AttribSys class (the junkyard "locators"
// attribute schema: the placement markers a junkyard scene's wrecked cars/props spawn
// at). The generated accessor / `using Instance::...` API is inlined away at the call
// sites, so the constructor is the only junkyardlocators function the X360 ledger
// attests -- a minimal, X360-faithful recon. Its ctor body has NO AssertOnClassCheck
// call: it resolves its own collection via FindCollection (like the adjacent sibling
// sparkeffect / shotgroup, NOT like debrisparams/iceanim/surfacelist which take a
// Collection* and assert). Derives from Attrib::Instance.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::junkyardlocators::junkyardlocators @ 0x8227F018
//
//   * the ctor resolves the junkyardlocators class collection via
//     FindCollection(-828779101) and chains Instance(Collection, lpOwner) over it, then
//     gives the instance a default data area (4 bytes) if construction left it without one.
//   * FLAG: the X360 ctor stages the class key as the low 32 bits of a 64-bit immediate
//     (0x6BE263B8_CE99D5A3) via lis/ori + insrdi; FindCollection reads only the low 32
//     bits (0xCE99D5A3). The high word (0x6BE263B8) is a dead/incidental upper half of
//     the 64-bit constant-load idiom, not a second argument -- same staged-but-dead key
//     pattern noted for sparkeffect (0xCAF7F032_BCD68E9C) and surfacelist
//     (0x0ADCE56E_F3DA7F1F).
#include "types.hpp"                                                          // u32
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"   // Attrib::FindCollection (canonical)

namespace Attrib
{
namespace Gen
{
    class junkyardlocators : private Instance
    {
    public:
        // The junkyardlocators class key the ctor resolves its collection against. The
        // X360 ctor builds this as the low 32 bits of a 64-bit immediate
        // (0x6BE263B8_CE99D5A3); Hex-Rays collapses the call to the single int
        // FindCollection(-828779101) -- the high half is a dead/incidental upper word of
        // the 64-bit immediate load, not a second argument.
        static const int KI_JUNKYARDLOCATORS_CLASS = -828779101; // 0xCE99D5A3

        // The FULL 64-bit class key Attrib::FindCollection resolves against -- the
        // doubleword the X360 ctor stages in r3 with lis/ori + insrdi. KI_KI_JUNKYARDLOCATORS_CLASS
        // above is only its LOW word (which is what Hex-Rays surfaces, and what this
        // header used to pass to the old one-key FindCollection(int)); the class
        // registry is keyed by the whole doubleword, so the low word alone MISSES.
        static const u64 KU_JUNKYARDLOCATORS_CLASS_KEY = 0x6BE263B8CE99D5A3ULL;

        // Construct over the junkyardlocators collection, optionally owned by lpOwner.
        // ARTIST 0x827DCB10, called for EffectsModule's member (0x827E3758, both arguments 0).
        explicit junkyardlocators(Collection* lpCollection = 0, void* lpOwner = 0);
        // The X360 ctor's r4 IS the collection key (FindCollection(class, key));
        // EffectsModule::Prepare @0x8229E690 hands it StringToKey("601979"). Additive.
        junkyardlocators(u64 luCollectionKey, void* lpOwner);

        // DWARF junkyardlocators.h:75. The layout is one text pointer (ARTIST 0x82291B90 / 0x82291BA0).
        const char* const& LocatorData() const { return *static_cast<const char* const*>(GetLayoutPointer()); }
    };

    inline junkyardlocators::junkyardlocators(u64 luCollectionKey, void* lpOwner)
        : Instance(FindCollection(KU_JUNKYARDLOCATORS_CLASS_KEY, luCollectionKey), lpOwner)
    {
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(4u);
    }

    // The Instance chain, the class check and the default data area (4 bytes), as debrisparams.
    inline junkyardlocators::junkyardlocators(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        if (GetClass() != KU_JUNKYARDLOCATORS_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_JUNKYARDLOCATORS_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(4u);
    }
}
}
