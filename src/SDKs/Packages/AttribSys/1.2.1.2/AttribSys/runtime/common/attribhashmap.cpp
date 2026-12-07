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
//   HashMap::Release            @ 0x82802718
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
    unsigned int luResult = 0;

    if (muCount == 0 || luKey == 0)
        return 0;

    // DWARF attribhashmap.h:591..:599: result, prevline / currline, `Node* table`, actualIndex, searchLen /
    // maxSearchlen, in that order.
    uintptr_t luPrevLine = 0;
    uintptr_t luCurrLine;
    Node* lpTable = mpBuckets;
    unsigned int luActualIndex = HashMapTablePolicy::KeyIndex(luKey, muCapacity, mu8KeyShift);
    unsigned int luSearchLen = 0;
    const unsigned int luMaxSearchLen = lpTable[luActualIndex].MaxSearch();

    luCurrLine = reinterpret_cast<uintptr_t>(&lpTable[luActualIndex]) >> luLineSize;
    if (luCurrLine != 0)
    {
        luPrevLine = luCurrLine;
        luResult = 1;
    }

    if (luMaxSearchLen != 0)
    {
        do
        {
            if (lpTable[luActualIndex].GetKey() == luKey)
                break;

            luActualIndex = HashMapTablePolicy::WrapIndex(luActualIndex + 1, muCapacity, mu8KeyShift);
            luCurrLine = reinterpret_cast<uintptr_t>(&lpTable[luActualIndex]) >> luLineSize;
            if (luCurrLine != luPrevLine)
            {
                luPrevLine = luCurrLine;
                ++luResult;
            }
            ++luSearchLen;
        }
        while (luSearchLen < luMaxSearchLen);
    }
    return luResult;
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
// Open-addressing lookup. Home the key by rotate-hash, then walk its probe run.
// Returns the bucket index the key lives at, or muCapacity when absent (or empty).
// The X360's Hex-Rays modulus is a decompiler artefact; the asm's divwu divisor is
// muCapacity (lhz r9,4).
unsigned int Attrib::HashMap::FindIndex(u64 luKey) const
{
    if (muCount != 0)
    {
        u32 luStep = 0;
        Bucket* lpBuckets = mpBuckets;

        u32 luIndex = HashMapTablePolicy::KeyIndex(luKey, muCapacity, mu8KeyShift);

        const u8 lu8SearchLen = lpBuckets[luIndex].mu8SearchLen;
        if (lu8SearchLen != 0)
        {
            do
            {
                if (lpBuckets[luIndex].GetKey() == luKey)
                    break;

                CGS_ASSERT_AT(lpBuckets[luIndex].IsValid(), "Table invariant is broken.", CGS_ARTIST_FILE, 494);

                luIndex = (luIndex + 1) % muCapacity;
                ++luStep;
            }
            while (luStep < lu8SearchLen);
        }

        if (lpBuckets[luIndex].GetKey() == luKey)
            return luIndex;
    }
    return muCapacity;
}
// ============================================================================
// Attrib::HashMap::GetKeyAtIndex @ 0x82802660
// ============================================================================
// Return the key stored at a bucket index, asserting the index maps to a live
// bucket first. A free bucket (flag bit clear) reads back key 0.
u64 Attrib::HashMap::GetKeyAtIndex(u32 luIndex) const
{
    const bool lbValid = luIndex < muCapacity && mpBuckets[luIndex].IsValid();
    CGS_ASSERT_AT(lbValid, "Attrib::HashMap invalid index used.",
        CGS_ARTIST_FILE,
        418 /* ARTIST 0x828026C0 */);
    return mpBuckets[luIndex].GetKey();
}

