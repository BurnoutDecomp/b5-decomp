#pragma once

// AttribSys runtime — Attrib::Instance and the Collection it handles.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (AttribSys v1.2.1.2). An earlier SDK
// revision drifts from the X360 spine in its Instance layout
// (mOwner@0/mCollection@4/mLayoutPtr@8). The X360 build is the target, so this header
// carries the X360 shapes (the 64-bit Key; the 16-byte Instance the recovered bodies use)
// and declares ONLY the methods the X360 ledger attests as real functions — the rich
// generated-class accessor API is inlined away in X360.
// Method bodies live in attribinstance.cpp; Collection internals are owned by the SDK.
#include "types.hpp"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h" // ::Attribute::Key
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribhashmap.h" // Attrib::HashMap base

namespace Attrib
{
    typedef ::Attribute::Key Key;   // 64-bit class/attribute key (DWARF attribsys.h:129 via :118 `uint64_t HashInt`)

    class Instance;
    class Attribute;
    class Class;       // full definition in vechashmap.h; RefSpec::GetClass returns it by pointer.
    class Vault;       // full definition in attribloadandgo.h; a collection's source vault.
    struct Node;       // schema node (full definition in attribute.h); GetNode/GetData use it.
    struct TypeDesc;   // schema type descriptor (full definition in attribarray.h).

    // ------------------------------------------------------------------------
    // The serialised CollectionLoadData (DWARF attribprivate.h:167, members
    // :178-186; 48-byte head -- CollectionExportPolicy::Initialize's `>= 0x30`
    // guard). mLayout is a 4-byte pointer SLOT the vault PtrN fixups resolve
    // (the world vault points it at the collection's payload block in the bin;
    // the committed serialised-resource PointerFromU32 convention).
    //
    // The head is followed by mTypesLen 64-bit TYPE KEYS (the entry loop indexes
    // them with the per-entry type index) and then mNumEntries 16-byte entries:
    //   {u64 mKey, u32 muValue, u16 muTypeIndex, u8 mu8Flags, u8 pad}
    // (load ctor @0x82809740: `addi r26,r28,0x30` = the type table, entries at
    // r28 + 8*(mTypesLen+6) with a 16-byte stride).
    // ------------------------------------------------------------------------
    struct CollectionLoadData
    {
        u64 mKey;            // +0x00  collection key
        u64 mClass;          // +0x08  owning class key
        u64 mParent;         // +0x10  parent collection key (0 = none)
        u32 mTableReserve;   // +0x18  attribute-table bucket reserve
        u32 mTableKeyShift;  // +0x1C  attribute-table rotate-hash shift
        u32 mNumEntries;     // +0x20
        u16 mNumTypes;       // +0x24  highest valid type index (the load assert's bound)
        u16 mTypesLen;       // +0x26  length of the trailing type-key table
        u32 mLayout;         // +0x28  layout/payload slot (fixed up)
        u32 mPad;            // +0x2C

        // One serialised attribute entry.
        struct AttribEntry
        {
            u64 mKey;         // +0x00  attribute key
            u32 muValue;      // +0x08  value word (offset into the layout block / inline)
            u16 muTypeIndex;  // +0x0C  index into the trailing type-key table
            u8  mu8Flags;     // +0x0E  node flag byte
            u8  mu8Pad;       // +0x0F
        };

        const u64* GetTypes() const
        {
            return reinterpret_cast<const u64*>(this + 1);
        }
        const AttribEntry* GetEntries() const
        {
            // The entries follow the type table directly in the serialised block (DWARF CollectionLoadData::GetEntries,
            // attribcollection.cpp:81 `entries`; ARTIST 0x82809A00 takes the types at +0x30 and the entries at
            // 8 * (mTypesLen + 6) from the head).
            return reinterpret_cast<const AttribEntry*>(GetTypes() + mTypesLen);
        }
        void* GetLayout() const
        {
            return reinterpret_cast<void*>(static_cast<uintptr_t>(mLayout));
        }
    };

