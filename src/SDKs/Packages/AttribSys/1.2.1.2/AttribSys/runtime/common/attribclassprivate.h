#pragma once

// AttribSys runtime -- Attrib::ClassPrivate, the private implementation object behind
// an attribute Attrib::Class.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (AttribSys v1.2.1.2) + the DecFIGS DWARF
// (attribprivate.h:297 `struct Attrib::ClassPrivate : public Class`, members :344-351).
// The three ledger-attested bodies live in attribclassprivate.cpp:
//   Attrib::ClassPrivate::ClassPrivate  @ 0x8280EC80  (ClassLoadData&, Vault*)
//   Attrib::ClassPrivate::Release       @ 0x8280C370
//   Attrib::ClassPrivate::~ClassPrivate @ 0x8280F4D8
//
// X360 layout (ctor stores): Class base {mKey u64 @+0, mpPrivates @+8}, then
// mLayoutTable @+16 (the 12-byte X360 Attrib::HashMap), mCollections @+28 (the
// 12-byte VecHashMap header), mLayoutSize u16 @+40, mNumDefinitions u16 @+42,
// mpDefinitions @+44, mpSource @+48, mStaticData @+52 (X360 sizeof == 56, the
// ClassExportPolicy::Initialize Alloc). This is the x64 semantic-parity model:
// named members, widened pointers (the earlier raw-byte-offset body writes are
// retired -- on x64 they overlapped once pointers widened).

#include "types.hpp"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsys.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribhashmap.h"  // Attrib::HashMap (mLayoutTable)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/vechashmap.h"            // Attrib::CollectionHashMap (mCollections)
#include "SDKs/EATech/include/EASTL/algorithm.h"                                      // eastl::lower_bound (the definition search, ARTIST 0x82808E68)

namespace Attrib
{
    class Vault;   // AttribSys resource vault (owns the loaded class data; +16 = live refcount).
    struct DatabasePrivate;

    // The serialised Attrib::Definition record (DWARF attribsys.h:336 / :543, members
    // :575-581 private, accessors :545-557; 24-byte stride). Verified field-for-field
    // against the schema bin (sorted u64 keys; mType == hash64 of the EA::Reflection/Attrib
    // type name; offsets bounded by the class layout size; alignment stored as log2).
    // ARTIST's symbol for the search is `lower_bound<Definition const *,Definition>`
    // (0x82808E68: ??$lower_bound@PBVDefinition@Attrib@@V12@@...), so the type is a class.
    class Definition
    {
    public:
        u64 GetKey() const { return mKey; }                       // attribsys.h:545
        u64 GetType() const { return mType; }                     // attribsys.h:546
        unsigned int GetSize() const { return mSize; }            // attribsys.h:547
        unsigned int GetMaxCount() const { return mMaxCount; }    // attribsys.h:549
        unsigned int GetOffset() const { return mOffset; }        // attribsys.h:550
        bool IsArray() const { return GetFlag(0x1); }             // attribsys.h:552
        bool InLayout() const { return GetFlag(0x2); }            // attribsys.h:553
        bool IsStatic() const { return GetFlag(0x10); }           // attribsys.h:555

        // attribsys.h:557: key order (the definition lower_bound).
        bool operator<(const Definition& lrOther) const { return mKey < lrOther.mKey; }

    private:
        friend class Class;   // Class::GetDefinition / GetNextDefinition build the search key (attribsys.h:572)
        friend class ClassPrivate;   // the ClassPrivate constructor walks the raw records (attribprivate.h:313 .. :319)
        friend struct Collection;    // Collection::Clean tests the flag bits of the class's records directly

        // attribsys.h:572 `Definition(Attribute::Key)`: only the key is stored (ARTIST's search copy on the stack
        // holds the one doubleword, 0x8280B510).
        explicit Definition(u64 luKey) : mKey(luKey) {}
        bool GetFlag(unsigned int luMask) const { return (mFlags & luMask) != 0; }   // attribsys.h:573

        u64 mKey;         // +0x00  attribute key (hash64; lower_bound compare @0x82808E68)    attribsys.h:575
        u64 mType;        // +0x08  type key (hash64 of the type name)                         attribsys.h:576
        u16 mOffset;      // +0x10  offset in the class layout / static block                  attribsys.h:577
        u16 mSize;        // +0x12  element byte size                                          attribsys.h:578
        u16 mMaxCount;    // +0x14  element count (1 for scalars)                              attribsys.h:579
        u8  mFlags;       // +0x16  bit0 array / bit1 laid-out / bit3 (see the ClassPrivate constructor) / bit4 static   attribsys.h:580
        u8  mAlignment;   // +0x17  log2 alignment                                             attribsys.h:581
    };

