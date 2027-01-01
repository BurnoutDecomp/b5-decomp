// SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribarray.h
#pragma once

// AttribSys runtime -- Attrib::Array, the variable-length attribute-array header that
// prefixes an inline element block inside a live attribute-data layout.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (AttribSys v1.2.1.2). The Array header is a
// small (8-byte) descriptor immediately followed by its element data in the same
// allocation. Its four u16 fields were recovered store-for-store from the four ledger-
// attested bodies:
//   Destroy      @ 0x828093A0  (block-size + census free of the whole Array allocation)
//   GetData      @ 0x82804558  (element accessor; inline value vs dereferenced pointer)
//   GetTypeDesc  @ 0x828078B8  (schema TypeDesc lookup from the attribute database)
//   ~Array       @ 0x82807948  (per-element release via the schema type handler)
//
// Field roles (u16 each, byte offsets literal -- base is byte-addressed in the asm):
//   +0x0 muNumElementsHeader : element count used to size the allocation
//                              (muNumElementsHeader * elementSize inline data bytes).
//   +0x2 muNumElements       : live element count for bounds/iteration.
//   +0x4 muElementSize       : bytes per element; 0 marks a reference/pointer array
//                              (4-byte pointer slots) that needs type-handler teardown.
//   +0x6 muTypeInfo          : packed schema info -- low 15 bits (& 0x7FFF) are the
//                              indexed-type id; ((v >> 12) & 0xFFFF8) is the aligned
//                              byte offset from the header to the inline data region.
//
// The data region begins at this + ((muTypeInfo >> 12) & 0xFFFF8) + 8.
#include "types.hpp"

namespace Attrib
{
    // The per-element handler AttribSys reference arrays dispatch through. DWARF
    // (references/DecFIGS/dwarfdump/.../attribsys.h:3689) attests the vtable. In v1.2.1.2 a virtual
    // destructor precedes the four handler virtuals; ~Array invokes the slot at byte offset 0x10,
    // which with the destructor at slot 0 is Release(void*), the reference-element releaser.
    class ITypeHandler
    {
    public:
        virtual ~ITypeHandler();                // vtbl +0x00
        virtual void* Retain(void* lpObj) = 0;  // vtbl +0x04
        virtual void* Clone(void* lpObj) = 0;   // vtbl +0x08
        virtual void  Clean(void* lpObj) = 0;   // vtbl +0x0C
        virtual void  Release(void* lpObj) = 0; // vtbl +0x10  (~Array's per-element call)
    };

    // AttribSys schema type descriptor. DWARF (attribsys.h:521) names the fields
    // mType/mName/mSize/mIndex/mHandler. ~Array (v1.2.1.2) reads the handler at TypeDesc+0x14 (asm
    // lwz r28,0x14) -- one dword past where the five 4-byte fields would end, so a 4-byte reserved
    // slot precedes mHandler in this XEX's layout. The handler offset is the X360-attested value;
    // only mHandler is touched by this batch (the rest is recorded for future TypeDesc TUs).
    // CORRECTED (attrib-sdk wave 2026-07-27): the earlier model split the type key into {u32 mType,
    // u32 mReserved10} -- the "reserved" slot was the other half of the 64-BIT type key (DWARF
    // attribsys.h:702 members :724-728: mType is Attribute::Type == the hash64 of the reflection
    // type name; the schema Definition mType fields carry the same full-width values). X360 layout
    // {u64 mType @0, mName @8, mSize @12, mIndex @16, mHandler @20} -- the attested +0x14 handler
    // offset is unchanged.
    struct TypeDesc
    {
        u64           mType;     // +0x00  64-bit type key (hash64 of the type name)
        const char*   mName;     // +0x08
        u32           mSize;     // +0x0C
        u32           mIndex;    // +0x10  (mCompiledTypes slot)
        ITypeHandler* mHandler;  // +0x14 : per-element release handler (may be null)

        // DWARF attribsys.h:708 `TypeDesc(const TypeDesc&)` (_compile/CgsAttribSysUnity.cpp:2274): written member by
        // member; ARTIST's node copy in DoCreateNode (0x82809108) is `ld/std` for mType and four word copies
        // (0x8280916C..0x82809190), where the implicit copy of this 24-byte struct is three doubleword copies.
        TypeDesc(const TypeDesc& lrSrc)
            : mType(lrSrc.mType), mName(lrSrc.mName), mSize(lrSrc.mSize), mIndex(lrSrc.mIndex), mHandler(lrSrc.mHandler) {}

        // The eastl::set<TypeDesc> ordering (less<TypeDesc>) keys on the type id.
        bool operator<(const TypeDesc& lrOther) const { return mType < lrOther.mType; }

        // DWARF attribsys.h:715 (header-inline; the policy loops read the handler through it).
        ITypeHandler* GetHandler() const { return mHandler; }

        // DWARF attribsys.h:714 (header-inline; the load constructor stamps it into each array header).
        u16 GetIndex() const { return static_cast<u16>(mIndex); }