    // Attrib::ScanForValidKey<Attrib::HashMap> @ 0x82803CC0 -- the key cursor the
    // collection walk is built on: the key of the first OCCUPIED bucket strictly
    // after luIndex, or 0 when the table has none left. (luIndex == 0xFFFFFFFF
    // starts the walk at bucket 0 -- the X360 `addi r4,r4,1` wrap.)
    template<class Map> u64 ScanForValidKey(const Map& lrMap, unsigned int luIndex);

    // Attrib::Collection -- a refcounted attribute table plus the collection metadata
    // (parent/default fallback, sub-collection, owning class, data area). It DERIVES from
    // Attrib::HashMap: the X360 passes a Collection* straight into HashMap::Release and the
    // +0x08 refcount ops, so the shared refcount (muRefCount @ +0x08) and the bucket table
    // are the HashMap base's; only the collection-specific metadata is added here. Byte
    // offsets in the comments are the X360-attested ones (the HashMap base occupies
    // 0x00..0x0B); member access is by name (semantic parity, not host byte-matching, since
    // the pointers widen on the host).
    struct Collection : public HashMap
    {
        Collection* mpParent;        // +0x0C  parent/default collection an unmodify falls back to
        // CORRECTED (2026-07-27, load-ctor asm @0x82809740 `ld r11,0(r28)` /
        // `std r11,0x10(r31)`): +0x10 is the collection's own 64-BIT KEY, not a
        // sub-collection pointer -- the load ctor stores CollectionLoadData::mKey
        // there and registers the collection into the class table under it, and
        // Instance::GetCollection @0x82802F40 returns it with a 64-bit `ld`.
        u64         mKey;            // +0x10  collection key
        Class*      mpClass;         // +0x18  owning class
        void*       mpData;          // +0x1C  this collection's attribute-data block
        // CORRECTED (same asm, `stw r30,0x20(r31)` with r30 = the ctor's Vault*
        // argument, immediately followed by `++vault->mRefCount`): +0x20 is the
        // SOURCE VAULT pointer (the mirror of ClassPrivate::mSource @+48), not a
        // "has no default" flag. Instance's ctor/Change test it for null -- a
        // collection with no source vault has no default layout to inherit.
        Vault*      mpSource;        // +0x20  vault this collection was loaded from

        // @ 0x82809740 -- the LOAD ctor: build a live collection from one serialised
        // CollectionLoadData export (the world vault's boostparams collections).
        // Body: attribcollection.cpp.
        Collection(const CollectionLoadData& lrLoad, Vault* lpSource);

        // DWARF attribprivate.h:225: the 40-byte block comes from and returns to the package allocator.
        void* operator new(size_t lnBytes) { return Attrib::Alloc(lnBytes, NULL); }
        void operator delete(void* lpBlock, size_t lnBytes) { Attrib::Free(lpBlock, lnBytes, NULL); }
        void* operator new(size_t, void* lpBlock) { return lpBlock; }
        void operator delete(void*, void*) {}

        // The native callers pass a 64-bit reference key (see ARTIST 0x8280C45C).
        // These refcount paths leave the key unused.
        void AddRef(u64 luReferenceKey = 0) const;    // @0x828028E0
        // DWARF attribprivate.h:237 / :238 (the table is `HashMap mTable` there; here the base).
        unsigned int GetRefs() const { return HashMap::GetRefs(); }
        Vault* GetSource() const { return mpSource; }                            // DWARF attribprivate.h:68
        void* GetLayout() const { return mpData; }                               // DWARF attribprivate.h:250
        u64 GetKey() const { return mKey; }                                      // DWARF attribprivate.h:244
        bool IsReferenced() const { return HashMap::IsReferenced(); }
        void Release(u64 luReferenceKey = 0) const;   // @0x8280C2E8
        // DWARF attribprivate.h:273 (body attribcollection.cpp:563).
        void Delete() const;
        // @0x8280C3F8 -- the real destructor: unregister from the owning class's
        // collection table, drop the class layout-table / parent-collection / source-vault
        // references, Clear() every attribute, then release the bucket array. It does NOT
        // free the collection block -- the GC bag drain and the scalar-deleting-destructor
        // (0x8280C510) each own that.
        // Body: attribcollection.cpp.
        ~Collection();