// ============================================================================
// Attrib::HashMap::Release @ 0x82802718
// ============================================================================
// Drop one shared reference on the hash-map. When the live refcount is already at
// most one this is the final release: assert it was not already zero, zero the
// refcount, and return whether it had been exactly 1 (the "was actually held"
// result the callers thread back as an int). While more than one reference is
// held, decrement the mutable count and report "not released" (0).
bool Attrib::HashMap::Release() const
{
    // ⚠️ FIXED 2026-08-01 (Prepare wave): this used to reach the refcount as
    // `*(u16*)((u8*)this + 8)` -- the CONSOLE offset. mpBuckets is a POINTER, so on x64
    // muCapacity sits at +8 and muRefCount at +12: every Release was decrementing the
    // BUCKET COUNT of the table it was supposed to be releasing, while every AddRef
    // (Collection::AddRef / Instance::Instance / RefSpec::RefSpec, all of which already
    // used the named member) bumped the real muRefCount. Symptom: "Too many releases of
    // object!" on the first Instance destructor that ever ran against a real collection --
    // i.e. the moment DirectorResourceManager::Prepare landed. Read it BY NAME.
    const u16 lu16Refs = muRefCount;
    if (lu16Refs > 1)
    {
        muRefCount = static_cast<u16>(lu16Refs - 1);
        return false;
    }

    const bool lbReleased = (lu16Refs == 1);
    CGS_ASSERT_AT(lu16Refs != 0, "Too many releases of object!\n",
        CGS_ARTIST_FILE,
        623 /* ARTIST 0x82802768 */);
    muRefCount = 0;
    return lbReleased;
}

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
// Attrib::HashMap::Remove @ 0x82807A78
// ============================================================================
// Remove one node from the open-addressed table and return the address the node's
// payload resolves to (the raw pointer for a by-value/laid-out/inherited attribute,
// so the caller can release it). The node is asserted to be a live slot inside this
// table. Its payload slot is invalidated (key and flags cleared, back-reference
// re-homed to the node itself) and mNumEntries is dropped. When lbRestore is false
// only the node's search length is zeroed; when true the table's search-length
// invariant is repaired by walking UpdateSearchLength from the vacated home index
// until it reports a settled table.
//
// DE-OFFSET 2026-09-05: every field is read BY NAME now (the 2026-08-01 transcription
// addressed `this+4/+6/+0xB` and `node+8/+0xE/+0xF` with the X360 16-byte node stride --
// see the file banner). Register map of the asm, for the record:
//   r30 = this, r31 = node, r29 = lpBase (then the result), r28 = lpCollection, r27 = lbRestore
//   0x82807B14  by-value  (flags & 0x40): result = &node->mpValue (node+8)
//   0x82807B2C  laid-out  (flags & 0x10): result = lpBase + node->muOffset
//   0x82807B44  inherited (flags & 0x20): `lwz r10,0x18(r28)` collection->mpClass,
//               `lwz r10,8(r10)` Class::mpPrivates, `lwz r10,0x34(r10)`
//               ClassPrivate::mStaticData (X360 +52), + node->muOffset.
//               (The old transcription named +0x18 "mpSubCollection" -- it is mpClass.)
//   0x82807B5C  plain     : result = node->mpValue
//   0x82807B64..0x82807B84 node->mpValue = node ; key = 0 ; flags = 0 ; --muCount
//   0x82807B88  !lbRestore -> node->mu8SearchLen = 0 ; return
//   0x82807B8C.. home = rotl(key, mu8KeyShift) % muCapacity ; UpdateSearchLength loop.
void* Attrib::HashMap::Remove(Node* lpNode, void* lpBase, const Collection* lpCollection, bool lbRestore)
{
    // The node must be a valid slot inside this table's bucket array.
    CGS_ASSERT_AT(lpNode->IsValid()
                   && lpNode >= mpBuckets
                   && lpNode < mpBuckets + muCapacity,
        "Attrib::HashMap removing node which is not valid node in table.",
            CGS_ARTIST_FILE, 449 /* ARTIST 0x82807AD0 */);

    // The node's stored key (0 when the occupied bit is clear) drives the home-index rehash.
    const u64 lu64Key   = lpNode->GetKey();

    // Resolve the address the caller must act on, per the payload's storage flags.
    void* lpResult = lpNode->GetPointer(lpBase, lpCollection);

    // Re-home the node's back-reference to itself and invalidate the slot.
    lpNode->mpValue = lpNode;
    lpNode->mKey    = 0;
    lpNode->mFlags  = 0;
    --muCount;

    if (lbRestore)
    {
        const u32 luNodeIndex = static_cast<u32>(lpNode - mpBuckets);
        const u32 luHome = HashMapTablePolicy::KeyIndex(lu64Key, muCapacity, mu8KeyShift);
        u32 luUpdated = UpdateSearchLength(luHome, luNodeIndex);
        while (luUpdated < muCapacity)
            luUpdated = UpdateSearchLength(luUpdated, luUpdated);
    }
    else
    {
        lpNode->mu8SearchLen = 0;
    }
    return lpResult;
}

