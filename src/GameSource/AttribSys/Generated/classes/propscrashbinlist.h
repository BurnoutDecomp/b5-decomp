#pragma once

// Attrib::Gen::propscrashbinlist — generated AttribSys class (per-prop crash-sound bin
// list, used by BrnSound::Logic::Collision::CollisionStateManager). Reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::propscrashbinlist::propscrashbinlist @ 0x82697230
//
// class-sourced (no DWARF for this TU) — same generated-ctor pattern as surfacelist/debrisparams.
// The X360 build inlines the generated accessor / `using Instance::…` API away, so the constructor
// is the only propscrashbinlist function in the ledger (minimal X360-faithful recon). Derives from
// Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_private.h"   // Attrib::Private (array-length header)
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"

namespace Attrib
{
namespace Gen
{
    class propscrashbinlist : private Instance
    {
    public:
        // The vault's serialized layout retains 32-bit text pointer slots.
        // DecFIGS propscrashbinlist.h:99..104; ARTIST 0x826887D0..E4 reads
        // names at +0x3D0 with four-byte stride. RefSpec remains 24 bytes.
        struct SerializedLayout
        {
            Private mArrayCrashBins;
            RefSpec mCrashBins[40];
            Private mArrayMaterialNames;
            u32 mMaterialNamePointers[64];
            s32 mNumCrashBins;
        };
        CGS_STATIC_ASSERT((sizeof(SerializedLayout) == 0x4D8), "propscrashbinlist serialized layout");

        const char* mMaterialNames(u32 luIndex) const
        {
            const SerializedLayout& lrData = *static_cast<const SerializedLayout*>(mpAttributeData);
            return reinterpret_cast<const char*>(static_cast<uintptr_t>(lrData.mMaterialNamePointers[luIndex]));
        }

        static const u64 KU_CLASS_KEY = 0x963577B14F10D01Full;
        explicit propscrashbinlist(Collection* lpCollection = 0, void* lpOwner = 0);

        // DWARF propscrashbinlist.h:32: hides Instance::Change.
        void Change(const Collection* lpCollection) { Instance::Change(lpCollection); }

        // DWARF `void ChangeWithDefault(Attribute::Key)`.
        void ChangeWithDefault(u64 luCollectionKey)
        {
            Change(FindCollectionWithDefault(KU_CLASS_KEY, luCollectionKey));
        }

        // GROWN for BrnSound::Logic::Collision::BinLookupCache::Build<propscrashbinlist,
        // propscrashbin> @0x826A8710 (the crash-bin cache builder reads these two inlined
        // accessors off the list). Both are generated Instance accessors the X360 build
        // inlines away at the call site, so neither is its own ledger function; their
        // bodies are the raw data-area loads the Build leaf performs.

        // Live crash-bin count. X360: *(u32*)(mpAttributeData + 0x4D0) -- the scalar
        // count field at the tail of the list's 0x4D8-byte data area. This is the value
        // the Build assert names `lList.mNumCrashBins()`.
        s32 mNumCrashBins() const    // DWARF propscrashbinlist.h: the Int32 member
        {
            return *reinterpret_cast<const s32*>(
                reinterpret_cast<const u8*>(mpAttributeData) + 0x4D0);
        }

        // DWARF `const RefSpec & CrashBins(unsigned int) const` (h:138): past the end it reads the shared default area.
        const RefSpec& CrashBins(u32 luIndex) const
        {
            const u8* lp = static_cast<const u8*>(mpAttributeData);
            if (luIndex < reinterpret_cast<const Private*>(lp)->GetLength())
                return reinterpret_cast<const RefSpec*>(lp + 8u)[luIndex];
            else
                return *static_cast<const RefSpec*>(DefaultDataArea(sizeof(RefSpec)));
        }
    };

    // Chain the Instance ctor, assert the collection's class is ClassName::propscrashbinlist,
    // then give the instance a default data area (0x4D8 bytes) if it has none.
    inline propscrashbinlist::propscrashbinlist(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {

        if (GetClass() != KU_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x4D8u);
    }
}
}