        // ---- attribute table access (bodies in attribcollection.cpp) -----------------
        // Resolve the schema Node for an attribute key, walking this collection's
        // parent/default chain and finally the owning class's shared layout table; reports
        // via lrpContainer which collection actually held the key (null when not found).
        // (Attrib::Node fully qualified: the inherited HashMap::Node would otherwise win.)
        // (WIDENED to the attested 64-bit attribute key: the X360 `mr r4,r29` into
        // HashMap::FindIndex carries the whole doubleword -- the file-scope
        // `typedef u32 Key` is an earlier-revision leftover.)
        Attrib::Node* GetNode(u64 luKey, const Collection*& lrpContainer) const; // @0x82804EF0
        Attribute Get(const Instance& lrInstance, u64 luKey) const;
        // Raw data pointer for element luIndex of an attribute -- an array element for
        // array-typed attributes, or the instance-resolved pointer at index 0 otherwise.
        void* GetData(u64 luKey, unsigned int luIndex) const;               // @0x82804FD0
        // @ 0x828050D0 -- the key cursor: given the current key and whether the walk has
        // moved on to the owning class's shared layout table (lrbInLayoutTable, updated
        // in place), return the next attribute key visible through this collection, or 0
        // when the walk is finished. Walks this collection's own table first, then the
        // class layout table.
        // DWARF declares it: `Attribute::Key FirstKey(bool &) const;` at attribprivate.h:256 (class Collection, beside
        // NextKey :257), defined at attribcollection.cpp:239 `Collection::FirstKey(const bool& inLayout)`, local `k` (:241): ARTIST holds no
        // out-of-line copy; the AttributeIterator constructor expands it (0x82805238..0x82805268). Reports through
        // lrbInLayoutTable whether the first key came from the class layout table.
        u64  FirstKey(bool& lrbInLayoutTable) const;
        u64  NextKey(u64 luKey, bool& lrbInLayoutTable) const;              // @0x828050D0
        // Tear the collection down: remove every attribute this collection owns and free
        // every inherited/laid-out attribute's backing data, asserting the count balances.
        void  Clear();                                                      // @0x8280AE60
        unsigned int Count() const;   // DWARF attribcollection.cpp:229
        void  Clean();                                                      // @0x82809CC0
        // Free one attribute's backing data: per-element type-handler release for arrays
        // then the whole-block free, or the single-value handler release + block free,
        // selected by the storage flags and the schema TypeDesc.
        void  FreeNodeData(bool lbIsArray, void* lpData, bool lbRequiresRelease,
                           const TypeDesc& lrTypeDesc) const;               // @0x8280A068
    };

    // DWARF attribsys.h:399 `struct AttributeIterator` (members :408..:410, methods :401..:406; the constructor's home is
    // attribcollection.cpp:568, ARTIST 0x828051E0): a cursor over every attribute key a collection resolves, its own table
    // first and then the owning class's layout table. ARTIST's Collection::Clean (0x82809CC0) builds one on the stack
    // (0x82809CD0..0x82809CDC) and steps it with NextKey (0x82809EC8). Valid and Advance carry the bool materialisation
    // `li r11,1 ; cmpldi ; bne ; li r11,0 ; clrlwi r11,r11,24` at 0x82809CE0..0x82809CF0 / 0x82809ED0..0x82809EE4, i.e.
    // header-inline bodies.
    struct AttributeIterator
    {
        AttributeIterator(const Collection* lpCollection);
        u64  GetKey() const { return mCurrentKey; }
        bool Valid() { return mCurrentKey != 0; }
        bool Advance()
        {
            if (mCurrentKey != 0)
                mCurrentKey = mCollection->NextKey(mCurrentKey, mInLayout);
            return mCurrentKey != 0;
        }

    private:
        u64                mCurrentKey;   // +0x00 (attribsys.h:408)
        const Collection*  mCollection;   // +0x08 (attribsys.h:409)
        bool               mInLayout;     // +0x0C (attribsys.h:410)
    };

