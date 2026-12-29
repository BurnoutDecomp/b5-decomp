#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/vechashmap.h"

#include <new>

#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"   // GetAttribSysAllocator
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h" // AttribSysPackageAllocator
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h" // HashMapTablePolicy
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribclassprivate.h"       // Attrib::ClassPrivate (named mCollections)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"          // Attrib::Collection (named mKey -- Class::RemoveCollection)

// AttribSys runtime -- the two live VecHashMap instantiations off the X360 spine:
//   VecHashMap<Attrib::Key, Attrib::Class,      Attrib::Class::TablePolicy, false, 16u>
//   VecHashMap<Attrib::Key, Attrib::Collection, Attrib::Class::TablePolicy, true,  96u>
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX (CgsAttribSysUnity TU).
//
// Node stride is 16 bytes on the X360 (slwi ,4 / addi ,0x10); the x64 node widens the
// value pointer, so every stride/byte-size here is sizeof(Node)-based (semantic parity by
// named members). A bucket is FREE/INVALID iff its value pointer points at the node itself
// (the X360 self-pointer sentinel). The divwu/mullw/subf + twllei guard pairs are the
// compiler's guarded unsigned modulo, reproduced here as plain %.

namespace Attrib
{
    inline void* Class::TablePolicy::Alloc(size_t lnBytes)
    {
        return CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->Malloc(lnBytes, 0);
    }

    // RebuildTable calls this policy entry point for an empty table.
    // CopyFromOldTable expands the checked allocator release directly.
    inline void Class::TablePolicy::Free(void* lpBlock, size_t lnBytes)
    {
        CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->FreeSized(lpBlock, lnBytes);
    }
}

// ARTIST inlines the same growth request for full tables and collision overruns.
inline unsigned int Attrib::Class::TablePolicy::GrowRequest(unsigned int luEntries, bool)
{
    const int liEntries = static_cast<int>(luEntries);
    if (liEntries == 0)
        return 1;

    const int liExpanded = (20 * liEntries) / 16;
    return static_cast<unsigned int>(liExpanded + 3) & ~3u;
}

#define CGS_ARTIST_VECHASHMAP_FILE "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\attribsys/runtime/vechashmap.h"

// ============================================================================
// VecHashMap<Attrib::Key, Attrib::Class, Attrib::Class::TablePolicy, false, 16u>
// ============================================================================

// @ 0x828064D0 -- Find(key): resolve the slot with FindIndex, then return the stored
// Class* when the slot is in range and holds a live (non-sentinel) node; otherwise NULL.
Attrib::Class* VecHashMap_Attrib_Class_TablePolicy_0_16::Find(u64 luKey) const
{
    const u32 luIndex = FindIndex(luKey);

    if (ValidIndex(luIndex))
        return mpTable[luIndex].Get();
    return NULL;
}

// @ 0x82808A98: vacate the class bucket and repair its probe run.
Attrib::Class* VecHashMap_Attrib_Class_TablePolicy_0_16::RemoveIndex(u32 luIndex)
{
    if (!ValidIndex(luIndex))
        return NULL;

    Node& lrNode = mpTable[luIndex];
    Attrib::Class* lpRemoved = lrNode.Get();
    // FAKEMATCH: ARTIST reloads the bucket pointer when reading its key.
    Attrib::Class* const volatile& lrpBucket = lrNode.mpPtr;
    const u64 luKey = lrpBucket != reinterpret_cast<Attrib::Class*>(&lrNode) ? lrNode.mKey : 0;
    lrNode.mpPtr = reinterpret_cast<Attrib::Class*>(&lrNode);
    lrNode.mKey = 0;
    --muNumEntries;

    const u32 luHome = static_cast<u32>(luKey) % muTableSize;
    u32 luProbe = UpdateSearchLength(luHome, luIndex);
    while (luProbe < muTableSize)
        luProbe = UpdateSearchLength(luProbe, luProbe);
    return lpRemoved;
}

namespace
{
    // ARTIST 0x82807380 and 0x82807430 instantiate vechashmap.h:168 on different node types.
    template<class Map, class Node>
    __forceinline u64 VecHashMapKeyAtIndex(const Map& lrMap, Node* const& lrpTable, u32 luIndex)
    {
        CGS_ASSERT_AT(lrMap.ValidIndex(luIndex),
            "GetKeyAtIndex passed invalid index.",
                "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\attribsys/runtime/vechashmap.h", 168);
        return lrpTable[luIndex].Key();
    }
}

