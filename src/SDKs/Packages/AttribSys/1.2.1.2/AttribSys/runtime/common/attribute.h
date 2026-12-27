#pragma once

// AttribSys runtime — Attrib::Attribute, a lightweight cursor onto one attribute of a
// live Attrib::Instance. It records the owning instance, the collection the value was
// resolved from, the schema Node that describes it, and a cached pointer to the value
// data.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (AttribSys v1.2.1.2). Layout recovered from
// the ctor @ 0x82805AF0 (4 words: instance/collection/node/data) and IsInherited
// @ 0x82803600. The rich generated-class accessor API is inlined away on
// X360, so only the ledger-attested out-of-line bodies are declared here; the rest of the
// accessor surface (GetKey/GetType/GetSize/...) lives in its own slices. Reuses the
// committed Attrib::Instance / Attrib::Collection layouts (attribinstance.h).
#include "types.hpp"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribarray.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabaseprivate.h" // Database::GetIndexedTypeDesc (Node::GetTypeDesc)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribclassprivate.h" // ClassPrivate::mStaticData, Class::GetPrivates (Node::GetPointer's body)

namespace Attrib
{
    class Array;

    // Schema node describing a single attribute (key, type, layout slot). Only the bits
    // the recovered bodies touch are modelled: a flags byte at +0xF whose 0x2 bit marks
    // a node with no instance-resolved pointer and whose 0x10 bit marks a forced-local
    // (non-inheritable) attribute. GetPointer resolves the node's value pointer within an
    // instance's attribute-data block (its body lives in the Node slice / SDK).
    // ⚠️⚠️ THIS STRUCT AND Attrib::HashMap::Node ARE THE SAME CONSOLE TYPE, and they must
    // stay byte-identical on the host. Attrib::Collection::GetNode hands a
    // HashMap::Bucket* straight back as an Attrib::Node* (`reinterpret_cast`), which is
    // free on the console (both were 16 bytes) and was WRONG here from 2026-07-27 until
    // 2026-08-01: HashMap::Node's payload slot is a machine word, so on x64 it is 8 bytes
    // and pushes mTypeIndex/mMax/muFlags from +0x0C/+0x0E/+0x0F to +0x10/+0x12/+0x13 --
    // while this struct still declared a u32 payload and read muFlags at +0x0F, i.e. the
    // TOP BYTE OF THE PAYLOAD POINTER. Measured live: HashMap flags byte 0x80 (occupied),
    // this struct's muFlags 0. Every generated Num_<array>() therefore reported ZERO
    // elements -- Attribute::GetLength -> Node::GetCount bails on `(muFlags & 0x80) == 0`.
    // That was invisible until DirectorResourceManager::Prepare landed and asked 37 shot
    // groups for their ShotList length. attribute_embed_check.cpp now cross-asserts the two
    // layouts against each other; do NOT re-pin either to a console byte literal.
    struct Node
    {
        u64 mKey;          // +0x00  attribute key (8 bytes)
        // The payload slot. Console: 4 bytes. Host: a MACHINE WORD, because the collection
        // loader and the class/collection registries store real host pointers here
        // (attribdatabase.cpp `lpNode->mpValue = *lppValue`, attribhashmap.cpp's free-bucket
        // self-pointer sentinel). The u32 view is the byte offset a laid-out / inherited
        // node carries; the pointer view is the plain-pointer case.
        union
        {
            void* mpValue; // +0x08  plain pointer payload / inline value word
            u32   muValue; // +0x08  laid-out / inherited data-area byte offset (low word)
        };
        u16 mTypeIndex;    // console +0x0C / host +0x10  attribute type index
        u8  mMax;          // console +0x0E / host +0x12  cached probe-run length (bucket role)
        u8  muFlags;       // console +0x0F / host +0x13
                           //       : bit1(0x2)=array, bit4(0x10)=laid-out/local,
                           //         bit5(0x20)=inherited, bit6(0x40)=value stored INLINE
                           //         in the node (GetPointer @0x828045B0 tests 0x40 first
                           //         and returns `this + 8`), bit7(0x80)=occupied

        // Node @ 0x82809430 -- placement-construct a node/bucket for (key, type, value).
        // The one DEFINITION lives on the HashMap::Node spelling of this same type
        // (attribhashmap.cpp), which takes the 64-bit TYPE KEY and resolves the index
        // itself. Nothing ever defined this (u16 index) spelling, so it is retired rather
        // than left as a second declaration of a function that does not exist.

