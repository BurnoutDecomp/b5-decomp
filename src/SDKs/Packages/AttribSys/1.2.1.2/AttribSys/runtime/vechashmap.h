#pragma once

// vechashmap.h -- AttribSys's open-addressing, vector-backed hash map (AttribSys 1.2.1.2).
//
// VecHashMap<TKey, TValue, TPolicy, bMultiKey, GrowN> is a flat Node[] table probed
// linearly from ((u32)key % tableSize). A bucket is FREE/INVALID iff its value pointer
// points at the node itself (the X360 self-pointer sentinel). Each home bucket caches
// the length of the probe run that hashes to it (muMax); the table-wide maximum
// (muWorstCollision) drives a grow-and-rehash once a run exceeds the GrowN threshold.
//
// Recovered from BURNOUT_X360_ARTIST.XEX (CgsAttribSysUnity TU). VecHashMap has no
// committed generic template body in this tree -- only the two live instantiations
// appear as real X360 functions (the rest of the template API is inlined away at the
// call sites). Both instantiations are therefore homed here as concrete classes that
// share this one header, mirroring the sibling attribinstance.h / attribute.h X360
// reconstructions:
//   VecHashMap<Attrib::Key, Attrib::Class,      Attrib::Class::TablePolicy, false, 16u>
//       -> VecHashMap_Attrib_Class_TablePolicy_0_16  (single-key, rehash threshold 16)
//   VecHashMap<Attrib::Key, Attrib::Collection, Attrib::Class::TablePolicy, true,  96u>
//       -> Attrib::CollectionHashMap                 (multi-key, rehash threshold 96)
//
// Container layout (DWARF vechashmap.h:527-531; all 16-bit counters):
//   mTable          @ 0    Node*
//   mTableSize      @ 4    u16
//   mNumEntries     @ 6    u16
//   mFixedAlloc     @ 8    u16
//   mWorstCollision @ 0xA  u16
//
// Node layout (DWARF vechashmap.h:367-370; X360 stride = 16, proven by slwi ,4):
//   mKey  @ 0    u64      (the X360 build loads/stores the key with ld/std and compares
//                          with cmpld, so the on-disk key is a full 8-byte doubleword,
//                          even though Attrib::Key typedefs to u32 on this spine)
//   mPtr  @ 8    TValue*  (value pointer; == &node marks an empty slot)
//   mMax  @ 0xC  u32      (max probe length of the chain homed at this slot)
//
//   Add                @ 0x8280AAE8 / 0x828088D0
//   Clear              @ 0x8280DBA8
//   CopyFromOldTable   @ 0x82808D30 / 0x828066F0
//   Find               @ 0x828064D0
//   FindIndex          @ 0x828063C0 / 0x82806210
//   GetKeyAtIndex      @ 0x82807430
//   InternalAdd        @ 0x82808BB0 / 0x82806570
//   RebuildTable       @ 0x82806928 / 0x82806828
//   UpdateSearchLength @ 0x82806D60 / 0x82806A28

#include <cstddef>   // offsetof
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h" // Attrib::Collection, Attrib::Key
#define CGS_ARTIST_FILE_VECHASHMAP_H "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\attribsys/runtime/vechashmap.h"

namespace Attrib
{
    class Class;
    class ClassExportPolicy;
    class CollectionExportPolicy;

    // vechashmap.h:280. ARTIST inlines the advance in the cursor and unload walk.
    template<class Node>
    __forceinline u32 NextVecHashMapIndex(const Node* lpTable, u32 luCapacity, u32 luIndex)
    {
        if (lpTable != NULL)
        {
            ++luIndex;
            while (luIndex < luCapacity && !lpTable[luIndex].IsValid())
                ++luIndex;
            return luIndex;
        }
        return luCapacity;
    }
}