    // The serialised ClassLoadData record (DWARF attribprivate.h:194, members
    // :196-204; 40 serialised bytes -- the `>= 0x28` guard in
    // ClassExportPolicy::Initialize @0x8280EE38). mDefinitions/mStaticData are
    // 4-byte pointer SLOTS the vault PtrN fixups resolve into the schema bin
    // (the committed serialised-resource PointerFromU32 convention).
    struct ClassLoadData
    {
        u64 mClass;              // +0x00  class key (hash64 of the class name)
        u32 mCollectionReserve;  // +0x08  collection-table Rebuild seed
        u32 mNumDefinitions;     // +0x0C
        u32 mDefinitions;        // +0x10  Definition[] slot (fixed up)
        u32 mStaticSize;         // +0x14
        u32 mStaticData;         // +0x18  static block slot (fixed up)
        u32 mLayoutSize;         // +0x1C
        u16 mLayoutKeyShift;     // +0x20  layout HashMap key shift
        u16 mLayoutCount;        // +0x22  layout HashMap seed count
        u32 mPad;                // +0x24  (40-byte serialised stride)

        const Definition* GetDefinitions() const
        {
            return reinterpret_cast<const Definition*>(
                static_cast<uintptr_t>(mDefinitions));
        }
        const void* GetStaticData() const
        {
            return reinterpret_cast<const void*>(static_cast<uintptr_t>(mStaticData));
        }
    };

    // Attrib::ClassStaticDesc (DWARF attribprivate.h:139) -- one generated
    // static-class descriptor {key, the generated static struct, its size}.
    // GetStatic searches the generated table (GameSource/AttribSys/Generated/codegen.cpp:113 / :120): the shipped
    // table is empty, so ARTIST's body is `li r3,0 ; blr` (0x827E2F38, folded with the other `return 0` bodies) and
    // its three callers (PrepareToClean 0x8280B4D8, Initialize 0x8280EEDC, RetrieveAttribDbDataPointer) call it out of line.
    // The key is the 64-bit Attribute::Key (DWARF attribsys.h:118; ARTIST's `ld r3,0(...)` before the call), which
    // puts mStruct at +8 and mSize at +0xC (ARTIST Initialize 0x8280EEEC / 0x8280EF04).
    struct ClassStaticDesc
    {
        u64              mKey;     // attribprivate.h:140
        void*            mStruct;  // attribprivate.h:141
        unsigned int     mSize;    // attribprivate.h:142

        static const ClassStaticDesc* GetTable(unsigned int& lruCount);  // attribprivate.h:143
        static const ClassStaticDesc* GetStatic(u64 luKey);              // attribprivate.h:144
    };

    // Attrib::Class (DWARF: the {key, privates} handle; the ClassPrivate ctor
    // copies the 8-byte serialised base then re-points mpPrivates at itself).
    // The full Class API is inlined away on the X360 spine; the committed
    // collection-table wrappers live in vechashmap.h's Attrib::Class.
    //
    // Attrib::ClassPrivate : public Class (DWARF attribprivate.h:297).
    class ClassPrivate : public Class
    {
    public:
        ClassPrivate(const ClassLoadData& lrLoad, Vault* lpSource); // @ 0x8280EC80
        ~ClassPrivate();                                            // @ 0x8280F4D8
        void Release() const;                                       // @ 0x8280C370
        unsigned int GetRefs() const { return mLayoutTable.GetRefs(); }     // DWARF attribprivate.h:336
        Vault* GetSource() const { return mSource; }                        // DWARF attribprivate.h:338
        bool IsReferenced() const { return mLayoutTable.IsReferenced(); }  // DWARF attribprivate.h:337

        // DWARF attribprivate.h:299: the 56-byte block comes from and returns to the package allocator.
        static void* operator new(size_t lnBytes) { return Attrib::Alloc(lnBytes, NULL); }
        static void  operator delete(void* lpBlock, size_t lnBytes) { Attrib::Free(lpBlock, lnBytes, NULL); }
        static void* operator new(size_t, void* lpPlacement) { return lpPlacement; }
        static void  operator delete(void*, void*) {}