// ============================================================================
// Attrib::HashMap::Transfer @ 0x828049D8
// ============================================================================
// Move one live node from an old bucket buffer into this (freshly grown) table --
// the per-node worker RebuildTable drives while re-homing every entry. Finds the
// destination slot via PreFlightAdd (which also reports how many probes the insert
// cost in luProbeCount), copies the node's payload (key/value/type/flags) into that
// slot, invalidates the source node, then folds the probe cost back into the home
// bucket's max-search length and the table's worst-collision high-water mark.
void Attrib::HashMap::Transfer(Node& lrNode)
{
    CGS_ASSERT_AT(muCount < muCapacity, "Attrib::HashMap number of entries is not valid during Transfer.",
        CGS_ARTIST_FILE, 630);

    unsigned int luSearchLen = 0;
    const unsigned int luTargetIndex = HashMapTablePolicy::KeyIndex(lrNode.GetKey(), muCapacity, mu8KeyShift);
    const unsigned int luActualIndex = PreFlightAdd(lrNode.GetKey(), luTargetIndex, luSearchLen);

    CGS_ASSERT_AT(luActualIndex < muCapacity, "Attrib::HashMap Transfer to invalid index.",
        CGS_ARTIST_FILE, 635);

    mpBuckets[luActualIndex].Move(lrNode);
    PostFlightAdd(luTargetIndex, luSearchLen);
    ++muCount;
}