// -----------------------------------------------------------------------------
// VecHashMap<Attrib::Key, Attrib::Class, Attrib::Class::TablePolicy, false, 16u>
// -----------------------------------------------------------------------------
// Single-key class-registry table: maps a 64-bit attribute key -> Attrib::Class*.
// Kept in the vendor vechashmap home so all VecHashMap instantiations share one header.
class VecHashMap_Attrib_Class_TablePolicy_0_16
{
    friend class Attrib::ClassExportPolicy;
    friend class Attrib::CollectionExportPolicy;
public:
    // The rehash threshold (the 16u template argument): a worst-case probe run longer
    // than this triggers a grow-and-rehash.
    static const u32 KU_REHASH_THRESHOLD = 16u;

    // vechashmap.h:344 -- one bucket. FREE iff mpPtr == &node (self-pointer sentinel).
    // 16-byte stride (X360-attested): std key @+0, stw ptr @+8, stw max @+0xC.
    struct Node
    {
        u64            mKey;  // +0x00  attribute key (64-bit in this instantiation)
        Attrib::Class* mpPtr; // +0x08  mapped Class* / self-pointer when free
        u32            muMax; // +0x0C  cached probe-run length for this home bucket

        Node() : mKey(0), mpPtr(reinterpret_cast<Attrib::Class*>(this)), muMax(0) {}
        // vechashmap.h:350.
        Node(u64 luKey, Attrib::Class* lpPtr) : mKey(luKey), mpPtr(lpPtr) {}

        // A bucket is valid (live) iff its ptr does NOT point at itself.
        bool IsValid() const
        {
            return mpPtr != reinterpret_cast<Attrib::Class*>(const_cast<Node*>(this));
        }
        Attrib::Class* Get() const { return IsValid() ? mpPtr : NULL; }
        u64            Key() const { return IsValid() ? mKey : 0; }
        u32            MaxSearch() const { return muMax; }
        // vechashmap.h:359: the free sentinel is the bucket's own address.
        void Invalidate()
        {
            mKey = 0;
            mpPtr = reinterpret_cast<Attrib::Class*>(this); // ARTIST 0x82806F3C
        }
        // vechashmap.h:363 .. :365.
        void ResetSearchLength(u32 luSearchLen) { muMax = luSearchLen; }
        void SetSearchLength(u32 luSearchLen) { muMax = muMax > luSearchLen ? muMax : luSearchLen; }
        void Move(Node& lrSrc)
        {
            mKey = lrSrc.mKey;
            mpPtr = lrSrc.mpPtr;
            lrSrc.Invalidate();
        }
    };

    // DWARF vechashmap.h:162 `~VecHashMap()` and :173 `Clear()` (_compile/CgsAttribSysUnity.cpp:4481 / :4485, local `i`
    // :177). Header-inline: ARTIST holds no out-of-line copy of this instance's destructor or Clear, the
    // DatabasePrivate destructor expands both (0x8280C9F4..0x8280CA38). Bodies after Attrib::Class below.
    ~VecHashMap_Attrib_Class_TablePolicy_0_16();
    void Clear();

    bool           Add(u64 luKey, Attrib::Class* lpValue);                 // 0x8280AAE8
    Attrib::Class* RemoveIndex(u32 luIndex);                             // 0x82808A98
    unsigned int   FindIndex(u64 luKey) const;                            // 0x828063C0
    Attrib::Class* Find(u64 luKey) const;                                 // 0x828064D0
    // DWARF vechashmap.h `unsigned int Count() const`: the live entry count (the halfword at +0x0E that ARTIST's
    // DatabaseExportPolicy::IsReferenced 0x82807EC0 reads off the DatabasePrivate it exported).
    unsigned int   Count() const { return muNumEntries; }
    u64            GetKeyAtIndex(u32 luIndex) const;                      // 0x82807430

    u32 GetNextValidIndex(u32 luIndex) const
    {
        return Attrib::NextVecHashMapIndex(mpTable, muTableSize, luIndex);
    }