    // A reference to another generated-class instance carried inside attribute data
    // (DWARF attribsys.h:735, members :762-764). X360 record: the 64-bit generated-
    // class key, the 64-bit collection key, then the resolved collection pointer --
    // 24 bytes with tail padding (Attrib::DefaultDataArea(0x18) is the null-element
    // fallback for RefSpec arrays, e.g. a shotgroup's ShotList). The class key is the
    // leading qword (BrnDirector::ShotSelector::GetCrashShot @0x822396F8 `ld 0(ref)` +
    // cmpld against the generated ClassKey constants).
    struct RefSpec
    {
        u64 GetClassKey() const { return mClassKey; }
        u64 GetCollectionKey() const { return mCollectionKey; }

        // GROWN for MomentPlayerStunt::Update @0x82272750 (the stunt moment builds
        // stack references to its "World_Signature_%i" ICE takes): raw-key
        // construction (the X360 composes {class key, StringToKey(guid)} in
        // registers with a null collection pointer), the refcounted assignment
        // (@0x8280DFB0 -- resolves/AddRefs the source's collection into the
        // destination), the resolved-ref drop (@0x8280DB60), and the
        // did-the-resolve-pin-a-collection check its callers Clean() on. The two
        // real bodies are DECLARATION-ONLY (the AttribSys runtime TUs).
        RefSpec() : mClassKey(0), mCollectionKey(0), mpCollectionPtr(0) {}
        RefSpec(u64 luClassKey, u64 luCollectionKey)
            : mClassKey(luClassKey), mCollectionKey(luCollectionKey), mpCollectionPtr(0) {}
        // Copy ctor @0x82803560 -- memberwise copy of the two keys + the resolved collection
        // pointer, then (if a collection was resolved) AddRef it by bumping its refcount,
        // asserting it has not saturated at 0xFFFF. Inlined in attribhashmap.h:622 on X360.
        RefSpec(const RefSpec& lrOther);              // @0x82803560
        RefSpec& operator=(const RefSpec& lrOther);   // @0x8280DFB0
        // DWARF attribsys.h:742, header-inline (the universe has no ~RefSpec): drop the resolved collection when one was
        // pinned. ARTIST expands it at every RefSpec local's end of life, `lwz r11,0x10(spec) ; cmplwi ; beq ; bl Clean`
        // (SpeechEffect::PlaySpeechMapping 0x826BCE94 and 0x826BCEB4, once per return path).
        ~RefSpec() { if (mpCollectionPtr) Clean(); }
        void Clean() const;                            // @0x8280DB60 (DWARF attribsys.h:759)
        bool HasResolvedCollection() const { return mpCollectionPtr != 0; }

        // GROWN for the AttribSys support TU (attribsupport.cpp). The three lazy resolvers
        // the X360 attests as real functions off this RefSpec:
        //   GetClass                 @0x828084B0 -- the ref's owning Attrib::Class: the class
        //                             held by an already-resolved collection (collection+0x18),
        //                             else looked up in the process database's class-registry
        //                             table by mClassKey (null when mClassKey is 0).
        //   GetCollection            @0x82808530 -- resolve+AddRef+cache the collection stored
        //                             under mCollectionKey in the class's table (null when
        //                             mCollectionKey is 0 or the class/collection is absent).
        //   GetCollectionWithDefault @0x828085C0 -- as GetCollection but with the class's
        //                             default-collection fallback (Class::GetCollectionWithDefault).
        const Class*      GetClass() const;                 // @0x828084B0
        const Collection* GetCollection() const;            // @0x82808530 (DWARF attribsys.h:753)
        const Collection* GetCollectionWithDefault() const; // @0x828085C0 (DWARF attribsys.h:754)

    private:
        u64               mClassKey;       // +0x00 (attribsys.h:762)
        u64               mCollectionKey;  // +0x08 (attribsys.h:763)
        // `mutable`: the DWARF's GetCollection / GetCollectionWithDefault / Clean are all const
        // members (attribsys.h:753/:754/:759) that cache or drop this pointer.
        mutable const Collection* mpCollectionPtr; // +0x10 (attribsys.h:764)
    };

    // ARTIST uses three full-width keys. Instance::GetCollection
    // @0x82802F40 hands over a 64-bit `ld` and the diagnostic formats it as a
    // hi/lo pair. DecFIGS attribsupport.cpp:109 confirms the key parameters.
    void        AssertOnClassCheck(u64 luClass, u64 luExpected, u64 luCollectionKey);
    void*       DefaultDataArea(u32 luBytes);

