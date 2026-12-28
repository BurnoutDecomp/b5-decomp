#pragma once

// Attrib::Gen::proptomaterialmappings — generated AttribSys class (the "prop to
// material mappings" attribute schema). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::proptomaterialmappings::proptomaterialmappings @ 0x82697358
//
// class-sourced (no DWARF for this TU) — same generated-ctor pattern as
// propscrashbinlist/surfacelist, and called from the same TU
// (BrnSound::Logic::Collision::CollisionStateManager). The X360 build inlines the generated
// accessor / `using Instance::…` API away, so the constructor is the only proptomaterialmappings
// function in the ledger (minimal X360-faithful recon). Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"
#include "GameSource/AttribSys/Generated/attrib_private.h"

namespace Attrib
{
namespace Gen
{
    class proptomaterialmappings : private Instance
    {
    public:
        static const u64 KU_CLASS_KEY = 0x4916214D378020A6ull;
        explicit proptomaterialmappings(Collection* lpCollection = 0, void* lpOwner = 0);

        // DWARF proptomaterialmappings.h:32: hides Instance::Change.
        void Change(const Collection* lpCollection) { Instance::Change(lpCollection); }

        // DWARF `void ChangeWithDefault(Attribute::Key)`.
        void ChangeWithDefault(u64 luCollectionKey)
        {
            Change(FindCollectionWithDefault(KU_CLASS_KEY, luCollectionKey));
        }

        const u32& MappingCount() const
        {
            return *reinterpret_cast<const u32*>(static_cast<const u8*>(mpAttributeData) + 0x1008u);
        }

        // Past the end both accessors read the shared default data area (ARTIST CollisionStateManager::
        // BuildPropToMaterialTable 0x826BF038 / 0x826BF128). The index array's header is at +0x100C, its bytes at +0x1014
        // (0x826BF10C, 0x826BF120).
        const u64& CgsIds(u32 luIndex) const
        {
            const u8* lpData = static_cast<const u8*>(mpAttributeData);
            if (luIndex < reinterpret_cast<const Private*>(lpData)->GetLength())
                return reinterpret_cast<const u64*>(lpData + 8u)[luIndex];
            else
                return *static_cast<const u64*>(DefaultDataArea(sizeof(u64)));
        }

        const u8& MaterialIndices(u32 luIndex) const
        {
            const u8* lpData = static_cast<const u8*>(mpAttributeData);
            if (luIndex < reinterpret_cast<const Private*>(lpData + 0x100Cu)->GetLength())
                return lpData[0x1014u + luIndex];
            else
                return *static_cast<const u8*>(DefaultDataArea(sizeof(u8)));
        }
    };

    // Chain the Instance ctor, assert the collection's class is ClassName::proptomaterialmappings,
    // then give the instance a default data area (0x1218 bytes) if construction left it without one.
    inline proptomaterialmappings::proptomaterialmappings(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {

        if (GetClass() != KU_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x1218u);
    }
}
}