        // DWARF attribsys.h:713 (header-inline).
        unsigned int GetSize() const { return mSize; }

        // The GENERATED type-handler registry (GameSource/AttribSys/Generated/codegen.cpp):
        //   Lookup     @0x821F00E8 -- binary search of the generated key table; returns the
        //                             handler object for a type key, or NULL (most types have none).
        //   NameToType @0x821F0150 -- hash64 of a type name.
        // The ARTIST image registers exactly ONE type: "Attrib::RefSpec" -> the RefSpec handler
        // (retain / clone / clean / release of the cached collection reference).
        static ITypeHandler* Lookup(u64 luType);
        static u64           NameToType(const char* lpcName);

    private:
        // DWARF attribsys.h:720 `TypeDesc(Attribute::Type)` (private; _compile/CgsAttribSysUnity.cpp:1214), used by
        // Database::GetTypeDesc: the lookup key with no name, size or index and the generated handler for the key
        // (ARTIST 0x82808128..0x82808150: the stores of zero, then TypeDesc::Lookup 0x821F00E8 into +0x14).
        friend class Database;
        friend struct DatabasePrivate;   // the registry constructor builds the NULL type and one row per schema type
        explicit TypeDesc(u64 luType)
            : mType(luType), mName(0), mSize(0), mIndex(0), mHandler(Lookup(luType)) {}

        // DWARF attribsys.h:721 `TypeDesc()` (private; _compile/CgsAttribSysUnity.cpp:4792, called from the
        // DatabasePrivate constructor for the NULL type): the empty name, size 0, index 0, no handler
        // (ARTIST 0x8280C73C..0x8280C754 stores the zero key, the "" literal 0x820046A7 and three zero words).
        TypeDesc()
            : mType(0), mName(""), mSize(0), mIndex(0), mHandler(0) {}

        // DWARF attribsys.h:722 `TypeDesc(const char*, unsigned int, unsigned int)` (private; the schema rows built in
        // the DatabasePrivate constructor's loop): the key is NameToType of the name (static, attribsys.h:705) and
        // the handler is Lookup of the key (static, :706); ARTIST 0x8280C7E0..0x8280C7F4 calls NameToType, stores the
        // name, size and index, then calls Lookup.
        TypeDesc(const char* lpcName, unsigned int luSize, unsigned int luIndex)
            : mType(NameToType(lpcName)), mName(lpcName), mSize(luSize), mIndex(luIndex), mHandler(Lookup(mType)) {}
    };

    // The variable-length attribute-array header. 8-byte descriptor followed inline by
    // its element data in the same allocation.
    class Array
    {
    public:
        // Destroy @ 0x828093A0 -- element teardown + census free of the whole block.
        // Static (the X360 body takes the Array* by register and frees it wholesale).
        static void Destroy(Array* lpArray);   // DWARF attribhashmap.h:78 declares it void (ARTIST leaves r3 alone)

        // GetData @ 0x82804558 -- pointer to element luIndex's value (null if OOR).
        void* GetData(unsigned int luIndex) const;

        // GetTypeDesc @ 0x828078B8 -- resolve this Array's schema TypeDesc.
        const TypeDesc& GetTypeDesc() const;

        // ~Array @ 0x82807948 -- release reference-type elements via the type handler.
        ~Array();

        // DWARF Array::SetTypeIndex(uint16_t typeIndex) (_compile/CgsAttribSysUnity.cpp:4278, header-inline): the
        // low 15 bits of muTypeInfo hold the schema type index, the top bit is kept (ARTIST 0x82809C84..0x82809C94:
        // `lhz ; rlwinm 0,0,16 ; or ; sth`).
        void SetTypeIndex(u16 typeIndex) { muTypeInfo = static_cast<u16>((muTypeInfo & 0x8000u) | typeIndex); }

        // DWARF attribhashmap.h:43 / :44 / :69 / :74 / :75. The top bit of the type word asks for 8 bytes of padding.
        unsigned int GetCount() const { return muNumElements; }
        bool IsReferences() const { return muElementSize == 0; }
        unsigned int GetPad() const { return (muTypeInfo & 0x8000u) >> 12; }
        u8* BasePointer() const { return reinterpret_cast<u8*>(const_cast<Array*>(this)) + sizeof(Array) + GetPad(); }
        void* Data(unsigned int luIndex) const { return BasePointer() + luIndex * muElementSize; }

        u16 muNumElementsHeader;   // +0x0
        u16 muNumElements;         // +0x2
        u16 muElementSize;         // +0x4
        u16 muTypeInfo;            // +0x6
    };

    // DWARF attribhashmap.h:92; ARTIST keeps the copy 0x82804558. An array of references holds four-byte pointers.
    inline void* Array::GetData(unsigned int luIndex) const
    {
        if (luIndex < GetCount())
        {
            if (IsReferences())
                return *reinterpret_cast<void**>(BasePointer() + luIndex * sizeof(void*));
            return Data(luIndex);
        }
        return NULL;
    }

    CGS_STATIC_ASSERT((sizeof(Array) == 8), "Attrib::Array header must be 8 bytes");
}