    // DWARF vechashmap.h:155 VecHashMap(unsigned int reservationSize) (_compile/CgsAttribSysUnity.cpp:4724): clear the
    // five-field header, then size the table when a reservation was asked for. ARTIST expands it (through the
    // Attrib::ClassTable constructor) in the DatabasePrivate constructor at 0x8280C5B4..0x8280C5E8, where the test
    // is made before the header stores and the call is RebuildTable itself: the fixed-allocation assert of Reserve
    // (vechashmap.h:304) folds away because the field was just zeroed. The same form as CollectionHashMap's.
    explicit VecHashMap_Attrib_Class_TablePolicy_0_16(unsigned int luReserve)
        : mpTable(NULL), muTableSize(0), muNumEntries(0), muFixedAlloc(0), muWorstCollision(0)
    {
        if (luReserve != 0)
            RebuildTable(luReserve);
    }
    void Reserve(unsigned int luCount)
    {
        CGS_ASSERT_AT(muFixedAlloc == 0, "Attempted to reserve table with fixed allocation", CGS_ARTIST_FILE_VECHASHMAP_H, 304);
        RebuildTable(luCount);
    }

    // In-range AND non-sentinel test the asserting index accessors guard on.
    // FAKEMATCH: ARTIST inlines the sentinel check into the key and value accessors.
    __forceinline bool ValidIndex(u32 luIndex) const
    {
        return luIndex < muTableSize && mpTable[luIndex].IsValid();
    }

private:
    bool         InternalAdd(u64 luKey, Attrib::Class* lpValue);         // 0x82808BB0
    unsigned int UpdateSearchLength(unsigned int luTargetIndex,
                                    unsigned int luFreeIndex);          // 0x82806D60
    void         CopyFromOldTable(Node* lpOldTable,
                                  unsigned int luOldSize, bool lbFree);  // 0x82808D30
    void         RebuildTable(unsigned int luNewCount);                 // 0x82806928

    Node* mpTable;          // +0x00  the flat bucket array
    u16   muTableSize;      // +0x04  number of buckets
    u16   muNumEntries;     // +0x06  live entries
    u16   muFixedAlloc;     // +0x08  non-zero => array is a fixed (non-growable) allocation
    u16   muWorstCollision; // +0x0A  longest probe run in the table
};

// Pin the pointer-free layout facts (X360-attested field offsets). The total node is
// 16 bytes on the X360 (32-bit mpPtr, slwi ...,4 stride); on a 64-bit host the pointer
// widens, so we pin the offsets that survive the width change rather than sizeof, exactly
// as the sibling Attrib::Node / RefSpec reconstructions do.
CGS_STATIC_ASSERT((offsetof(VecHashMap_Attrib_Class_TablePolicy_0_16::Node, mKey) == 0),
              "VecHashMap Node mKey must sit at +0 (X360 std/ld doubleword)");
CGS_STATIC_ASSERT((offsetof(VecHashMap_Attrib_Class_TablePolicy_0_16::Node, mpPtr) == 8),
              "VecHashMap Node mpPtr must sit at +8 (X360 self-pointer sentinel slot)");

namespace Attrib
{
    // -------------------------------------------------------------------------
    // VecHashMap<Attrib::Key, Attrib::Collection, Attrib::Class::TablePolicy, true, 96u>
    // -------------------------------------------------------------------------
    // The class-collection bucket-array table for one Attrib::Class (ClassPrivate::
    // mCollections). Multi-key; maps a 64-bit collection key -> Attrib::Collection*.
    class CollectionHashMap
    {
        friend class CollectionExportPolicy;
    public:
        // DWARF attribprivate.h:342 `CollectionHashMap(unsigned int)` over VecHashMap's `VecHashMap(unsigned int
        // reservationSize)`: clear the header, then reserve when a size was asked for. ARTIST inlines it into
        // ClassPrivate::ClassPrivate 0x8280EC80, where the reservation size is tested before the header stores and
        // the fixed-allocation assert folds away (the field was just zeroed).
        explicit CollectionHashMap(unsigned int luReserve)
            : mTable(NULL), mTableSize(0), mNumEntries(0), mFixedAlloc(0), mWorstCollision(0)
        {
            if (luReserve != 0)
                RebuildTable(luReserve);
        }