        // ---- ClassPrivate members (DWARF attribprivate.h:344-351) ----
        HashMap           mLayoutTable;     // X360 +16  (layout attribute table)
        CollectionHashMap mCollections;     // X360 +28  (key -> Collection*)
        u16               mLayoutSize;      // X360 +40
        u16               mNumDefinitions;  // X360 +42
        const Definition* mDefinitions;     // X360 +44  (points into the schema bin)
        Vault*            mSource;          // X360 +48
        void*             mStaticData;      // X360 +52  (DWARF :351; untouched by the ctor)
    };

    // DWARF attribprivate.h:383 / :386: the key cursor over a registered table (ARTIST holds a standalone instance per
    // map: 0x82803CC0 HashMap, 0x82808ED8 CollectionHashMap, 0x82808F60 ClassTable). It takes the table's own key accessor.
    template<class Map>
    inline u64 ScanForValidKey(const Map& lrMap, u32 luIndex)
    {
        luIndex = lrMap.GetNextValidIndex(luIndex);
        if (lrMap.ValidIndex(luIndex))
            return lrMap.GetKeyAtIndex(luIndex);
        return 0;
    }

    // ARTIST inlines the simple class lookup into the two RefSpec call paths.
    inline Collection* Class::GetCollection(u64 luKey) const
    {
        return GetPrivates()->mCollections.Find(luKey);
    }

    // DWARF attribsys.h:604 / :605. ARTIST's policy loops (ClassExportPolicy / CollectionExportPolicy AnyReferences,
    // PrepareToClean, PrepareToDeinitialize) take the first key through ScanForValidKey 0x82808ED8 and the next key
    // inline: FindIndex (call 0x82806210), the in-range / live test, then the same ScanForValidKey body expanded
    // (the GetNextValidIndex loop, the live test again, GetKeyAtIndex call 0x82807380; CollectionExportPolicy::
    // AnyReferences 0x8280B8A0..0x8280BA0C, which reloads the table's count and pointer there). ARTIST keeps no
    // standalone GetNextCollection. DWARF attribclass.cpp:99 lists `index` in a block with FindIndex / ValidIndex.
    inline u64 Class::GetFirstCollection() const
    {
        return ScanForValidKey(GetPrivates()->mCollections, 0xFFFFFFFFu);
    }
    inline u64 Class::GetNextCollection(u64 luKey) const
    {
        u32 luIndex = GetPrivates()->mCollections.FindIndex(luKey);
        if (GetPrivates()->mCollections.ValidIndex(luIndex))
            return ScanForValidKey(GetPrivates()->mCollections, luIndex);
        return 0;
    }

    // DWARF attribsys.h:596 .. :599 (header-inline: ARTIST has no standalone copy and its policy loops expand them;
    // the PS3 bodies are 0xAE99F4 / 0xAE9A14 / 0xAE9B38). The definition table is sorted by key, so the search is
    // eastl::lower_bound over the 24-byte records (ARTIST keeps ONE out-of-line instance, 0x82808E68, called with a
    // stack copy that holds only the key), GetDefinition clamps the result to the table's end and GetNextDefinition
    // steps the raw result by one.
    inline unsigned int Class::GetNumDefinitions() const
    {
        return GetPrivates()->mNumDefinitions;
    }
    inline u64 Class::GetFirstDefinition() const
    {
        if (GetNumDefinitions() != 0)
            return GetPrivates()->mDefinitions->GetKey();
        return 0;
    }
    inline const Definition* Class::GetDefinition(u64 luKey) const
    {
        const Definition* lpBegin = GetPrivates()->mDefinitions;
        const Definition* lpEnd = lpBegin + GetPrivates()->mNumDefinitions;
        const Definition* lpFound = eastl::lower_bound(lpBegin, lpEnd, Definition(luKey));
        return (lpFound < lpEnd) ? lpFound : NULL;
    }
    // DWARF attribclass.cpp:61, locals b :64, e :65, result :66, index :67.
    inline u64 Class::GetNextDefinition(u64 luKey) const
    {
        const Definition* b = GetPrivates()->mDefinitions;
        const Definition* e = GetPrivates()->mDefinitions + GetPrivates()->mNumDefinitions;
        const Definition* result = eastl::lower_bound(b, e, Definition(luKey));
        unsigned int index = static_cast<unsigned int>(result - b) + 1;
        if (index < GetNumDefinitions())
            return GetPrivates()->mDefinitions[index].GetKey();
        return 0;
    }

    CGS_STATIC_ASSERT(sizeof(Class) == 16, "ARTIST Class base size");
    CGS_STATIC_ASSERT(sizeof(ClassPrivate) == 56, "ARTIST ClassPrivate size");
}
