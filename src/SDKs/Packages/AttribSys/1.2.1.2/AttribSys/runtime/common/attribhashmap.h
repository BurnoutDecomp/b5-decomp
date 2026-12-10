#pragma once

// attribhashmap.h -- Attrib::HashMap, AttribSys's open-addressing attribute hash map
// (AttribSys 1.2.1.2).
//
// HashMap is a flat Bucket[] table probed linearly from (rotl32(key, keyShift) % capacity).
// Each home bucket caches the length of the probe run that homes to it (mu8SearchLen/mMax);
// the table-wide maximum (mu8MaxSearchLength / worst-collision high-water mark) drives the
// search-length repair bookkeeping after a removal and the grow-and-rehash on insert.
//
// Recovered from BURNOUT_X360_ARTIST.XEX. This is the sibling of the VecHashMap
// instantiations in vechashmap.h; it shares the same 16-byte-stride Node/Bucket layout and
// the same self-consistent counter block, but is the plain (non-templated) Attrib::HashMap
// that Attrib::ClassPrivate / attribute collections use for their layout tables. Only the
// byte offsets the recovered bodies touch are pinned; pointer-bearing members are widened
// for the 64-bit host so raw X360 offsets past the first pointer are NOT asserted.
//
// Container layout (X360-attested, mirrors vechashmap.h's 16-bit counter block):
//   mpBuckets          @ 0x00  Bucket*   (the flat bucket array)
//   muCapacity         @ 0x04  u16       (number of buckets == table size)
//   muCount            @ 0x06  u16       (live entries / mNumEntries)
//   muRefCount         @ 0x08  u16       (shared refcount, Release @ +8)
//   mu8MaxSearchLength @ 0x0A  u8        (table-wide worst-collision probe length)
//   mu8KeyShift        @ 0x0B  u8        (rotate-hash shift)
//
// Bucket/Node layout (16-byte stride, X360 slwi ,4):
//   mKey        @ 0x00  u64   (attribute key; free bucket reads back 0)
//   mValue      @ 0x08  (payload word: pointer / laid-out offset / inline value)
//   mTypeIndex  @ 0x0C  u16
//   mMax        @ 0x0E  u8    (this home bucket's cached probe-run length)
//   mFlags      @ 0x0F  u8    (bit7 0x80 = occupied; bit6 0x40 by-value; bit5 0x20
//                              inherited; bit4 0x10 laid-out)

#include <cstddef>   // offsetof, NULL
#include <new>       // placement new (HashMap::Add)
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h"

namespace Attrib
{
    // The parent collection an inherited attribute resolves through. Remove() reaches the
    // parent-collection back-reference at +0x18 and its data area by recovered byte offsets;
    // the collection's real layout is homed in attribinstance.h, where Attrib::Collection is
    // an Attrib::HashMap-derived class (the X360 passes a Collection* straight into
    // HashMap::Release / the +0x08 refcount ops). Forward-declared here as a struct to match
    // that definition so the pointer-only uses below link.
    struct Collection;

    // Attrib::HashMap -- open-addressing attribute hash map (X360 non-templated spine).
    class HashMap
    {
    public:
        // Attrib::Collection IS-A HashMap and drives the shared table directly: Clear walks
        // the bucket array to tear it down, and GetNode/GetData/NextKey probe it. Grant the
        // derived collection access to the private table members its bodies read by name.
        friend struct Collection;

        // One bucket. 16-byte stride (X360 slwi ,4). FREE iff the occupied flag (bit7 of
        // mFlags @ +0xF) is clear; a free bucket reads back key 0.
        struct Node
        {
            u64 mKey;        // +0x00  attribute key
            union
            {
                void* mpValue;   // +0x08  plain pointer payload / by-value inline word
                u32   muOffset;  // +0x08  laid-out / inherited data-area offset (low word)
            };
            u16 mTypeIndex;    // +0x0C  attribute type index
            u8  mu8SearchLen;  // +0x0E  cached probe-run length for this home bucket (aka mMax)
            u8  mFlags;        // +0x0F  bit7 occupied / bit6 by-value / bit5 inherited / bit4 laid-out