// ============================================================================
// Attrib::HashMap::UpdateSearchLength @ 0x82804B50
// ============================================================================
// Repair the open-addressing search-length bookkeeping after a slot is vacated.
// Given the home index whose chain was disturbed (luIndex) and the just-freed slot
// (luFreedIndex), it finds the last live entry still homing to luIndex, back-shifts
// it into the freed slot, recomputes that home bucket's max-probe length, and --
// when that bucket held the table-wide worst collision -- rescans every bucket to
// re-derive the worst-collision high-water mark. Returns the index that was shifted
// (fed back in the Remove repair loop), or -1u when no further shift is required.
//
// DE-OFFSET 2026-09-05 (see Remove above): `this+4` == muCapacity, `this+0xA` ==
// mu8MaxSearchLength, `this+0xB` == mu8KeyShift, `node+0xE` == mu8SearchLen, `node+0xF` ==
// mFlags, `node+0xC` == mTypeIndex, `node+8` == mpValue/muOffset, and the `<< 4` stride is
// mpBuckets[i]. The back-shift copies the whole value word (the X360 copies its 32-bit word).
unsigned int Attrib::HashMap::UpdateSearchLength(unsigned int luIndex, unsigned int luFreedIndex)
{
    unsigned int luHome = luIndex;
    if (luIndex == luFreedIndex)
    {
        if (mpBuckets[luFreedIndex].mu8SearchLen == 0)
        {
            // Walk backwards from the freed slot to find the entry to back-shift.
            unsigned int luWorst = mu8MaxSearchLength;
            luHome = (muCapacity - luWorst + luFreedIndex) % muCapacity;
            if (mpBuckets[luHome].mu8SearchLen < luWorst)
            {
                while (luWorst != 0)
                {
                    --luWorst;
                    luHome = (luHome + 1) % muCapacity;
                    if (mpBuckets[luHome].mu8SearchLen >= luWorst)
                        break;
                }
            }
            if (luWorst == 0)
                return static_cast<unsigned int>(-1);
        }
        else
        {
            luHome = luFreedIndex;
        }
    }

    // The disturbed home bucket's recorded max-probe length.
    const unsigned int luMax = mpBuckets[luHome].mu8SearchLen;
    CGS_ASSERT_AT(luMax <= mu8MaxSearchLength, "Error in table invariant.", CGS_ARTIST_FILE, 659);

    // The tail slot of the chain -- the entry that will be shifted down.
    const unsigned int luTail = (luMax + luHome) % muCapacity;
    if (mpBuckets[luTail].IsValid())
    {
        const u64 lu64Value = mpBuckets[luTail].mKey;
        CGS_ASSERT_AT(luHome == HashMapTablePolicy::KeyIndex(lu64Value, muCapacity, mu8KeyShift),
                      "Incorrect max search length found in table.", CGS_ARTIST_FILE, 663);
    }

    CGS_ASSERT_AT(!mpBuckets[luFreedIndex].IsValid(), "Free node is not invalid!", CGS_ARTIST_FILE, 666);

    // Back-shift the tail entry into the freed slot.
    if (luFreedIndex != luTail)
    {
        Node& lrSrc = mpBuckets[luTail];
        Node& lrDst = mpBuckets[luFreedIndex];
        lrDst.mKey       = lrSrc.mKey;
        lrDst.mTypeIndex = lrSrc.mTypeIndex;
        lrDst.mpValue    = lrSrc.mpValue;
        lrDst.mFlags     = lrSrc.mFlags;
        lrSrc.mpValue    = &lrSrc;
        lrSrc.mFlags     = 0;
        lrSrc.mKey       = 0;
    }

    CGS_ASSERT_AT(!mpBuckets[luTail].IsValid(), "Freed node is not invalid!", CGS_ARTIST_FILE, 669);

    // Recompute the home bucket's max-probe length over the remaining chain.
    unsigned int luNewMax = 0;
    if (luMax > 1)
    {
        for (unsigned int luProbe = 1; luProbe < luMax; ++luProbe)
        {
            const unsigned int luProbeIndex = (luProbe + luHome) % muCapacity;
            const u64 lu64V = mpBuckets[luProbeIndex].GetKey();
            if (HashMapTablePolicy::KeyIndex(lu64V, muCapacity, mu8KeyShift) == luHome)
                luNewMax = luProbe;
        }
    }

    CGS_ASSERT_AT(luNewMax <= mu8MaxSearchLength,
                  "Worst search got worse after making an improvement!", CGS_ARTIST_FILE, 682);
    mpBuckets[luHome].mu8SearchLen = static_cast<u8>(luNewMax);

    // If this bucket previously held the table-wide worst collision and it has now
    // improved, rescan every bucket to re-derive the worst-collision high-water mark.
    const unsigned int luWorst = mu8MaxSearchLength;
    if (luMax == luWorst)
    {
        if (mpBuckets[luFreedIndex].mu8SearchLen < luWorst && luNewMax < luMax)
        {
            mu8MaxSearchLength = 0;
            for (unsigned int luScan = 0; luScan < muCapacity; ++luScan)
            {
                if (mu8MaxSearchLength >= luWorst)
                    break;
                if (mpBuckets[luScan].mu8SearchLen > mu8MaxSearchLength)
                    mu8MaxSearchLength = mpBuckets[luScan].mu8SearchLen;
            }
        }
    }

    return luTail;
}

#undef CGS_ARTIST_FILE
