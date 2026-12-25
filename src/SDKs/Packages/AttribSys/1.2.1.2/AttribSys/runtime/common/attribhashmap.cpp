// attribhashmap.cpp -- Attrib::HashMap open-addressing attribute hash map bodies.
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX (AttribSys 1.2.1.2). The
// container/Node layout is pinned in attribhashmap.h.
//
// DEFECT CLOSED 2026-09-05: Remove / UpdateSearchLength used to address this object and
// its buckets through raw CONSOLE byte offsets (`*(u16*)(this+4)` muCapacity, `+6` muCount,
// `+0xA` mu8MaxSearchLength, `+0xB` mu8KeyShift, and a `<< 4` / `>> 4` bucket stride) --
// all WRONG on x64 (mpBuckets is a pointer, sizeof(Node) is 24). Release @0x82802718 had the
// identical bug (`*(u16*)(this+8)` == muCapacity on the host) and cost a whole boot ("Too many
// releases of object!"). Every body in this file now reads its members BY NAME; the first live
// caller of Remove is Collection::Clear phase 1, reached from ~Collection out of the database
// garbage bag (attribdatabaseprivate.cpp), whose refcount gate was de-offset in the same change.
// The already-correct half (HashMap / Add / RebuildTable / Find / FindIndex / GetKeyAtIndex /
// PreFlightAdd / CountSearchCacheLines) reads every member BY NAME -- copy that.
//
//   HashMap::HashMap            @ 0x828094E8
//   HashMap::CountSearchCacheLines @ 0x828048C8
//   HashMap::Find               @ 0x82804838
//   HashMap::FindIndex          @ 0x82804700
//   HashMap::GetKeyAtIndex      @ 0x82802660
//   HashMap::PreFlightAdd       @ 0x828027A8
//   HashMap::Release            @ 0x82802718 (header-inline, attribhashmap.h:623)
//   HashMap::Remove             @ 0x82807A78
//   HashMap::Transfer           @ 0x828049D8
//   HashMap::UpdateSearchLength @ 0x82804B50
#define CGS_ARTIST_FILE "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\attribsys/runtime/common/attribhashmap.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribhashmap.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h" // Free (teardown bucket release)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsys.h"            // Attrib::Database (Node type-index resolve)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribarray.h"   // Attrib::TypeDesc
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsysallochooks.h"  // Attrib::Alloc (RebuildTable carve)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"     // Attrib::Collection (Remove: mpClass)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribclassprivate.h" // Attrib::ClassPrivate (Remove: mStaticData)
#include <cstdlib>   // _rotl64
#include <new>   // placement new (in-place Node construction in Add)

// ~ClassPrivate's bucket release (@0x8280F4D8 tail): free the bucket array by
// its capacity (X360 capacity << 4 == capacity * node stride; sizeof-based for
// the widened x64 node).
void Attrib::HashMap::ReleaseBucketsForTeardown()
{
    if (mpBuckets != NULL)
        Attrib::HashMapTablePolicy::Free(mpBuckets, muCapacity * sizeof(Node));
}

// ============================================================================
// Attrib::HashMap::HashMap @ 0x828094E8
// ============================================================================
// Seed the counters, stash the rotate shift, then -- unless the requested count is 0 --
// size and build the initial bucket array. A non-dynamic (fixed) map first rounds the
// caller's count UP through the TablePolicy grow curve: ((20*(n-1))/16 + 3) & ~3
// (with n==1 mapping to 1). The X360 uses signed /16 (srawi + addze).
Attrib::HashMap::HashMap(unsigned int luCount, unsigned int luKeyShift, bool lbDynamic)
{
    mu8KeyShift        = static_cast<u8>(luKeyShift);
    mpBuckets          = NULL;
    muCapacity         = 0;
    muCount            = 0;
    muRefCount         = 0;
    mu8MaxSearchLength = 0;

    if (luCount != 0)
    {
        if (!lbDynamic)
        {
            const s32 liCountAboveOne = static_cast<s32>(luCount - 1);
            if (liCountAboveOne == 0)
            {
                luCount = 1;
            }
            else
            {
                const s32 liGrown = (20 * liCountAboveOne) / 16 + 3;
                luCount = static_cast<u32>(liGrown) & 0xFFFFFFFCu;
            }
        }
        RebuildTable(luCount);
    }
}