        // The template worst-collision rebuild threshold (the 96u instantiation param).
        static const u16 KU_WORST_COLLISION_LIMIT = 96;

        // One open-addressing bucket. 16 bytes; stride confirmed by the X360 asm.
        struct Node
        {
            u64         mKey;   // +0x00 -- bucket key (std/ld, 8 bytes)
            Collection* mPtr;   // +0x08 -- collection; == &self when the bucket is empty
            u32         mMax;   // +0x0C -- longest probe run that homes on this bucket

            Node() : mKey(0), mPtr(reinterpret_cast<Collection*>(this)), mMax(0) {}
            // vechashmap.h:350.
            Node(u64 luKey, Collection* lpPtr) : mKey(luKey), mPtr(lpPtr) {}

            // A bucket is empty iff its ptr points at itself (the X360 self-sentinel).
            bool IsEmpty() const
            {
                return reinterpret_cast<const void*>(mPtr) ==
                       reinterpret_cast<const void*>(this);
            }
            // Live iff not empty; Key()/Get() mirror the X360 sentinel-guarded reads.
            bool IsValid() const { return !IsEmpty(); }
            Collection* Get() const { return IsValid() ? mPtr : NULL; }
            u64 Key() const { return IsValid() ? mKey : 0; }
            u32 MaxSearch() const { return mMax; }
            // vechashmap.h:359: the free sentinel is the bucket's own address.
            void Invalidate()
            {
                mKey = 0;
                mPtr = reinterpret_cast<Collection*>(this); // ARTIST 0x82806C04
            }
            // vechashmap.h:363 .. :365.
            void ResetSearchLength(u32 luSearchLen) { mMax = luSearchLen; }
            void SetSearchLength(u32 luSearchLen) { mMax = mMax > luSearchLen ? mMax : luSearchLen; }
            void Move(Node& lrSrc)
            {
                mKey = lrSrc.mKey;
                mPtr = lrSrc.mPtr;
                lrSrc.Invalidate();
            }
        };

        // X360 0x828088D0 -- public add: InternalAdd, then grow-and-rebuild if the worst
        // probe run now exceeds 96.
        bool Add(u64 luKey, Collection* lpPtr);
        u64 GetKeyAtIndex(u32 luIndex) const;

        __forceinline bool ValidIndex(u32 luIndex) const
        {
            return luIndex < mTableSize && mTable[luIndex].IsValid();
        }
        u32 GetNextValidIndex(u32 luIndex) const
        {
            return NextVecHashMapIndex(mTable, mTableSize, luIndex);
        }

        // X360 0x82806210 -- open-addressing lookup; returns the bucket index or
        // mTableSize when absent.
        u32 FindIndex(u64 luKey) const;

        // X360 0x82806828 -- (re)allocate the bucket array and re-home every live entry,
        // growing by one bucket per pass until the worst run drops to 96 or below.
        // luNewSize == 0 is the release path.
        void RebuildTable(u32 luNewSize);

        // X360 0x828066F0 -- clear this (freshly-allocated) table to all-empty, then
        // re-insert every live entry of the old table; optionally free the old array.
        void CopyFromOldTable(Node* lpOldTable, u32 luOldSize, bool lbFreeOld);

        // X360 0x8280DBA8 -- destroy every live collection the table holds, release the
        // bucket array unless it is a fixed allocation, then zero the counts.
        void Clear();

        // Find(key) -- resolve the slot via FindIndex and return the stored collection,
        // or NULL when the key is absent. Real X360 symbol in its own ledger TU
        // (declaration-only here); Attrib::Class::GetCollectionWithDefault calls it.
        Collection* Find(u64 luKey) const;

