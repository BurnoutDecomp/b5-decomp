#pragma once

// Attrib::Gen::crashbinlist — generated AttribSys class (the crash-material bin-list
// attribute schema; drives BrnSound::Logic::Collision::CollisionStateManager's crash-sound
// bin table). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::crashbinlist::crashbinlist @ 0x82697060
//
// class-sourced (no DWARF for this TU) — same generated-ctor pattern as
// surfacelist/debrisparams/propscrashbinlist. The X360 build inlines the generated accessor /
// `using` API away, so the constructor is the only crashbinlist function in the ledger (minimal
// X360-faithful recon). Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"
#include "GameSource/AttribSys/Generated/attrib_private.h"

namespace Attrib
{
namespace Gen
{
    class crashbinlist : private Instance
    {
    public:
        // DWARF crashbinlist.h:99..:104, the class's layout: 0x4D8 bytes, as the constructor's default data area.
        struct _LayoutStruct
        {
            Private     _Array_CrashBins;         // +0x000
            RefSpec     CrashBins[40];            // +0x008
            Private     _Array_mMaterialNames;    // +0x3C8
            const char* mMaterialNames[64];       // +0x3D0
            s32         mNumCrashBins;            // +0x4D0
        };
        CGS_STATIC_ASSERT((sizeof(_LayoutStruct) == 0x4D8), "crashbinlist layout 0x4D8 bytes");

        static const u64 KU_CLASS_KEY = 0xF86D8C0755C79CC2ull;
        explicit crashbinlist(Collection* lpCollection = 0, void* lpOwner = 0);

        // DWARF crashbinlist.h:32: hides Instance::Change.
        void Change(const Collection* lpCollection) { Instance::Change(lpCollection); }

        // DWARF `void ChangeWithDefault(Attribute::Key)`.
        void ChangeWithDefault(u64 luCollectionKey)
        {
            Change(FindCollectionWithDefault(KU_CLASS_KEY, luCollectionKey));
        }

        // DWARF :75. Past the end it reads the shared default data area.
        const RefSpec& CrashBins(u32 luIndex) const
        {
            const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
            if (luIndex < lp->_Array_CrashBins.GetLength())
                return lp->CrashBins[luIndex];
            else
                return *static_cast<const RefSpec*>(DefaultDataArea(sizeof(RefSpec)));
        }
        // DWARF :91, the Int32 member.
        const s32& mNumCrashBins() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mNumCrashBins; }
    };

    // Chain the Instance ctor, assert the collection's class is ClassName::crashbinlist,
    // then give the instance a default data area (0x4D8 bytes) if it has none.
    inline crashbinlist::crashbinlist(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {

        if (GetClass() != KU_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x4D8u);
    }
}
}