        // Default construct -- leaves the node uninitialised (the embed check builds one on
        // the stack).
        Node() {}

        // DWARF attribhashmap.h:243 (private) and :278..:287: every flag is read through GetFlag.
        bool GetFlag(unsigned int luMask) const { return (muFlags & luMask) != 0; }
        bool RequiresRelease() const { return GetFlag(0x1u); }
        bool IsArray() const { return GetFlag(0x2u); }
        bool IsInherited() const { return GetFlag(0x20u); }
        bool IsLaidOut() const { return GetFlag(0x10u); }
        bool IsByValue() const { return GetFlag(0x40u); }
        bool IsValid() const { return GetFlag(0x80u); }

        // GetPointer(layout, collection) @ 0x828045B0 — resolve this node's value pointer.
        // Four cases, in the order the X360 tests them: the value stored INLINE in the node
        // (0x40 -> `this + 8`); a laid-out node (0x10 -> lpLayout + muValue); an inherited
        // node (0x20 -> the owning class's static data area + muValue); otherwise muValue is
        // itself the pointer. RECOVERED 2026-07-31 from the IDA database -- the function is
        // absent from the JSON export set (it sits between Array::GetData and Node::GetCount,
        // both of which ARE exported).
        //
        // ⚠️ There used to be a one-argument `GetPointer(void*)` declared beside this, with a
        // __debugbreak() body in attribute.cpp. It was a FORK, not an overload: both of the
        // X360 call sites (Collection::GetData @0x828050A8, Attribute::Attribute @0x82805B38)
        // stage a collection in r5, and the 0x20 branch dereferences it. Retired.
        void* GetPointer(void* lpLayout, const Collection* lpCollection) const;
        Array* GetArray(void* lpLayout, const Collection* lpCollection) const;

        // GetCount(layout, collection) @ 0x82804610 — element count of this node's value.
        // Drives Attribute::GetLength. Unoccupied node (no 0x80 bit) -> 0; non-array -> 1;
        // otherwise the Array header's muNumElements, located exactly as GetPointer locates
        // the value. (DWARF attribhashmap.h:326.)
        unsigned int GetCount(void* lpLayout, const Collection* lpCollection) const;

        // GetTypeDesc @ 0x828079E8 — resolve this node's schema TypeDesc from the
        // attribute database by its mTypeIndex (clamped to 0 when out of range, then read
        // through the bounds-checked by-index type vector). Body: attribute.cpp (landed
        // 2026-09-03); Collection::Clear's inherited-attribute teardown is its live caller.
        const TypeDesc& GetTypeDesc() const;
    };

    // Cursor onto one attribute of a live instance. 16 bytes: instance, collection, node,
    // cached value pointer.
    class Attribute
    {
    public:
        Attribute() : mpInstance(0), mpCollection(0), mpNode(0), mpData(0) {}
        // DWARF Attribute(const Attribute&) (PS3 0xAE7CC8). ARTIST expands it in RetrieveAttribDbDataPointer
        // (0x8280D3A8..0x8280D3C0): four member loads, the values already in registers reused.
        Attribute(const Attribute& lrSrc)
            : mpInstance(lrSrc.mpInstance), mpCollection(lrSrc.mpCollection), mpNode(lrSrc.mpNode), mpData(lrSrc.mpData) {}
        ~Attribute();

        // Attribute @ 0x82805AF0 — bind to (instance, collection, node); cache the value
        // pointer unless the node is flagged no-pointer (0x2).
        Attribute(const Instance& lrInstance, const Collection* lpCollection, Node* lpNode);

        // DWARF attribsys.h:233, body attribute.cpp:50 (PS3 0xAE7C44): bound to a node.
        bool IsValid() const { return mpNode != NULL; }

        // IsInherited @ 0x82803600 — true when the value comes from the instance's
        // resolved collection rather than the attribute's recorded one (i.e. inherited
        // from a parent/default), accounting for the modified flag.
        bool IsInherited() const;

        // GetLength — element count of the array-typed value this cursor was resolved to.
        // Used by the generated Num_<array>() accessors (surfacelist::Num_Surfaces,
        // speechdata::Num_*, languagestreamcollection::Num_Items) which resolve an array
        // attribute into a stack cursor and read its length.
        unsigned int GetLength() const;