        // X360 0x82808980 -- RemoveIndex(index): vacate the bucket at luIndex (running
        // UpdateSearchLength to preserve the probe-run invariant) and return the
        // collection that was removed, or NULL when the index does not name a live
        // bucket. Body: vechashmap.cpp (landed 2026-09-03 with
        // Attrib::Collection::~Collection); Attrib::Class::RemoveCollection calls it.
        Collection* RemoveIndex(u32 luIndex);

    private:
        // X360 0x82806570 -- open-addressing insert of (luKey -> lpPtr) with linear probing.
        bool InternalAdd(u64 luKey, Collection* lpPtr);

        // X360 0x82806A28 -- table-invariant maintenance after a remove vacates a slot.
        u32 UpdateSearchLength(u32 luTargetIndex, u32 luFreeIndex);

        Node* mTable;          // +0x00
        u16   mTableSize;      // +0x04
        u16   mNumEntries;     // +0x06
        u16   mFixedAlloc;     // +0x08
        u16   mWorstCollision; // +0x0A
    };

    // Pin the pointer-free layout facts (X360-attested field offsets); see the note on
    // the <0,16> Node above -- the X360 node is 16 bytes (32-bit mPtr), so we pin the
    // width-stable offsets rather than the host sizeof.
    CGS_STATIC_ASSERT((offsetof(CollectionHashMap::Node, mKey) == 0),
                  "CollectionHashMap Node mKey must sit at +0 (X360 std/ld doubleword)");
    CGS_STATIC_ASSERT((offsetof(CollectionHashMap::Node, mPtr) == 8),
                  "CollectionHashMap Node mPtr must sit at +8 (X360 self-pointer sentinel slot)");

    // -------------------------------------------------------------------------
    // Attrib::Class -- the two collection-table wrappers off the X360 spine.
    // -------------------------------------------------------------------------
    // A Class is the {key, privates} handle onto an Attrib::ClassPrivate. The two
    // ledger functions homed here both drive the class's collection table
    // (ClassPrivate::mCollections == the VecHashMap<...Collection...,true,96u>
    // instantiation, reached at mpPrivates+0x1C). Only these two members are attested
    // as real X360 functions off this spine; the rest of the Class API is inlined away
    // at its call sites, so -- like the sibling attribinstance.h reconstruction -- this
    // is the minimal layout the recovered bodies need rather than the full SDK class.
    //
    // Layout by X360 byte offset (attribclassprivate.h agrees: mKey@+0, mpPrivates@+8):
    //   +0x00  mKey        : Attrib::Key  (class key)
    //   +0x08  mpPrivates  : ClassPrivate*  (owns mCollections @ +0x1C)
    class ClassPrivate;
    class Definition;

    class Class
    {
    public:
        struct TablePolicy
        {
            static void* Alloc(size_t lnBytes);
            static void Free(void* lpBlock, size_t lnBytes);
            static unsigned int GrowRequest(unsigned int luEntries, bool lbCollisionOverrun);
            // attribprivate.h:159 / :160: the class tables hash on the low word of the key.
            static unsigned int KeyIndex(u64 luKey, unsigned int luTableSize, unsigned int)
            {
                return static_cast<unsigned int>(luKey) % luTableSize;
            }
            static unsigned int WrapIndex(unsigned int luIndex, unsigned int luTableSize, unsigned int)
            {
                return luIndex % luTableSize;
            }
        };

        // DWARF attribsys.h:594; ARTIST 82802F30 loads the full key.
        u64 GetKey() const { return mKey; }

        // @ 0x82807DD0 -- look up the collection stored under luKey; when the key is
        // absent, fall back to the class's default collection (the on-spine literal
        // default key). Returns NULL only when neither is present.
        Collection* GetCollectionWithDefault(u64 luKey) const;