u64 VecHashMap_Attrib_Class_TablePolicy_0_16::GetKeyAtIndex(u32 luIndex) const
{
    return VecHashMapKeyAtIndex(*this, mpTable, luIndex);
}

namespace Attrib
{
    u64 CollectionHashMap::GetKeyAtIndex(u32 luIndex) const
    {
        return VecHashMapKeyAtIndex(*this, mTable, luIndex);
    }


}

// @ 0x82808D30 -- reinitialise the (already-allocated) new bucket array to all-invalid,
// then re-insert every live entry from the old bucket array via InternalAdd, and (when
// asked) hand the old array back to the AttribSys allocator. A node is free/invalid iff
// its mpPtr points at the node itself (the X360 self-pointer sentinel).
void VecHashMap_Attrib_Class_TablePolicy_0_16::CopyFromOldTable(Node* lpOldTable,
                                                               unsigned int luOldSize,
                                                               bool lbFree)
{
    for (unsigned int luIndex = 0; luIndex < muTableSize; ++luIndex)
    {
        ::new (&mpTable[luIndex]) Node();
    }

    if (lpOldTable != NULL)
    {
        if (luOldSize != 0)
        {
            Node* lpNode = lpOldTable;
            unsigned int luRemaining = luOldSize;
            do
            {
                if (lpNode->IsValid())
                    InternalAdd(lpNode->mKey, lpNode->mpPtr);
                --luRemaining;
                ++lpNode;
            }
            while (luRemaining != 0);
        }

        if (lbFree)
            CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->FreeSized(lpOldTable, luOldSize * sizeof(Node));
    }
}

// @ 0x82806928 -- (re)size the bucket array. luNewCount==0 means 'release when empty':
// if the table holds nothing and is not a fixed allocation, free the array and null it.
// Otherwise allocate a fresh array of at least luNewCount buckets, rehash the old
// contents into it (CopyFromOldTable frees the old array), and keep growing by one bucket
// per pass until the worst-case collision run drops back to the 16-slot threshold.
// GetAttribSysAllocator() carries the sbHasLinearAllocator assert the X360 inlines here.
void VecHashMap_Attrib_Class_TablePolicy_0_16::RebuildTable(unsigned int luNewCount)
{
    if (luNewCount == 0)
    {
        if (muFixedAlloc == 0 && muNumEntries == 0 && mpTable != NULL)
        {
            Attrib::Class::TablePolicy::Free(mpTable, muTableSize * sizeof(Node));
            mpTable = NULL;
        }
        return;
    }

    u32 luSize = luNewCount - 1;
    do
    {
        ++luSize;
        const unsigned int luOldSize = muTableSize;
        muNumEntries     = 0;
        muWorstCollision = 0;
        Node* lpOldTable = mpTable;
        muTableSize      = static_cast<u16>(luSize);

        mpTable = static_cast<Node*>(Attrib::Class::TablePolicy::Alloc(muTableSize * sizeof(Node)));

        CopyFromOldTable(lpOldTable, luOldSize, true);
    }
    while (muWorstCollision > 16u);
}

// ============================================================================
// VecHashMap<Attrib::Key, Attrib::Collection, Attrib::Class::TablePolicy, true, 96u>
// ============================================================================