            // DWARF attribhashmap.h:287 / :323 / :329 / :330 / :331 (Node members; the tree keeps Node
            // nested in HashMap). A bucket is valid (occupied) iff the top flag bit is set.
            bool IsValid() const { return (mFlags & 0x80) != 0; }
            // The stored key (0 when free), matching the X360 `flags&0x80 ? key : 0` idiom.
            u64  GetKey() const { return IsValid() ? mKey : 0; }
            unsigned int MaxSearch() const { return mu8SearchLen; }
            void ResetSearchLength(unsigned int luSearchLen) { mu8SearchLen = static_cast<u8>(luSearchLen); }
            static u8 MaxU8(u8 a, u8 b) { return a > b ? a : b; }
            // DWARF :331 `void SetSearchLength(unsigned int searchLen)` (no locals; the member is uint8_t, :357). ARTIST
            // narrows the argument first (`clrlwi r9,r8,24`), compares the two byte values (`cmplw`) and stores the larger
            // one unconditionally (`stb`): HashMap::Add 0x82809580 (0x82809688..0x828096A4) and HashMap::Transfer
            // 0x828049D8 (0x82804ADC..0x82804B28) inline it that way. The conditional-store form (and the same
            // ternary on the unnarrowed argument) leaves both functions at 81..91.
            void SetSearchLength(unsigned int luSearchLen)
            {
                mu8SearchLen = (mu8SearchLen > static_cast<u8>(luSearchLen)) ? mu8SearchLen : static_cast<u8>(luSearchLen);
            }
            // DWARF :262. The free bucket: key 0, value self-homed, type index 0, run length 0, flags 0
            // (HashMap::RebuildTable 0x82807C18 stores them `std 0 ; stw this ; sth 0 ; stb 0 ; stb 0`).
            Node()
            {
                mKey = 0;
                mpValue = this;
                mTypeIndex = 0;
                mu8SearchLen = 0;
                mFlags = 0;
            }

            // DWARF :286 / :333. Invalidate: the free state (key 0, value self-homed, flags 0). Move: copy the
            // payload of luSrc into this slot, then invalidate luSrc (HashMap::Transfer 0x828049D8 stores key,
            // type index, value and flags, then `stw src, 8(src) ; stb 0, 0xf(src) ; std 0, 0(src)`).
            void Invalidate()
            {
                mpValue = this;
                mFlags = 0;
                mKey = 0;
            }
            void Move(Node& lrSrc)
            {
                mKey = lrSrc.mKey;
                mTypeIndex = lrSrc.mTypeIndex;
                mpValue = lrSrc.mpValue;
                mFlags = lrSrc.mFlags;
                lrSrc.Invalidate();
            }

            // DWARF attribhashmap.h:289 `void* GetPointer(void*, const Attrib::Collection*) const`: where the payload
            // lives (body in attribhashmap.cpp; HashMap::Remove 0x82807A78 resolves its result through it).
            void* GetPointer(void* lpLayout, const Collection* lpCollection) const;

            // In-place node construction (Attrib::Node::Node @ 0x82809430, body in
            // attribhashmap.cpp). SIGNATURE RE-ATTESTED vs the asm (attrib-sdk
            // wave 2026-07-27): the ctor takes the 64-bit TYPE KEY (not a
            // pre-resolved index) and resolves the stored mTypeIndex itself
            // through Attrib::Database::GetTypeDesc; lu8Flags is the serialised
            // node-flag byte (bit7 gets OR'd in as occupied); lpBase rebases the
            // payload word for laid-out/inherited nodes (value -= base).
            Node(u64 luKey, u64 luTypeKey, void* lpValue,
                 bool lbLaidOut, u8 lu8Flags, void* lpBase);
        };

        // Bucket is the recovered spelling the accessor bodies use for a table slot.
        typedef Node Bucket;

        // Alias for the per-home cached probe length the bodies read as mu8SearchLen.
        // (Same byte as Node::mMax @ +0xE.)

        HashMap(unsigned int luCount, unsigned int luKeyShift, bool lbDynamic);       // 0x828094E8

