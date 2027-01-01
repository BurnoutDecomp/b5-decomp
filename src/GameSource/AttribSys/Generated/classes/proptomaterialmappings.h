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

        // DWARF proptomaterialmappings.h:99..:104, the class's layout. Offsets: ARTIST CollisionStateManager::
        // BuildPropToMaterialTable (the count at +0x1008, 0x826BF10C / 0x826BF120 the second array's header and bytes).
        struct _LayoutStruct
        {
            Private _Array_CgsIds;             // +0x0000
            s64     CgsIds[512];               // +0x0008
            s32     MappingCount;              // +0x1008
            Private _Array_MaterialIndices;    // +0x100C
            u8      MaterialIndices[512];      // +0x1014
        };
        CGS_STATIC_ASSERT((sizeof(_LayoutStruct) == 0x1218), "proptomaterialmappings layout 0x1218 bytes");

        // DWARF :75, :83, :90. Past the end the arrays read the shared default data area (0x826BF038 / 0x826BF128).
        const s64& CgsIds(u32 luIndex) const
        {
            const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
            if (luIndex < lp->_Array_CgsIds.GetLength())
                return lp->CgsIds[luIndex];
            else
                return *static_cast<const s64*>(DefaultDataArea(sizeof(s64)));
        }
        const s32& MappingCount() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MappingCount; }
        const u8& MaterialIndices(u32 luIndex) const
        {
            const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
            if (luIndex < lp->_Array_MaterialIndices.GetLength())
                return lp->MaterialIndices[luIndex];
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