// ============================================================================
// Attrib::HashMap::Add @ 0x82809580
// ============================================================================
// Insert one (key -> payload) node. If the table is exactly full (live count ==
// capacity) grow-and-rehash it first through the TablePolicy curve ((20*cap)/16 + 3)
// & ~3, or 1 when the table is still empty. Home the key by rotate-hash, then
// PreFlightAdd to find the first free slot along its probe run (0xFFFFFFFF when the key
// is already present, or >= capacity when no free slot -> return false). Placement-
// construct the node there, then fold the probe cost back into the home bucket's cached
// run length (mu8SearchLen) and the table-wide worst-collision high-water mark
// (mu8MaxSearchLength). Bump the live count, and -- unless the caller passed lbNoGrow --
// grow-and-rehash once more if the worst run now exceeds 16.
// Header-inline (DWARF attribhashmap.h:425): the body is at the end of attribhashmap.h.
// ============================================================================
// Attrib::HashMap::RebuildTable @ 0x82807C18 (attrib-sdk wave 2026-07-27;
// recovered via headless IDA -- absent from .ida-exports)
// ============================================================================
// Grow (or first-build) the bucket array: stash the old {table, capacity},
// install the new capacity with zeroed count + worst-collision mark, carve the
// new array from the AttribSys allocator ("Attrib::HashMapTable" tag), clear
// every new bucket to the free state (key 0, value self-homed, flags 0),
// Transfer every live old entry across, then census-release the old buffer
// (the X360 frees capacity*16 through the package allocator's heap and bumps
// the table-policy freed-byte counter; sizeof-based for the widened node).
void Attrib::HashMap::RebuildTable(unsigned int luRequestedCount)
{
    // DWARF attribhashmap.h:529; locals tableSize :535, oldTable :539, oldSize :540, loop indices :549 / :554.
    if (luRequestedCount != 0)
    {
        const u16 luTableSize = static_cast<u16>(luRequestedCount);
        Node* lpOldTable = mpBuckets;
        const unsigned int luOldSize = muCapacity;

        muCapacity = luTableSize;
        muCount = 0;
        mu8MaxSearchLength = 0;

        mpBuckets = new (HashMapTablePolicy::Alloc(luTableSize * sizeof(Node))) Node();
        for (unsigned int luIndex = 1; luIndex < muCapacity; ++luIndex)
            new (&mpBuckets[luIndex]) Node();

        if (lpOldTable != NULL)
        {
            for (unsigned int luIndex = 0; luIndex < luOldSize; ++luIndex)
            {
                if (lpOldTable[luIndex].IsValid())
                {
                    lpOldTable[luIndex].ResetSearchLength(0);
                    Transfer(lpOldTable[luIndex]);
                }
            }
            HashMapTablePolicy::Free(lpOldTable, luOldSize * sizeof(Node));
        }
    }
}

// ============================================================================
// Attrib::Node::Node @ 0x82809430 (attrib-sdk wave 2026-07-27)
// ============================================================================
// In-place bucket construction: store the key and payload word, resolve the
// stored type INDEX from the 64-bit type key through the attribute database's
// type registry (GetTypeDesc falls back to the NULL type when the key is
// unregistered), raise the occupied bit over the serialised flag byte, and --
// for laid-out/inherited payloads under a live base -- rebase the payload word
// (value -= base, the X360's offset-relative store).
Attrib::HashMap::Node::Node(u64 luKey, u64 luTypeKey, void* lpValue,
                            bool lbLaidOut, u8 lu8Flags, void* lpBase)
{
    mKey = luKey;
    mpValue = lpValue;
    mTypeIndex = static_cast<u16>(Database::Get().GetTypeDesc(luTypeKey).mIndex);
    // (mu8SearchLen untouched -- the X360 ctor leaves the slot's cached run length)
    const u8 lu8OccupiedFlags = static_cast<u8>(lu8Flags | 0x80);
    mFlags = lu8OccupiedFlags;
    if (lbLaidOut && ((lu8OccupiedFlags & 0x10) != 0 || (lu8OccupiedFlags & 0x20) != 0))
    {
        mpValue = reinterpret_cast<void*>(
            reinterpret_cast<uintptr_t>(lpValue) - reinterpret_cast<uintptr_t>(lpBase));
    }
}

