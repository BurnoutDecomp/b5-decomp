#pragma once

// Attrib::Gen::surfacelist — generated AttribSys class (the "surface list" attribute
// schema). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::surfacelist::surfacelist       @ 0x825C2DF8  (ctor)
//   Attrib::Gen::surfacelist::Num_Surfaces      @ 0x82278C40
//   Attrib::Gen::surfacelist::ChangeWithDefault @ 0x8227EFC8
//
// The X360 build inlines the generated accessor / `using Instance::…` API away, so only
// the ledger-attested out-of-line functions are modelled here (ctor + the two accessors).
// Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribute.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"   // Attrib::FindCollectionWithDefault (canonical)

namespace Attrib
{
namespace Gen
{
    class surfacelist : private Instance
    {
    public:
        // The FULL 64-bit class key. CheckForResetOnTrackConditions @0x822CE9E0 builds it in
        // one register before calling Attrib::FindCollectionWithDefault:
        //     0x822CE9FC  lis    r11, -0x7A4B
        //     0x822CEA00  ori    r3, r11, 0xC4F4      ; low  word 0x85B5C4F4
        //     0x822CEA04  lis    r11, 0x42C2
        //     0x822CEA08  ori    r11, r11, 0x5F49     ; high word 0x42C25F49
        //     0x822CEA0C  insrdi r3, r11, 32, 0
        static const u64 KU_SURFACELIST_CLASS_KEY = 0x42C25F4985B5C4F4ull;

        // ⭐ RE-EXPORTS, not new API. This class derives PRIVATELY from Instance, but the
        // console reaches both of these on a `surfacelist` member directly -- Check-
        // ForResetOnTrackConditions calls Attrib::Instance::Change and
        // Attrib::Instance::GetAttributePointer on `module + 99120`, which the DWARF
        // (BrnRaceCarEntityModule.h:365) names `surfacelist mSurfaceList`. So the generated
        // original re-exported them, exactly as GetCollection is re-exported below.
        using Instance::Change;
        using Instance::GetAttributePointer;

        explicit surfacelist(Collection* lpCollection = 0, void* lpOwner = 0);

        // The number of surfaces in this instance's "Surfaces" array attribute. REAL X360
        // function @0x82278C40.
        unsigned int Num_Surfaces() const;

        // Resolve the surfacelist collection (with default) for this class key and swap
        // this instance onto it, returning the previous collection. REAL X360 function
        // @0x8227EFC8.
        void ChangeWithDefault(u64 luCollectionKey = 0);

        // GetCollection above returns the bound collection's KEY, and key == 0 is not a reliable
        // "no collection" test -- a real bind can carry any key. IsValid (mpCollection != 0) is
        // the predicate ReadSurfaceProperties' boot guard wants. Re-exported like the two above
        // because the derivation is private; no new API.
        using Instance::IsValid;

        // The generated "Surfaces" indexed-array accessor (DWARF Attrib::Gen::surfacelist
        // ::Surfaces): return the attribute pointer for element luIndex of the Surfaces
        // array. Inlined at its call sites in the X360 build (e.g. WheelStateMachine::
        // Update 0x82293EB8: GetAttributePointer(0x0ADCE56E_F3DA7F1F, surfaceId)); the
        // key is the 64-bit "Surfaces" attribute key.
        // DWARF surfacelist.h:82. An index past the end gives the shared zero block, 0x18 bytes, a RefSpec (ARTIST
        // RaceCarEntityModule::UpdateRaceCarContacts 0x822F5AD4..0x822F5B04).
        const RefSpec& Surfaces(unsigned int luIndex) const
        {
            static const u64 KU_SURFACES_ATTRIBUTE_KEY = 0x0ADCE56EF3DA7F1Full;
            const RefSpec* resultptr = static_cast<const RefSpec*>(GetAttributePointer(KU_SURFACES_ATTRIBUTE_KEY, luIndex));
            return *(resultptr ? resultptr : static_cast<const RefSpec*>(DefaultDataArea(sizeof(RefSpec))));
        }
    };

    // Chain the Instance ctor, assert the collection's class is ClassName::surfacelist,
    // then give the instance a default data area if construction left it without one.
    inline surfacelist::surfacelist(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        if (GetClass() != KU_SURFACELIST_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_SURFACELIST_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x18u);
    }

    // ARTIST 0x82278C40 resolves the full key before reading the array length.
    inline unsigned int surfacelist::Num_Surfaces() const
    {
        // ⚠️ WIDENED 2026-07-31. This used to pass the low word alone (`int` -203784417
        // == 0xF3DA7F1F) with a comment saying "the high half is dead". It is not: the
        // attribute table hashes the whole doubleword, so the truncated key MISSES. The
        // full key is the same 0x0ADCE56E_F3DA7F1F the indexed Surfaces() accessor above
        // already uses.
        static const u64 KU_SURFACES_KEY = 0x0ADCE56EF3DA7F1Full;

        return Get(KU_SURFACES_KEY).GetLength();
    }

    // X360 @0x8227EFC8: CollectionWithDefault = FindCollectionWithDefault(key); then
    // this->Change(CollectionWithDefault). Change() is public on Attrib::Instance, reachable
    // from surfacelist's members under `private Instance`.
    //
    // ⚠️ THE KEY IS 64-BIT (corrected 2026-08-17). The X360 assembles both halves --
    // `ori r3, r11, 0xC4F4` then `insrdi r3, r11, 32, 0` with r11 = 0x42C25F49 -- so r3
    // holds 0x42C25F49_85B5C4F4 entering the call. The old note here said the callee "reads
    // only the low word" and passed the truncated int; that is the same truncation
    // attrib_findcollection.h records fixing for FindCollection, where it had been silently
    // mis-resolving every lookup.
    static const u64 KU_SURFACELIST_CLASS_KEY = 0x42C25F4985B5C4F4ull;   // @0x8227EFD8-EC

    inline void surfacelist::ChangeWithDefault(u64 luCollectionKey)
    {
        Collection* lpCollectionWithDefault =
            FindCollectionWithDefault(KU_SURFACELIST_CLASS_KEY, luCollectionKey);
        Change(lpCollectionWithDefault);
    }
}
}