    // A ref-counted handle onto a Collection. Construction/destruction maintain the
    // collection refcount; Change swaps the referenced collection; the accessors
    // forward into the collection. Data members are protected so the generated
    // Attrib::Gen::* classes can initialise their default layout (mpAttributeData).
    class Instance
    {
    public:
        Instance(Collection* lpCollection, void* lpOwner);

        // @0x8280A248 (IDA `sub_8280A248` -- the export set carries it unnamed). Build the
        // handle over a REFERENCE SPEC rather than an already-resolved collection: resolve
        // the ref (RefSpec::GetCollection, which lazily looks the collection up, AddRefs it
        // and caches it in the ref) and then run the exact body of the Collection* ctor
        // above -- the two functions are instruction-for-instruction identical from the
        // moment the collection is in hand (compare 0x8280A264.. against 0x82802DCC..).
        // DWARF attests it at attribinstance.cpp:24 / attribsys.h:423 as
        // `Instance(const Attrib::RefSpec&, uint32_t)`; the owner slot is spelled `void*`
        // here to match the Collection* sibling and every committed call site.
        //
        // This is the overload the generated classes' RefSpec constructors chain to --
        // Attrib::Gen::iceanim::iceanim @0x82206908 is the attested example, and it is how
        // a raw ShotList element becomes a readable attribute instance.
        Instance(const RefSpec& lrRefSpec, void* lpOwner);

        // Copy construct -- share the source's collection and take a reference on it.
        // ⭐ CORRECTED 2026-08-01 (physics wave 1): IT *IS* AN X360 SYMBOL, at 0x82802E60.
        // The sentence below ("NOT an X360 symbol ... the IDA function inventory for
        // Attrib::Instance has ... and nothing else") was written off the JSON EXPORT SET,
        // which has holes -- and this is one of them. Instance::Instance(Collection*,void*)
        // @0x82802DB8 is 42 instructions and its last one is at 0x82802E5C, so 0x82802E60 is
        // the very next byte; the body there is called with (this, other) and appears in the
        // xrefs_to of CgsDev::Assert::BeginAssert/FireAssert (i.e. it fires the same
        // "Exceeded collection refcount maximum!" assert the Collection* ctor does).
        // Attrib::Gen::physicsvehiclehandling's copy ctor (`sub_825BDB88`) chains it. The
        // alternatives are all located elsewhere: (const RefSpec&, owner) @0x8280A248,
        // operator= @0x8280DE08, GetClass @0x82802F18.
        // The DERIVED BODY BELOW IS UNCHANGED and still correct -- only the provenance claim
        // was wrong. (Kept: the PS3 DWARF also attests the out-of-line declaration at
        // attribinstance.cpp:37, between the RefSpec ctor at :24 and operator= at :50.)
        //
        // ⚠️⚠️ ORIGINAL, NOW-KNOWN-WRONG NOTE, kept so the next reader sees the failure mode:
        // "NOT an X360 symbol: the console inlines it at every site (the IDA function
        // inventory for Attrib::Instance has ctor / dtor / Unmodify / Change /
        // ChangeWithDefault / Get / GetAttributePointer / GetClass / GetCollection /
        // operator= and nothing else)."
        //
        // The body is derived from an invariant, not guessed: ~Instance @0x8280D100
        // releases mpCollection unconditionally, so every Instance holding a non-null
        // collection must own exactly one reference. The compiler-implicit copy would
        // share the pointer WITHOUT a reference, giving one AddRef and two Releases.
        // Field selection and the bounded-AddRef spelling mirror the attested sibling
        // RefSpec::RefSpec(const RefSpec&) @0x82803560 in this same SDK.
        Instance(const Instance& lrOther);

        ~Instance();

        // @0x8280DE08 -- Change() onto the source's collection (which releases this
        // instance's old one and takes a reference on the new one), then copy the owner
        // and the flag word verbatim. Recovered 2026-07-31 from the X360 image: the
        // function is absent from the JSON export set but is present and named in the
        // IDA database, immediately after Database::GetExportPolicies (which ends at
        // 0x8280DE04). 65 of its ~80 call sites are DirectorResourceManager::Prepare.
        Instance& operator=(const Instance& lrOther);