// ============================================================================
// Attrib::HashMap::CountSearchCacheLines @ 0x828048C8
// ============================================================================
// Replay the probe run a lookup of luKey would walk and count how many DISTINCT
// cache lines it touches, where a cache line is (bucketAddress >> lu8CacheLineShift).
// Store-for-store from the X360: an empty table, or a zero key, touches nothing.
unsigned int Attrib::HashMap::CountSearchCacheLines(u64 luKey, unsigned int luLineSize) const
{
    // DWARF attribhashmap.h:591 .. :599: result, prevline / currline, table, actualIndex, searchLen / maxSearchlen.
    unsigned int result = 0;
    if (muCount == 0 || luKey == 0)
        return 0;

    uintptr_t prevline = 0;
    uintptr_t currline;
    Node* table = mpBuckets;
    unsigned int actualIndex = HashMapTablePolicy::KeyIndex(luKey, muCapacity, mu8KeyShift);
    unsigned int searchLen = 0;
    unsigned int maxSearchlen = table[actualIndex].MaxSearch();

    currline = reinterpret_cast<uintptr_t>(table + actualIndex) >> luLineSize;
    if (currline != prevline)
    {
        prevline = currline;
        ++result;
    }
    for (; searchLen < maxSearchlen && table[actualIndex].GetKey() != luKey; ++searchLen)
    {
        actualIndex = HashMapTablePolicy::WrapIndex(actualIndex + 1, muCapacity, mu8KeyShift);
        currline = reinterpret_cast<uintptr_t>(table + actualIndex) >> luLineSize;
        if (currline != prevline)
        {
            prevline = currline;
            ++result;
        }
    }
    return result;
}

// ============================================================================
// Attrib::HashMap::Find @ 0x82804838
// ============================================================================
// FindIndex, then resolve to the live Bucket* (NULL when the index is out of range
// or the bucket is free).
Attrib::HashMap::Bucket* Attrib::HashMap::Find(u64 luKey) const
{
    const unsigned int luIndex = FindIndex(luKey);

    const bool lbValid = luIndex < muCapacity && mpBuckets[luIndex].IsValid();
    if (lbValid)
        return &mpBuckets[luIndex];
    return NULL;
}

// ============================================================================
// Attrib::HashMap::FindIndex @ 0x82804700
// ============================================================================
// ============================================================================
// Attrib::HashMap::Node::GetPointer (DWARF attribhashmap.h:289)
// ============================================================================
// Where a node's payload lives, tested in the order ARTIST's inlined copy in HashMap::Remove uses (0x82807B08..):
// by-value (0x40) is the node's own value word, laid-out (0x10) an offset into the caller's data base, inherited
// (0x20) an offset into the owning class's static data block, else the stored pointer.
void* Attrib::HashMap::Node::GetPointer(void* lpLayout, const Collection* lpCollection) const
{
    if ((mFlags & 0x40) != 0)
        return const_cast<void**>(&mpValue);
    if ((mFlags & 0x10) != 0)
        return static_cast<u8*>(lpLayout) + muOffset;
    if ((mFlags & 0x20) != 0)
    {
        const ClassPrivate* lpClassPrivate =
            static_cast<const ClassPrivate*>(lpCollection->mpClass->GetPrivates());
        return static_cast<u8*>(lpClassPrivate->mStaticData) + muOffset;
    }
    return mpValue;
}

// ============================================================================
// Attrib::HashMap::UpdateSearchLength @ 0x82804B50
// ============================================================================

#undef CGS_ARTIST_FILE
