#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribclassprivate.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h" // HashMapTablePolicy::Free
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabase.h"           // AttribListNode/Base + delete-queue seam
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabaseprivate.h"    // Attrib::DatabasePrivate (named registry members)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribloadandgo.h"          // Attrib::Vault (AddRef / live-class count)
#define CGS_ARTIST_FILE_ATTRIBHASHMAP_H "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\attribsys/runtime/common/attribhashmap.h"

// AttribSys runtime -- Attrib::ClassPrivate bodies, reconstructed from
// BURNOUT_X360_ARTIST.XEX (AttribSys v1.2.1.2):
//   Attrib::ClassPrivate::ClassPrivate  @ 0x8280EC80
//   Attrib::ClassPrivate::Release       @ 0x8280C370
//   Attrib::ClassPrivate::~ClassPrivate @ 0x8280F4D8
//
// 2026-07-27 (attrib-sdk wave): re-homed onto the named-member x64 layout
// (attribclassprivate.h). The earlier raw-byte-offset bodies wrote X360 offsets
// with widened pointer stores, which overlapped on the 64-bit host (mpDefinitions
// @+0x2C vs mpSource @+0x30) -- retired per the x64 semantic-parity rule. The
// layout HashMap / collection table / class registry are now driven through the
// committed real container types (attribhashmap.cpp / vechashmap.cpp).

// ============================================================================
// Attrib::ClassPrivate::ClassPrivate @ 0x8280EC80
// ============================================================================
// Build the private impl of an attribute Class from its serialised load record:
// copy the Class base key, install the self back-pointer, construct the layout
// HashMap from the load's {count, key-shift} (dynamic), zero + optionally
// reserve the collection table, seed the definition/layout metadata, take a
// layout-table reference and the source Vault's live-class reference, push every
// laid-out searchable definition into the layout HashMap, and finally register
// the Class with the process database's class table.
Attrib::ClassPrivate::ClassPrivate(const ClassLoadData& lrLoad, Vault* lpSource)
    : Class(lrLoad.mClass, this)
    , mLayoutTable(lrLoad.mLayoutCount, lrLoad.mLayoutKeyShift, true)
    , mCollections(lrLoad.mCollectionReserve)
{
    mLayoutSize = static_cast<u16>(lrLoad.mLayoutSize);
    mNumDefinitions = static_cast<u16>(lrLoad.mNumDefinitions);
    mDefinitions = lrLoad.GetDefinitions();
    mSource = lpSource;

    // Layout-table shared refcount (overflow guard + AddRef), then the source
    // Vault's live-class count (X360 ++vault->mRefCount @+16).
    mLayoutTable.AddRef();
    mSource->AddRef(0);   // the source Vault gains one live-class reference

    // Push every laid-out (flag bit1), searchable (not bit3) definition into the
    // layout HashMap. The X360 re-reads the self back-pointer each iteration.
    // DWARF attribprivate.h:313 `d`, :315 `def`, :319 `flags`. ARTIST re-reads the self back-pointer for the loop
    // test (0x8280EDCC) and again at the top of each iteration (0x8280ED60), so `GetPrivates()` stays a call at
    // every use instead of a cached local.
    for (unsigned int d = 0; d < GetPrivates()->mNumDefinitions; ++d)
    {
        const Definition& def = GetPrivates()->mDefinitions[d];
        if ((def.mFlags & 2) != 0 && (def.mFlags & 8) == 0)
        {
            const u8 flags = def.mFlags;
            GetPrivates()->mLayoutTable.Add(def.mKey,
                                            def.mType,
                                            reinterpret_cast<void*>(
                                                static_cast<uintptr_t>(def.mOffset)),
                                            false,
                                            static_cast<u8>(((flags & 1) << 1) | (((flags & 2) != 0) ? 0x10 : 0x20)),
                                            true,
                                            NULL);
        }
    }

    // Register this Class with the process attribute database's class table
    // (the X360 reads off_83011BC4->mPrivates, asserting initialization first).
    DatabasePrivate* lpPrivates = GetDatabasePrivate();
    lpPrivates->mClasses.Add(GetKey(), this);
}

// ============================================================================
// Attrib::ClassPrivate::Release @ 0x8280C370
// ============================================================================
// Drop the layout reference and queue this class for deferred deletion on the final drop.
void Attrib::ClassPrivate::Release() const
{
    if (mLayoutTable.Release())
        DatabasePrivate::QueueForDelete<Class>(this,
            GetDatabasePrivate()->mGarbageClasses);
}

// ============================================================================
// Attrib::ClassPrivate::~ClassPrivate @ 0x8280F4D8
// ============================================================================
// Tear down the private Class impl: clear the layout HashMap's count, drop the source
// Vault's live-class refcount (deleting the Vault when it reaches zero), unregister the
// Class from the database class table, clear the collection table, then release the
// layout HashMap's bucket buffer.
Attrib::ClassPrivate::~ClassPrivate()
{
    mLayoutTable.ClearCountForTeardown();

    // Drop the source Vault's live-class refcount; delete it when it hits zero.
    if (mSource->Release(0))
        Vault_ScalarDeletingDtor(mSource, 1);

    // Unregister the Class from the database class table.
    DatabasePrivate* lpPrivates = GetDatabasePrivate();
    const unsigned int luIndex = lpPrivates->mClasses.FindIndex(GetKey());
    lpPrivates->mClasses.RemoveIndex(luIndex);

    mCollections.Clear();

    CGS_ASSERT_AT(mLayoutTable.GetCount() == 0,
               "Attrib::HashMap not empty when destroyed.", CGS_ARTIST_FILE_ATTRIBHASHMAP_H, 412);

    mLayoutTable.ReleaseBucketsForTeardown();
}

#undef CGS_ARTIST_FILE_ATTRIBHASHMAP_H