        // The plain collection-table lookup with NO default fallback -- the Attrib::Class::Ta
        // call site of Attrib::RefSpec::GetCollection / Attrib::FindCollection (X360 asm:
        // addi r3, mpPrivates, 0x1C; bl <table Find>). Returns the collection stored under
        // luKey in this class's table (ClassPrivate::mCollections), or NULL when the key is
        // absent. Defined alongside the ClassPrivate layout.
        Collection* GetCollection(u64 luKey) const;

        // DWARF attribsys.h:604 / :605: the collection key walk the export policies use (bodies: attribclassprivate.h).
        u64 GetFirstCollection() const;
        u64 GetNextCollection(u64 luKey) const;

        // DWARF attribsys.h:596 .. :599: the definition table (bodies: attribclassprivate.h).
        const Definition* GetDefinition(u64 luKey) const;
        unsigned int GetNumDefinitions() const;
        u64 GetFirstDefinition() const;
        u64 GetNextDefinition(u64 luKey) const;

        // @ 0x8280ADD8 -- remove lpCollection (located by its own 64-bit key at
        // collection+0x10) from this class's collection table. Returns true iff a live
        // bucket was actually vacated.
        bool RemoveCollection(Collection* lpCollection);

        // The console's `lwz r10, 8(class)` read of the ClassPrivate block, by name
        // (HashMap::Remove @0x82807B4C inherited-payload arm; Collection::Clear phase 2).
        ClassPrivate* GetPrivates() const { return mpPrivates; }

        // DWARF attribsys.h:628 (body attribclass.cpp:123): destroy the private implementation.
        void Delete() const;

        // DWARF attribclass.cpp:31 (body beside ClassPrivate, attribclassprivate.h).
        bool IsReferenced() const;

    protected:
        Class(u64 luKey, ClassPrivate* lpPrivates)
            : mKey(luKey), mpPrivates(lpPrivates) {}

    private:
        // The class's default-collection key, materialised as a literal immediate in the X360 asm
        // (0x82807DF8-E10): r4 low = ori(lis 0x2D7D, 0x2152) = 0x2D7D2152; then insrdi r4,r10,32,0
        // inserts r10's low dword 0xD7EDBD36 into r4's HIGH half -> 0xD7EDBD36_2D7D2152.
        static const u64 KU_DEFAULT_COLLECTION_KEY = 0xD7EDBD362D7D2152ull;

        // ClassPrivate::mCollections (X360 mpPrivates+0x1C; reached through the
        // real named member now the x64 ClassPrivate layout is committed --
        // body in vechashmap.cpp, which can see attribclassprivate.h).
        CollectionHashMap* GetCollectionTable() const;

        u64   mKey;        // +0x00  class key (u64 hash -- the ClassPrivate ctor
                           //         @0x8280EC80 ld/std's the serialised base)
        ClassPrivate* mpPrivates;  // +0x08  owns the layout and collection table
    };
}

// vechashmap.h:162: the destructor clears the table.
inline VecHashMap_Attrib_Class_TablePolicy_0_16::~VecHashMap_Attrib_Class_TablePolicy_0_16()
{
    Clear();
}

// vechashmap.h:173: this instance's bMultiKey / owner template argument is `false`, so the per-entry delete walk
// (DWARF local `i`, vechashmap.h:177) is not compiled in: ARTIST's expansion in the DatabasePrivate destructor
// (0x8280C9F4..0x8280CA38) tests mFixedAlloc, frees the bucket array through Class::TablePolicy::Free(table,
// size << 4) unless it is a fixed allocation, then zeroes the table pointer, size, entry count and worst run.
inline void VecHashMap_Attrib_Class_TablePolicy_0_16::Clear()
{
    if (muFixedAlloc == 0)
    {
        if (mpTable != NULL)
            Attrib::Class::TablePolicy::Free(mpTable, sizeof(Node) * muTableSize);
        mpTable = NULL;
        muTableSize = 0;
    }

    muNumEntries = 0;
    muWorstCollision = 0;
}

#undef CGS_ARTIST_FILE_VECHASHMAP_H
