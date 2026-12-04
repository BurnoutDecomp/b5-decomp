#pragma once

// Attrib::Gen::crashbinlist — generated AttribSys class (the crash-material bin-list
// attribute schema; drives BrnSound::Logic::Collision::CollisionStateManager's crash-sound
// bin table). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::crashbinlist::crashbinlist @ 0x82697060
//
// class-sourced (no LegacySrc partial source / DWARF for this TU) — same generated-ctor
// pattern as surfacelist/debrisparams/propscrashbinlist. The X360 build inlines the
// generated accessor / `using` API away, so the constructor is the only crashbinlist
// function in the ledger (minimal X360-faithful recon). Derives from Attrib::Instance.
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
        static const u64 KU_CLASS_KEY = 0xF86D8C0755C79CC2ull;
        explicit crashbinlist(Collection* lpCollection = 0, void* lpOwner = 0);

        // DWARF `void ChangeWithDefault(Attribute::Key)`.
        void ChangeWithDefault(u64 luCollectionKey)
        {
            Change(FindCollectionWithDefault(KU_CLASS_KEY, luCollectionKey));
        }

        s32 mNumCrashBins() const    // DWARF crashbinlist.h: the Int32 member
        {
            return *reinterpret_cast<const s32*>(
                static_cast<const u8*>(mpAttributeData) + 0x4D0u);
        }

        const void* GetCrashBinRefData(u32 luIndex) const
        {
            const u8* lpData = static_cast<const u8*>(mpAttributeData);
            if (luIndex < reinterpret_cast<const Private*>(lpData)->GetLength())
                return lpData + 8u + luIndex * 24u;
            else
                return DefaultDataArea(0x18u);
        }

        u64 GetCrashBinCollectionKey(u32 luIndex) const
        {
            return *reinterpret_cast<const u64*>(
                static_cast<const u8*>(GetCrashBinRefData(luIndex)) + 8u);
        }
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