        // Insert (luKey -> payload) into the table. Grows-and-rehashes first when the table
        // is exactly full, homes the key by rotate-hash, PreFlightAdds to find the first free
        // slot on the probe run (returns false if the key is already present / no room),
        // placement-constructs the node there, folds the probe cost into the home bucket's
        // cached run length and the table-wide worst-collision mark, bumps the live count, and
        // -- unless lbNoGrow -- grows again if the worst run now exceeds 16. Returns whether a
        // node was inserted.
        // SIGNATURE RE-ATTESTED vs the asm (attrib-sdk wave 2026-07-27): the type
        // rides as the 64-bit type key (forwarded to the Node ctor, which
        // resolves the index via the database); lu8Flags is the node-flag byte;
        // lpBase the laid-out rebase pointer (ClassPrivate passes NULL, the
        // Collection loader passes its layout block).
        bool         Add(u64 luKey, u64 luTypeKey, void* lpValue, bool lbLaidOut,
                         u8 lu8Flags, bool lbNoGrow, void* lpBase);          // 0x82809580

        // ---- shared-refcount + teardown accessors (the X360 inlines these raw
        //      +0x06/+0x08 field ops at the ClassPrivate/Collection sites; named
        //      here per the x64 semantic-parity rule) ----
        // DWARF attribhashmap.h:624 / :625.
        unsigned int GetRefs() const { return muRefCount; }
        bool IsReferenced() const { return muRefCount > 0; }
        u16  GetCount() const { return muCount; }
        // FAKEMATCH: Inlining keeps the shared guard in the ARTIST callers.
        __forceinline void AddRef() const
        {
            CGS_ASSERT_AT(muRefCount < 0xFFFF,
                "Exceeded collection refcount maximum!\n",
                    "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\attribsys/runtime/common/attribhashmap.h",
                    622 /* ARTIST 0x82802908 */);
            ++muRefCount;
        }
        // ~ClassPrivate's teardown pair (@0x8280F4D8): zero the live count up
        // front, and release the bucket array at the end (X360 frees
        // capacity << 4 bytes == capacity * sizeof(Node); sizeof-based here for
        // the widened x64 node). Body of the free helper: AttribHashMapTablePolicy.
        void ClearCountForTeardown() { muCount = 0; }
        void ReleaseBucketsForTeardown();

        unsigned int CountSearchCacheLines(u64 luKey, unsigned int luLineSize) const; // 0x828048C8 (DWARF :589; luLineSize is the shift)
        Bucket*      Find(u64 luKey) const;                                 // 0x82804838
        unsigned int FindIndex(u64 luKey) const;                           // 0x82804700
        bool ValidIndex(unsigned int luIndex) const
        {
            return luIndex < muCapacity && mpBuckets[luIndex].IsValid();
        }

        unsigned int GetNextValidIndex(unsigned int luIndex) const
        {
            ++luIndex;
            while (luIndex < muCapacity && !mpBuckets[luIndex].IsValid())
                ++luIndex;
            return luIndex;
        }

        u64          GetKeyAtIndex(u32 luIndex) const;                     // 0x82802660
        unsigned int PreFlightAdd(u64 luKey, unsigned int luStartIndex, unsigned int& luSearchLen); // 0x828027A8 (DWARF :697)
        // Release @ 0x82802718. DWARF defines it in this header (attribhashmap.h:623: its local `isReleased` is declared on
        // the member's own line, and the _compile dump lists it as a HashMap member with no .cpp home), so it is header-inline;
        // ARTIST keeps one out-of-line copy too. A count above one is just decremented; at most one is the final release:
        // assert it was not already zero (0x82802768 loads line 0x26f = 623), zero the count and report whether it was 1.
        bool Release() const
        {
            bool isReleased;
            if (GetRefs() > 1)
            {
                --muRefCount;
                return false;
            }
            isReleased = (GetRefs() == 1);
            CGS_ASSERT_AT(GetRefs() != 0, "Too many releases of object!\n",
                "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\attribsys/runtime/common/attribhashmap.h",
                623 /* ARTIST 0x82802768 */);
            muRefCount = 0;
            return isReleased;
        }
        void*        Remove(Node* lpNode, void* lpBase, const Collection* lpCollection, bool lbRestore); // 0x82807A78
        void         Transfer(Node& lrNode);                                // 0x828049D8
        unsigned int UpdateSearchLength(unsigned int luIndex, unsigned int luFreedIndex); // 0x82804B50

    private:
        // Grow (or first-build) the bucket array to hold luCount buckets and re-home every
        // live entry via Transfer. Own AttribSys TU (not part of this group); declared so the
        // ctor links against the real member.
        void RebuildTable(unsigned int luCount);                           // 0x82807C18 (attribhashmap.cpp)
        // DWARF attribhashmap.h:712: record the probe cost of a finished insert on its home bucket and
        // on the table-wide worst-collision mark.
        void PostFlightAdd(unsigned int luTargetIndex, unsigned int luSearchLen);