        // GetInternalPointer @ 0x82805B88 — resolve the raw pointer to element luIndex of
        // this cursor's value. A non-array node yields its instance-resolved pointer for
        // index 0 (null otherwise); an array node locates its Array header (from the
        // instance layout base for a laid-out node, the inherited class data area for an
        // inherited node, or the node's own pointer word) and indexes it.
        void* GetInternalPointer(u32 luIndex) const;

        // DWARF attribsys.h:284 (protected): a single value answers for index 0 only, an array indexes.
        void* GetElementPointer(unsigned int luIndex) const
        {
            if (mpData != NULL)
            {
                if (luIndex != 0)
                    return NULL;
                return mpData;
            }
            return GetInternalPointer(luIndex);
        }

        u64 GetType() const; // the node's 64-bit type key (header-inline originally; body in attriblivelink.cpp)

        friend struct TweakableAttribute; // attriblivelink.cpp: the live-edit cursor reads mpData

    private:
        const Instance*   mpInstance;    // +0
        const Collection* mpCollection;  // +4
        Node*             mpNode;        // +8
        void*             mpData;        // +0xC
    };

    CGS_STATIC_ASSERT((sizeof(Attribute) == 0x10), "ARTIST Attribute cursor size");

    // ========================================================================
    // Attrib::Node::GetPointer @ 0x828045B0, header-inline
    // ========================================================================
    // DWARF declares it in attribhashmap.h:289 and no .cpp dump defines it (the compile unit's own entry,
    // _compile/CgsAttribSysUnity.cpp:1206, carries it with its parameter names), so the body lives in the header. ARTIST
    // expands it into HashMap::Remove and keeps one out-of-line copy (0x828045B0) that Collection::GetData (0x828050A8),
    // Attribute::Attribute (0x82805B38) and Attribute::GetInternalPointer (0x82805C14) call. A callee defined in a
    // header has no usable register footprint for its caller, which is why ARTIST's Attribute::Attribute keeps `this` in
    // the saved r31 across the call (0x82805B00) where a known out-of-line callee leaves it in a volatile register.
    //
    // Where this node's value actually lives, in the order the X360 tests:
    //   0x40 -> stored INLINE in the node, at `this + 8` (the muValue word onwards);
    //   0x10 -> laid out, at lpLayout + muValue;
    //   0x20 -> inherited, in the owning class's static data area + muValue
    //           (X360 `lwz r11,0x18(r5); lwz r11,8(r11); lwz r11,0x34(r11)` ==
    //           collection->mpClass->mpPrivates->mStaticData, by name here);
    //   else -> muValue is itself the pointer (the X360 32-bit pointer image; read the FULL-WIDTH member on the host).
    inline void* Node::GetPointer(void* lpLayout, const Collection* lpCollection) const
    {
        if (IsByValue())
            return const_cast<u32*>(&muValue);

        if (IsLaidOut())
            return static_cast<u8*>(lpLayout) + muValue;

        if (IsInherited())
            return static_cast<u8*>(GetCollectionStaticData(lpCollection)) + muValue;

        return mpValue;
    }

    // Attrib::Node::GetArray (DWARF attribhashmap.h:306): header-inline like GetPointer; the Array header, located in the
    // same laid-out / inherited / plain order. ARTIST expands it into Collection::Clean (0x82809E48..0x82809EA0) and
    // Attribute::GetInternalPointer.
    inline Array* Node::GetArray(void* lpLayout, const Collection* lpCollection) const
    {
        if (IsLaidOut())
            return reinterpret_cast<Array*>(static_cast<u8*>(lpLayout) + muValue);
        if (IsInherited())
            return reinterpret_cast<Array*>(
                static_cast<u8*>(GetCollectionStaticData(lpCollection)) + muValue);
        return static_cast<Array*>(mpValue);
    }

    // Attrib::Node::GetCount @ 0x82804610 (DWARF attribhashmap.h:326): a free bucket has no element, a single
    // value one, an array its header's count.
    inline unsigned int Node::GetCount(void* lpLayout, const Collection* lpCollection) const
    {
        if (IsValid())
        {
            if (IsArray())
                return GetArray(lpLayout, lpCollection)->muNumElements;
            return 1;
        }
        return 0;
    }

    // Attrib::Node::GetTypeDesc @ 0x828079E8 (PS3 attribhashmap.h:327).
    // ARTIST clamps the packed schema index before the compiled-type vector lookup.
    inline const TypeDesc& Node::GetTypeDesc() const
    {
        return Database::Get().GetIndexedTypeDesc(mTypeIndex);
    }
}
