#pragma once

// Attrib::Gen::languagestreamconfiguration — generated AttribSys class (language stream
// configuration schema). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::languagestreamconfiguration::languagestreamconfiguration @ 0x8269C910
//   Attrib::Gen::languagestreamconfiguration::ContentSpecs                @ 0x82686D80
//
// class-sourced (the AttribSys runtime shapes are DWARF-attested in attribsys.h) — same
// generated-ctor pattern as debrisparams/surfacelist. The X360 build inlines the generated accessor
// / `using` API away, so the constructor and the ContentSpecs array-data accessor are the only
// languagestreamconfiguration functions in this ledger slice (minimal X360-faithful recon). Derives
// from Attrib::Instance.
//
// ARTIST 0x8269C93C constructs the full class key 0xE0E111DBD50CC1F0.
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"   // Attrib::FindCollection
#include "types.hpp"                                                          // u8 / u32
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_private.h"   // Attrib::Private (canonical)

namespace Attrib
{
namespace Gen
{
    class languagestreamconfiguration : private Instance
    {
    public:
        explicit languagestreamconfiguration(Collection* lpCollection = 0, void* lpOwner = 0);
        explicit languagestreamconfiguration(const RefSpec& lrRefSpec, void* lpOwner = 0);
        // DWARF languagestreamconfiguration.h:22: the collection by its key.
        explicit languagestreamconfiguration(u64 luKey, void* lpOwner = 0);

        // DWARF languagestreamconfiguration.h:84: the class's layout, the array's Private header before its elements.
        struct _LayoutStruct
        {
            Private _Array_ContentSpecs;
            u32     ContentSpecs[6];
        };

        bool IsValid() const { return Instance::IsValid(); }
        // DWARF languagestreamconfiguration.h:35: re-point the instance at the RefSpec's collection, or the class default (ARTIST
        // calls Attrib::Instance::ChangeWithDefault 0x8280D258 from MusicEffect::GetStreamFromVideoName 0x826BBA24).
        void ChangeWithDefault(const RefSpec& lrRefSpec) { Instance::ChangeWithDefault(lrRefSpec); }
        // DWARF languagestreamconfiguration.h:120 / :118 (local lp). ARTIST keeps ContentSpecs out of line at 0x82686D80:
        // the element after the 8-byte Private header, or the shared default area when luIndex is out of range.
        unsigned int Num_ContentSpecs() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->_Array_ContentSpecs.GetLength(); }
        const u32& ContentSpecs(u32 luIndex) const
        {
            const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
            return luIndex < lp->_Array_ContentSpecs.GetLength() ? lp->ContentSpecs[luIndex]
                                                                 : *static_cast<const u32*>(DefaultDataArea(sizeof(u32)));
        }
    };

    // Chain the Instance ctor, assert the collection's class is
    // ClassName::languagestreamconfiguration, then give the instance a default data area
    // (0x20 bytes) if construction left it without one.
    // The RefSpec form of the constructor does the same class check and default data area as the Collection form (ARTIST keeps both out of
    // line; the RefSpec one is an unnamed export that begins with the RefSpec Instance constructor, 0x8280A248).
    inline languagestreamconfiguration::languagestreamconfiguration(const RefSpec& lrRefSpec, void* lpOwner)
        : Instance(lrRefSpec, lpOwner)
    {
        static const u64 KU_CLASS = 0xE0E111DBD50CC1F0ULL;
        if (GetClass() != KU_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x20u);
    }

    // Key constructor, ARTIST 0x8269CA60: FindCollection(class, luKey) feeds the Instance ctor (no class assert: the class
    // is the one just looked up), then the same default data area.
    inline languagestreamconfiguration::languagestreamconfiguration(u64 luKey, void* lpOwner)
        : Instance(FindCollection(0xE0E111DBD50CC1F0ull, luKey), lpOwner)
    {
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x20u);
    }

    inline languagestreamconfiguration::languagestreamconfiguration(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_LANGUAGESTREAMCONFIGURATION_CLASS = 0xE0E111DBD50CC1F0ULL; // ARTIST 0x8269C93C
        if (GetClass() != KU_LANGUAGESTREAMCONFIGURATION_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_LANGUAGESTREAMCONFIGURATION_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x20u);
    }
}
}