namespace Attrib
{

// Attrib::Class::TablePolicy::GrowRequest -- the next-larger bucket count
// ((20 * n) / 16 + 3) & ~3, or 1 when n == 0 (X360 slwi/add/slwi/srawi4/addze/+3/clrrwi2).


// @ 0x82806828 -- (re)allocate the bucket array and re-home every live entry, retrying
// with one more bucket each pass until the worst collision drops to 96 or below.
void CollectionHashMap::RebuildTable(u32 luNewSize)
{
    if (luNewSize == 0)
    {
        // Release path: only free when the table is neither fixed nor holding entries.
        if (mFixedAlloc == 0 && mNumEntries == 0 && mTable != NULL)
        {
            Class::TablePolicy::Free(mTable, sizeof(Node) * mTableSize);
            mTable = NULL;
        }
        return;
    }

    u32 luSize = luNewSize - 1;
    do
    {
        ++luSize;
        const unsigned int luOldSize = mTableSize;
        mNumEntries = 0;
        mWorstCollision = 0;
        Node* const lpOldTable = mTable;
        mTableSize = static_cast<u16>(luSize);

        mTable = static_cast<Node*>(Class::TablePolicy::Alloc(mTableSize * sizeof(Node)));

        CopyFromOldTable(lpOldTable, luOldSize, true);
    }
    while (mWorstCollision > KU_WORST_COLLISION_LIMIT);
}

// @ 0x828066F0 -- clear this (freshly-allocated) table to all-empty, then re-insert
// every live entry of the old table; optionally free the old bucket array.
void CollectionHashMap::CopyFromOldTable(Node* lpOldTable, u32 luOldSize, bool lbFreeOld)
{
    for (unsigned int luIndex = 0; luIndex < mTableSize; ++luIndex)
    {
        ::new (&mTable[luIndex]) Node();
    }

    if (lpOldTable != NULL)
    {
        if (luOldSize != 0)
        {
            Node* lpNode = lpOldTable;
            unsigned int luRemaining = luOldSize;
            do
            {
                if (lpNode->IsValid())
                    InternalAdd(lpNode->mKey, lpNode->mPtr);
                --luRemaining;
                ++lpNode;
            }
            while (luRemaining != 0);
        }

        if (lbFreeOld)
            CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->FreeSized(lpOldTable, luOldSize * sizeof(Node));
    }
}

// @ 0x8280DBA8 -- destroy every live collection, release the bucket array unless
// fixed, then zero the counts.
void CollectionHashMap::Clear()
{
    for (unsigned int luIndex = 0; luIndex < mTableSize && mNumEntries != 0; ++luIndex)
    {
        if (mTable[luIndex].IsValid())
        {
            // Folded, but the condition keeps the deleting destructor a call (0x8280DC10).
            if (KB_DELETE_VALUES)
                delete mTable[luIndex].Get();
            --mNumEntries;
        }
    }

    if (mFixedAlloc == 0)
    {
        if (mTable != NULL)
            Class::TablePolicy::Free(mTable, sizeof(Node) * mTableSize);
        mTable     = NULL;
        mTableSize = 0;
    }

    mNumEntries     = 0;
    mWorstCollision = 0;
}

// ============================================================================
// Attrib::Class -- collection-table wrappers
// ============================================================================

// DWARF attribclass.cpp:19 (PS3 0xAEAF20): the reference is counted on the class's layout table.
void Class::AddRef(u64 /*luReferenceKey*/) const
{
    GetPrivates()->mLayoutTable.AddRef();
}

// DWARF attribclass.cpp:31. A plain member there (ARTIST has no out-of-line copy: the unity
// inlines it into DatabasePrivate::QueueForDelete<Class>, 0x8280BF78).
bool Class::IsReferenced() const
{
    return GetPrivates()->IsReferenced();
}

// DWARF attribclass.cpp:123 (PS3 0xAFFB64). ARTIST expands it in the class garbage bag (0x8280FAE4..0x8280FB20).
void Class::Delete() const
{
    delete GetPrivates();
}

// DWARF attribclass.cpp:128 (PS3 0xAF07E0): register a collection under its own key.
bool Class::AddCollection(Collection* c)
{
    CGS_ASSERT_AT(c != NULL, "Cannot add NULL collection.",
        "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attribclass.cpp", 130);
    return GetPrivates()->mCollections.Add(c->GetKey(), c);
}

// @ 0x82807DD0 -- GetCollectionWithDefault(key): look up the collection stored under
// luKey; if absent, retry with the class's literal default-collection key. Both probes
// hit the same table (ClassPrivate::mCollections @ mpPrivates+0x1C).
Collection* Class::GetCollectionWithDefault(u64 luKey) const
{
    Collection* lpCollection = GetCollectionTable()->Find(luKey);
    if (lpCollection == NULL)
        lpCollection = GetCollectionTable()->Find(KU_DEFAULT_COLLECTION_KEY);

    return lpCollection;
}

// @ 0x8280ADD8 -- RemoveCollection(collection): remove the given collection from this
// class's collection table, located by the collection's own 64-bit key (collection+0x10).
// Returns true iff a live bucket was actually vacated.
bool Class::RemoveCollection(Collection* lpCollection)
{
    CGS_ASSERT_AT(lpCollection != NULL, "Cannot remove NULL collection.",
        "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attribclass.cpp",
        136 /* ARTIST 0x8280AE04 */);

    // FIXED (attrib teardown wave 2026-09-03): this used to read the key as
    // `*(u64*)((u8*)lpCollection + 0x10)` -- the CONSOLE offset. Attrib::Collection
    // derives from Attrib::HashMap, whose leading mpBuckets is 4 bytes on the X360 and
    // 8 here, so on the host +0x10 is Collection::mpParent, not Collection::mKey: every
    // unregister looked the table up under a POINTER VALUE, missed, and left the class
    // collection table pointing at a collection ~Collection was about to free. Read it
    // BY NAME (attribinstance.h pins mKey; the X360 `ld r11,0x10(r30)` is that member).
    const u64 luKey = lpCollection->mKey;

    CollectionHashMap* lpTable = GetCollectionTable();
    const u32 luIndex = lpTable->FindIndex(luKey);
    return lpTable->RemoveIndex(luIndex) != NULL;
}

// ============================================================================
// Attrib::CollectionHashMap::RemoveIndex @ 0x82808980
// ============================================================================
// Vacate the bucket at luIndex and return the collection it held (NULL when the index
// is out of range or the bucket is already the self-pointer sentinel). Store-for-store
// from 0x82808980..0x82808A90:
//   0x8280899C  luIndex >= mTableSize            -> return NULL
//   0x828089A8  node->mPtr == node (free bucket) -> return NULL
//   0x828089DC  r30 = the removed collection, r10 = the removed key (both taken
//               through the same sentinel test the Node accessors spell)
//   0x82808A18  node->mPtr = node ; node->mKey = 0     (vacate the slot)
//   0x82808A28  --mNumEntries                          (lhz/addis+1/addi-1/sth = -1)
//   0x82808A34  home = (u32)key % mTableSize           (`clrlwi r10,r10,0` truncates
//               the 64-bit key to its low word before the divwu, exactly as FindIndex
//               does; `twllei r11,0` is the divide-by-zero trap)
//   0x82808A4C  i = UpdateSearchLength(home, luIndex)          (r4 = home, r5 = slot)
//   0x82808A5C  while (i < mTableSize) i = UpdateSearchLength(i, i)
//   0x82808A78  return the removed collection
// The only caller on the GC path is Attrib::Collection::~Collection's
// Class::RemoveCollection call.
Collection* CollectionHashMap::RemoveIndex(u32 luIndex)
{
    const bool lbValid = luIndex < mTableSize && !mTable[luIndex].IsEmpty();
    if (!lbValid)
        return NULL;

    Node* lpNode = &mTable[luIndex];
    Collection* lpRemoved = lpNode->Get();
    // FAKEMATCH: ARTIST reloads the bucket pointer when reading its key.
    Collection* const volatile& lrpBucket = lpNode->mPtr;
    const u64 luKey = lrpBucket != reinterpret_cast<Collection*>(lpNode) ? lpNode->mKey : 0;

    // Vacate: the payload slot points back at the node (the X360 free sentinel) and the
    // key word is zeroed.
    lpNode->mPtr = reinterpret_cast<Collection*>(lpNode);
    lpNode->mKey = 0;
    mNumEntries  = static_cast<u16>(mNumEntries - 1);

    // Repair the probe-run invariant from the removed key's home bucket, then keep
    // compacting while UpdateSearchLength keeps reporting an in-range relocated slot.
    const u32 luTableSize = mTableSize;
    const u32 luHome      = static_cast<u32>(luKey) % luTableSize;

    u32 luProbe = UpdateSearchLength(luHome, luIndex);
    while (luProbe < mTableSize)
        luProbe = UpdateSearchLength(luProbe, luProbe);

    return lpRemoved;
}

// @ 0x82806320 (Attrib::Class::Ta... Find wrapper) -- resolve the slot via
// FindIndex and hand back the stored collection; NULL when the key is absent.
// ARTIST holds a standalone copy (0x82806320) and inlines the body at other sites (the export policies' collection
// loops): the XDK's own call / inline choice inside the AttribSys unity, so no directive (an earlier
// `__declspec(noinline)` made the policies' loops call it and is gone).
Collection* CollectionHashMap::Find(u64 luKey) const
{
    const u32 luIndex = FindIndex(luKey);
    const bool lbValid = luIndex < mTableSize && !mTable[luIndex].IsEmpty();
    if (lbValid)
        return mTable[luIndex].Get();
    return NULL;
}

// ClassPrivate::mCollections through the real named member (the X360 inlines
// mpPrivates+0x1C; attribclassprivate.h owns the x64 layout).
CollectionHashMap* Class::GetCollectionTable() const
{
    return &GetPrivates()->mCollections;
}

} // namespace Attrib

#undef CGS_ARTIST_VECHASHMAP_FILE