        Node* mpBuckets;          // +0x00  flat bucket array
        u16   muCapacity;         // +0x04  number of buckets (table size)
        u16   muCount;            // +0x06  live entries
    public:
        // Shared object refcount (X360 +0x08). Public because the refcounted derived
        // Attrib::Collection (which IS-A HashMap) and the Instance / RefSpec handles that hold
        // it bump/read it directly -- Collection::AddRef is ++muRefCount with the 0xFFFF
        // overflow guard, exactly the sequence the X360 inlines at every AddRef site. Left in
        // declaration order (after muCount) so the member layout is unchanged.
        mutable u16 muRefCount;   // +0x08  shared refcount
    private:
        u8    mu8MaxSearchLength; // +0x0A  table-wide worst-collision probe length
        u8    mu8KeyShift;        // +0x0B  rotate-hash shift
    };

    // ---- header-inline bodies (DWARF attribhashmap.h:425 Add, :697 PreFlightAdd, :712 PostFlightAdd) ----
    // ARTIST holds standalone copies (0x82809580 / 0x828027A8) AND inlines them elsewhere, so the members
    // are header-inline: a definition in a .cpp lets the XDK keep the caller's live values in volatile
    // registers across the call (a callee compiled earlier in the module is analysed), ARTIST's caller
    // keeps them in callee-saved ones.

    // Insert (luKey -> payload). The tree's DWARF locals: searchLen :430, targetIndex :431, actualIndex :432.
    inline bool HashMap::Add(u64 luKey, u64 luTypeKey, void* lpValue, bool lbLaidOut,
                             u8 lu8Flags, bool lbNoGrow, void* lpBase)
    {
        if (muCount == muCapacity)
            RebuildTable(HashMapTablePolicy::GrowRequest(muCapacity, false));

        unsigned int luSearchLen = 0;
        const unsigned int luTargetIndex = HashMapTablePolicy::KeyIndex(luKey, muCapacity, mu8KeyShift);
        const unsigned int luActualIndex = PreFlightAdd(luKey, luTargetIndex, luSearchLen);
        if (luActualIndex < muCapacity)
        {
            // Placement-construct the node in the selected free slot.
            Node* lpDest = &mpBuckets[luActualIndex];
            if (lpDest)
                new (lpDest) Node(luKey, luTypeKey, lpValue, lbLaidOut, lu8Flags, lpBase);

            PostFlightAdd(luTargetIndex, luSearchLen);
            ++muCount;

            // Grow-and-rehash again if the worst run now exceeds 16, unless the caller vetoed it.
            if (mu8MaxSearchLength > 0x10 && !lbNoGrow)
                RebuildTable(HashMapTablePolicy::GrowRequest(muCapacity, true));
            return true;
        }
        return false;
    }

    // From a home index, walk the probe run for luKey. If the key already lives in the table, return -1
    // (0xFFFFFFFF). Otherwise return the index of the first FREE bucket the run reaches and write the
    // number of probe steps taken into luSearchLen (0x828027A8).
    inline unsigned int HashMap::PreFlightAdd(u64 luKey, unsigned int luStartIndex, unsigned int& luSearchLen)
    {
        unsigned int luActualIndex = luStartIndex;
        luSearchLen = 0;

        if (mpBuckets[luActualIndex].IsValid())
        {
            do
            {
                if (mpBuckets[luActualIndex].GetKey() == luKey)
                    return 0xFFFFFFFFu;

                luActualIndex = HashMapTablePolicy::WrapIndex(luActualIndex + 1, muCapacity, mu8KeyShift);
                luSearchLen = luSearchLen + 1;
            }
            while (mpBuckets[luActualIndex].IsValid());
        }
        return luActualIndex;
    }

    // The home bucket's cached run length keeps the longest probe run that homes to it, the table-wide mark
    // the longest overall.
    inline void HashMap::PostFlightAdd(unsigned int luTargetIndex, unsigned int luSearchLen)
    {
        mpBuckets[luTargetIndex].SetSearchLength(luSearchLen);

        if (luSearchLen > mu8MaxSearchLength)
            mu8MaxSearchLength = static_cast<u8>(luSearchLen);
    }
}
// end of attribhashmap.h