        // DWARF attribsys.h:496/:498: both are void and take the const collection / const RefSpec&.
        void Change(const Collection* lpNewCollection);
        void ChangeWithDefault(const RefSpec& lrRefSpec);
        // Resolve luAttributeKey into a 16-byte Attrib::Attribute cursor written through
        // pOut (the X360 sret shape: r3 = the cursor, r4 = the instance, r5 = the key).
        // ⚠️ luAttributeKey is 64 BITS. It was `int` until 2026-07-31, and that silently
        // truncated every generated Hash:: constant to its low word -- Collection::GetNode
        // hashes the WHOLE doubleword, so a truncated key MISSES (the same defect
        // FindCollection had). lpName is the instance the cursor binds to.
        Attribute   Get(u64 luAttributeKey) const;

        // Indexed array-attribute element lookup: the 64-bit attribute key (the
        // generated Hash:: constant widened with its type tag) + the element index.
        //
        // ⭐ CORRECTED 2026-07-31. This IS Attrib::Instance::GetAttributePointer
        // @0x82805880 -- there is exactly ONE such symbol in the image, and its body is
        //     lwz r3,0(r3) ; cmplwi ; beq -> return 0 ; b Attrib__Collection__GetData
        // i.e. a TAIL CALL that leaves r4 and r5 untouched, so the key and the index pass
        // straight through into Collection::GetData(this, key, index) @0x82804FD0.
        // Hex-Rays renders it as a one-argument function because the body never WRITES
        // r4/r5; the tree had grown a second, no-argument spelling on the strength of
        // that, plus call-site comments claiming "the staged key/selector are dead in the
        // called body". They are not dead. The no-argument overload is retired.
        void*       GetAttributePointer(u64 luAttributeKey, u32 luIndex) const;
        u64         GetClass() const;  // @0x82802F18 reads the owning class's full key
        // @0x82802F40 -- the referenced collection's 64-bit KEY (`ld r3,0x10(r11)`),
        // 0 when the instance holds no collection. (Was modelled as a `void*`
        // sub-collection pointer; the load ctor pins +0x10 as Collection::mKey.)
        u64         GetCollection() const;

        // DWARF attribsys.h:437 (`bool Attrib::Instance::IsValid() const`, in the
        // :434-:442 GetParent/SetParent/IsValid/IsDynamic/GetDynamic-or-Const-or-Parent
        // Collection run). Header-inline on the console: every one of the 26 IsValid()
        // asserts DirectorResourceManager::Prepare bakes compiles down to a bare
        // `lwz r11,0(slot) ; cmplwi r11,0` -- i.e. mpCollection != 0. The assert TEXT
        // ("mStuntRaceStartGroup.IsValid()" and 25 siblings) is what attests the NAME.
        bool IsValid() const { return mpCollection != 0; }

        // Raw-field accessors used by Attrib::Attribute (ctor @ 0x82805AF0 reads the
        // layout block; IsInherited @ 0x82803600 reads the resolved collection + flags).
        const Collection* GetResolvedCollection() const { return mpCollection; }
        void*             GetLayoutPointer() const { return mpAttributeData; }
        bool              IsModified() const { return (muFlags & 1u) != 0; }
        Collection* GetDynamicCollection() const
        {
            // DWARF attribsys.h:440 returns the non-const Collection*, h:534 holds it const.
            return (muFlags & 1u) != 0 ? const_cast<Collection*>(mpCollection) : NULL;
        }

    protected:
        // DecFIGS attribsys.h:522.
        void SetDefaultLayout(u32 luBytes) const
        {
            if (mpAttributeData == 0)
            {
                const_cast<Instance*>(this)->mpAttributeData = DefaultDataArea(luBytes);
            }
        }

        const Collection* mpCollection; // +0 (DWARF attribsys.h:534 mCollection)
        void*       mpAttributeData;  // +4
        void*       mpOwner;          // +8
        u32         muFlags;          // +12

    private:
        void Unmodify();
    };
}
