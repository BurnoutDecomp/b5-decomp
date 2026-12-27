#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribute.h"      // Attrib::Node
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribarray.h"    // Array/TypeDesc/ITypeHandler
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabase.h" // AttribListNode/Base + delete-queue seam
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabaseprivate.h" // Attrib::DatabasePrivate (named registry members)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribclassprivate.h"    // Attrib::ClassPrivate (named layout table / static data)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsysallochooks.h"   // Attrib::Free
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsys.h"             // Attrib::Database (load ctor type lookup)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribloadandgo.h" // Attrib::Vault (the collection source AddRef)
#include <new>                                                                        // placement new (the load ctor site)

#include "types.hpp" // intptr_t, uintptr_t
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                         // CgsCore::SPrintf
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribformatbuffer.h"       // gacFormatBuffer
// Diagnostic-only census accumulators the load constructor fills (nothing in the runtime reads them back). DWARF
// attribcollection.cpp:13 / :15 / :17 declares them in namespace Attrib without `extern` (internal linkage), so they
// are namespace-scope statics under DWARF's names, not an anonymous namespace: ARTIST reaches the three from one
// anchor register (0x82809A24..0x82809A28, 0x83011BBC with the neighbours at -4 / +4).
namespace Attrib
{
    static unsigned int gSearchCacheLines = 0;   // :13  total probe cache lines   (ARTIST 0x83011BB8)
    static unsigned int gTotalAttribNodes = 0;   // :15  attributes added          (ARTIST 0x83011BBC)
    static unsigned int gByValueBytes = 0;       // :17  by-value payload bytes    (ARTIST 0x83011BC0)

    // DWARF attribcollection.cpp:8 (PS3 0xAE98C4): the static data block of the collection's class. Node::GetPointer and
    // Node::GetArray reach an inherited value through it (attribhashmap.h:296).
    void* GetCollectionStaticData(const Collection* lpCollection)
    {
        return lpCollection->mpClass->GetPrivates()->mStaticData;
    }
}

#define CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attribcollection.cpp"
#define CGS_ARTIST_FILE_ATTRIBHASHMAP_H "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\attribsys/runtime/common/attribhashmap.h"
#define CGS_ARTIST_FILE_VECTOR_H "..\\..\\..\\SDKs\\EATech\\include\\EASTL/vector.h"

// AttribSys runtime -- Attrib::Collection refcount + attribute-table bodies, reconstructed
// store-for-store from BURNOUT_X360_ARTIST.XEX (AttribSys v1.2.1.2):
//   Attrib::Collection::AddRef       @ 0x828028E0
//   Attrib::Collection::Release      @ 0x8280C2E8
//   Attrib::Collection::GetNode      @ 0x82804EF0
//   Attrib::Collection::GetData      @ 0x82804FD0
//   Attrib::Collection::FreeNodeData @ 0x8280A068
//   Attrib::Collection::Clear        @ 0x8280AE60
//
// A Collection IS-A Attrib::HashMap (attribhashmap.h) and drives the shared table directly.
// The class-owned internals it reaches through (the Class object's private impl and its
// embedded inherited-layout HashMap / inherited data area) are AttribSys-owned and reached
// by the recovered byte offsets -- the same convention the committed Array::GetTypeDesc and
// Attribute::GetInternalPointer bodies use. Attrib::ScanForValidKey<Attrib::HashMap>
// (@0x82803CC0, mangled ??$ScanForValidKey@VHashMap@Attrib@@@Attrib@@YA_KABVHashMap@0@I@Z)
// and Collection::NextKey (@0x828050D0) are homed here as of the collection-load wave --
// the load ctor's default-layout pass is their first caller.
//
// A Collection IS-A Attrib::HashMap (attribhashmap.h): the X360 passes a Collection*
// straight into HashMap::Release and reaches the shared refcount at the HashMap +0x08
// slot. AddRef therefore bumps the inherited muRefCount, and Release forwards to the real
// HashMap::Release and -- on the final drop -- queues the collection onto the attribute
// database's garbage list. The scalar deleting destructor (@0x8280C510) is homed beside
// its CollectionHashMap::Clear caller in vechashmap.cpp.

// ============================================================================
// Attrib::Collection::~Collection @ 0x8280C3F8
// ============================================================================
// The full teardown, store-for-store from 0x8280C3F8..0x8280C50C. In X360 order:
//   0x8280C40C  assert the shared refcount (HashMap base +0x08) is zero
//   0x8280C438  Class::RemoveCollection(mpClass, this)  -- unregister from the
//               owning class's collection table
//   0x8280C444  ClassPrivate::Release(mpClass->mpPrivates) -- drop the reference the
//               load ctor took on the class's shared layout table
//   0x8280C450  if (mpParent) mpParent->Release()       -- the parent/default chain
//   0x8280C464  Clear()                                  -- free every attribute
//   0x8280C46C  if (mpSource)  --vault->mRefCount, delete the vault on the final drop
//               else if (mpData) Attrib::Free(mpData, classPrivate->mLayoutSize,
//                                             "Attrib::layout")
//   0x8280C4B8  ~HashMap, INLINED: assert the table is empty (attribhashmap.h:412)
//               then release the bucket array
// The object memory itself is NOT freed here: both callers own that -- the GC bag drain
// (DatabasePrivate::CollectGarbageBag<Collection> @0x8280E3C0) and the scalar deleting
// destructor (@0x8280C510) each run this body and then hand the collection block back
// to the AttribSys package allocator themselves.
//
// Every field is reached BY NAME. The X360 byte offsets quoted above are the console's
// (mpBuckets is 4 bytes there, 8 here), so none of them may be carried onto the host.
// ============================================================================
Attrib::Collection::~Collection()
{
    // 0x8280C40C `lhz r11,8(r31)` -- the HashMap base's shared refcount.
    CGS_ASSERT_AT(muRefCount == 0,
               "Destroying Attrib::Collection that is still referenced.", CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP, 145);

    // 0x8280C438 `mr r4,r31 ; lwz r3,0x18(r31) ; bl Attrib::Class::RemoveCollection`
    // -- r3 = mpClass, r4 = this. ARTIST makes no null test on the class here (no compare between 0x8280C434 and
    // 0x8280C440), and DWARF lists no local in this destructor (calls: Release only), so the class is reached through
    // the member at each use.
    mpClass->RemoveCollection(this);

    // 0x8280C444 `lwz r11,0x18(r31) ; lwz r3,8(r11) ; bl Attrib::ClassPrivate::Release`
    // -- class+8 is the ClassPrivate; Release drops the layout table's shared refcount
    // and queues the class for deferred deletion on the final drop.
    mpClass->GetPrivates()->Release();

    // ARTIST 0x8280C45C passes the child's key when releasing the parent.
    if (mpParent != NULL)
        mpParent->Release(mKey);

    // 0x8280C464 -- free every attribute this collection owns, plus this instance's
    // data for every laid-out/inherited attribute of the class layout table.
    Clear();

    if (mpSource != NULL)
    {
        // 0x8280C478 `lwz r11,0x10(r3) ; addic. r11,r11,-1 ; stw r11,0x10(r3) ; bne ;
        // li r4,1 ; bl Attrib::Vault::`scalar deleting destructor`' -- the vault
        // reference the load ctor took (Vault::mRefCount @ X360 +16), destroyed on the
        // final drop. Same shape as ~ClassPrivate's source-vault release.
        mpSource->Release(0);
    }
    else if (mpData != NULL)
    {
        // 0x8280C494 -- no source vault, so the layout block belongs to this collection:
        // hand it back sized by the owning class's layout size (`lwz r10,0x18(r31) ;
        // lwz r11,8(r10) ; lhz r4,0x28(r11)` == ClassPrivate::mLayoutSize).
        Attrib::Free(mpData, mpClass->GetPrivates()->mLayoutSize, "Attrib::layout");
    }

    // ---- ~HashMap, inlined by the X360 at 0x8280C4B8..0x8280C4F8 ------------------
    // `lhz r11,6(r31)` == muCount, then `lwz r3,0(r31) ; lhz r11,4(r31) ;
    // rotlwi r4,r11,4 ; bl Attrib::HashMapTablePolicy::Free` == Free(mpBuckets,
    // capacity * 16). The console's 16 is sizeof(Node) THERE; ReleaseBucketsForTeardown
    // (attribhashmap.cpp -- the same seam ~ClassPrivate uses) is the sizeof-based host
    // equivalent.
    CGS_ASSERT_AT(HashMap::Count() == 0, "Attrib::HashMap not empty when destroyed.", CGS_ARTIST_FILE_ATTRIBHASHMAP_H, 412);
    ReleaseBucketsForTeardown();
}

// DWARF attribcollection.cpp:561 (PS3 0xAFF858). ARTIST expands it in the collection garbage bag (0x8280E430..0x8280E464).
void Attrib::Collection::Delete() const
{
    delete this;
}

// ============================================================================
// Attrib::Collection::AddRef @ 0x828028E0
// ============================================================================
// Bump the shared refcount (the HashMap base's muRefCount @ +0x08), asserting it has not
// already saturated at 0xFFFF. Reuse the same operation as the inlined AddRef sites.
void Attrib::Collection::AddRef(u64 /*luReferenceKey*/) const
{
    HashMap::AddRef();
}

// ============================================================================
// Attrib::Collection::Release @ 0x8280C2E8
// ============================================================================
// Drop one reference on the collection's attribute table (HashMap::Release). Once it hits
// zero, queue this collection for deferred deletion on the attribute database's collection
// garbage list (mPrivates + 0x6C).
void Attrib::Collection::Release(u64 /*luReferenceKey*/) const
{
    if (HashMap::Release())
    {
        Database::Get().Delete(this);
    }
}

// ============================================================================
// Attrib::Collection::GetNode @ 0x82804EF0
// ============================================================================
// Resolve the schema Node for an attribute key. Walk this collection and its parent/default
// chain (mpParent), returning the first collection whose open-addressed table holds the key
// -- reporting that owning collection through lrpContainer. When the whole chain misses,
// fall back (only if this collection carries instance data) to the owning class's shared
// inherited-layout table (the HashMap embedded at classPrivate + 0x10). Returns null with a
// null container when the key is absent everywhere.
Attrib::Node* Attrib::Collection::GetNode(u64 luKey, const Collection*& lrpContainer) const
{
    for (const Collection* lpCollection = this; lpCollection != NULL;
         lpCollection = lpCollection->mpParent)
    {
        Attrib::Node* lpNode = reinterpret_cast<Attrib::Node*>(lpCollection->Find(luKey));
        if (lpNode != NULL)
        {
            lrpContainer = lpCollection;
            return lpNode;
        }
    }

    if (mpData != NULL)
    {
        // The owning class's shared layout table (X360 classPrivate+0x10),
        // by name now the x64 ClassPrivate layout is real.
        const ClassPrivate* lpClassPrivate =
            mpClass->GetPrivates();
        const HashMap* lpLayoutTable = &lpClassPrivate->mLayoutTable;

        Attrib::Node* lpNode = reinterpret_cast<Attrib::Node*>(lpLayoutTable->Find(luKey));
        if (lpNode != NULL)
        {
            lrpContainer = this;
            return lpNode;
        }
    }

    lrpContainer = NULL;
    return NULL;
}

// ============================================================================
// Attrib::Collection::GetData @ 0x82804FD0
// ============================================================================
// Raw data pointer for element luIndex of the attribute keyed by luKey. Resolve the node
// (and its owning collection) via GetNode. For an array-typed node (flag 0x2) locate the
// Array header -- at the owner's data area + node offset when laid out (0x10), in the owning
// class's inherited data area when inherited (0x20), or the node's own value word when plain
// -- then index it. For a non-array node only element 0 is valid; return the node's
// instance-resolved pointer against the owner's data area.
void* Attrib::Collection::GetData(u64 luKey, unsigned int luIndex) const
{
    const Collection* lpOwner;
    Attrib::Node* lpNode = GetNode(luKey, lpOwner);
    if (lpNode != NULL)
    {
        const u8 lu8Flags = lpNode->muFlags;
        if ((lu8Flags & 0x2u) != 0)
        {
            Array* lpArray;
            if ((lu8Flags & 0x10u) != 0)
            {
                // Laid out: Array header at the owner's data area + node offset.
                lpArray = reinterpret_cast<Array*>(
                    reinterpret_cast<u8*>(lpOwner->mpData) + lpNode->muValue);
            }
            else if ((lu8Flags & 0x20u) != 0)
            {
                // Inherited: Array header in the owning class's inherited data area
                // (classPrivate + 0x34), reached by the recovered offsets.
                // The class's inherited data area (X360 classPrivate+0x34 ==
                // mStaticData), by name.
                const ClassPrivate* lpOwnerPrivate =
                    lpOwner->mpClass->GetPrivates();
                u8* lpDataBase = static_cast<u8*>(lpOwnerPrivate->mStaticData);
                lpArray = reinterpret_cast<Array*>(lpDataBase + lpNode->muValue);
            }
            else
            {
                // Plain: the node's value word is the (X360 32-bit) Array pointer image.
                lpArray = reinterpret_cast<Array*>(lpNode->mpValue);   // full-width payload
            }
            return lpArray->GetData(luIndex);
        }

        CGS_ASSERT_AT(luIndex == 0, "Cannot get non-array data from a non-zero index.",
            "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attribcollection.cpp", 211);
        // X360 `lwz r5,var_20(r1); lwz r4,0x1C(r5); bl Node::GetPointer` -- the container
        // collection rides in r5 as GetPointer's third argument (its 0x20/inherited branch
        // dereferences it). The one-argument spelling this used to call was a fork; retired
        // 2026-07-31 when the real GetPointer @0x828045B0 landed.
        return lpNode->GetPointer(lpOwner->mpData, lpOwner);
    }
    return NULL;
}

// @ 0x82809CC0. Drop type-handler references without freeing attribute storage.
// Locals are DWARF's (attribcollection.cpp:485..:529): `iterator` (:487), `container` / `node` (:491 / :492), `handler`
// (:498), then `defs` / `count` / `d` (:516..:518), `handler` (:522), `dataptr` (:525), `array` (:528), `i` (:529).
void Attrib::Collection::Clean()
{
    // ARTIST builds the iterator on the stack (0x82809CD0..0x82809CDC), tests Valid inline (0x82809CE0..0x82809CF8) and
    // steps it with NextKey (0x82809EC8); the loop's bottom test is Advance's own result.
    AttributeIterator iterator(this);
    if (iterator.Valid())
    do
    {
        const Collection* container = this;
        Attrib::Node* node = GetNode(iterator.GetKey(), container);
        if (container != this)
            continue;
        CGS_ASSERT_AT(node->IsValid(), "Invalid node found at valid index.", CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP, 495);
        ITypeHandler* handler = node->GetTypeDesc().mHandler;
        if (handler != NULL)
        {
            // ARTIST tests the array bit first and expands Node::GetArray (header-inline) on that arm, Node::GetPointer on the
            // other (0x82809D70..0x82809EA0).
            if (node->IsArray())
            {
                Array* array = node->GetArray(mpData, this);
                for (u32 i = 0; i < array->muNumElements; ++i)
                    handler->Clean(array->GetData(i));
            }
            else
            {
                handler->Clean(node->GetPointer(mpData, this));
            }
        }
    }
    while (iterator.Advance());

    if (mpData != NULL)
    {
        const Definition* defs = mpClass->GetPrivates()->mDefinitions;
        u32 count = mpClass->GetPrivates()->mNumDefinitions;
        for (u32 d = 0; d < count; ++d)
        {
            if ((defs[d].mFlags & 8u) == 0 || (defs[d].mFlags & 0x10u) != 0)
                continue;
            ITypeHandler* handler = Database::Get().GetTypeDesc(defs[d].GetType()).mHandler;
            if (handler != NULL)
            {
                void* dataptr = static_cast<u8*>(mpData) + defs[d].mOffset;
                if ((defs[d].mFlags & 1u) != 0)
                {
                    Array* array = static_cast<Array*>(dataptr);
                    for (u32 i = 0; i < array->muNumElements; ++i)
                        handler->Clean(array->GetData(i));
                }
                else
                {
                    handler->Clean(dataptr);
                }
            }
        }
    }
}
// ============================================================================
// Attrib::Collection::FreeNodeData @ 0x8280A068
// ============================================================================
// Release one attribute's backing data. For an array (lbIsArray) release every element
// through the schema type handler -- the element pointer is Array::GetData(i), the inline
// value pointer for value arrays or the dereferenced stored pointer for reference arrays
// (the exact address the X360 computes inline) -- then, if the array owns its allocation
// (lbRequiresRelease), free the whole Array block. For a single value, release it through
// the handler, then free the block via Attrib::Free (sized by the TypeDesc field the X360
// reads at +0x0C). `this` is unused -- the X360 body never touches it.
void Attrib::Collection::FreeNodeData(bool lbIsArray, void* lpData, bool lbRequiresRelease,
                                      const TypeDesc& lrTypeDesc) const
{
    ITypeHandler* lpHandler = lrTypeDesc.mHandler;

    if (lbIsArray)
    {
        Array* lpArray = reinterpret_cast<Array*>(lpData);
        if (lpHandler != NULL)
        {
            for (u32 luIndex = 0; luIndex < lpArray->muNumElements; ++luIndex)
                lpHandler->Release(lpArray->GetData(luIndex));
        }
        if (lbRequiresRelease)
            Array::Destroy(lpArray);
    }
    else
    {
        if (lpHandler != NULL)
            lpHandler->Release(lpData);
        if (lbRequiresRelease)
            // X360 `lwz r4,0xC(r30)` == TypeDesc+0x0C == mSize -- the value's byte size
            // drives the live-byte census decrement (and Free skips a zero size). This
            // passed mIndex (the +0x10 field) until 2026-08-04: census corruption, and a
            // straight LEAK for any type whose compiled index is 0.
            Free(lpData, lrTypeDesc.mSize, "Attrib::attribute_data");
    }
}

// DWARF attribcollection.cpp:229 (PS3 0xAE9274): this collection's own entries and those of its class layout. ARTIST
// expands it at the top of Clear (0x8280AE78..0x8280AE90).
unsigned int Attrib::Collection::Count() const
{
    return HashMap::Count() + mpClass->GetPrivates()->mLayoutTable.Count();
}

// ============================================================================
// Attrib::Collection::Clear @ 0x8280AE60
// ============================================================================
// Empty the collection completely. Phase 1 removes every attribute this collection owns:
// walk its own bucket array, and for each occupied node resolve its schema TypeDesc, unhook
// it from the table (HashMap::Remove without search-length repair -- the table is being torn
// down), and free its backing data. Phase 2 walks the owning class's shared layout table and
// frees this instance's data for every laid-out/inherited attribute (the shared table itself
// is never modified). Finally assert the number of attributes cleared matches the collection
// census (own live entries + class-layout entries).
void Attrib::Collection::Clear()
{
    // Locals are DWARF's (attribcollection.cpp:421..:472): numAttributes / numAttributesCleared / index (:424..:427),
    // layoutTable (:450), then per node: node, isArray, releaseRequired, typeDesc, data (:431..:441), and in the layout walk
    // attribKey, node, data, isArray, releaseRequired, typeDesc (:455..:469).
    unsigned int numAttributes = Count();
    unsigned int numAttributesCleared = 0;

    // ---- Phase 1: remove every attribute this collection owns -----------------------
    unsigned int index = GetNextValidIndex(0xFFFFFFFFu);
    while (ValidIndex(index))
    {
        Attrib::Node* node = reinterpret_cast<Attrib::Node*>(GetNodeAtIndex(index));
        // ARTIST 0x8280AF8C (li r5,0x1b0): the assert sits at attribcollection.cpp:432.
        CGS_ASSERT_AT(node->IsValid(), "Invalid node found at valid index.", CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP, 432);

        bool isArray = node->IsArray();
        bool releaseRequired = node->RequiresRelease();
        // Attrib::Node and HashMap::Node are one console type (attribute.h banner, cross-checked by attribute_embed_check.cpp);
        // DWARF's node local is the Attrib::Node, whose GetTypeDesc ARTIST expands here (0x8280AFA8..0x8280B028).
        const TypeDesc& typeDesc = node->GetTypeDesc();

        void* data = Remove(reinterpret_cast<HashMap::Node*>(node), mpData, this, false);
        ++numAttributesCleared;
        if (data != NULL)
            FreeNodeData(isArray, data, releaseRequired, typeDesc);
        index = GetNextValidIndex(index);
    }

    // ---- Phase 2: free this instance's data for every laid-out/inherited attribute ---
    const HashMap& layoutTable = mpClass->GetPrivates()->mLayoutTable;
    index = layoutTable.GetNextValidIndex(0xFFFFFFFFu);
    while (layoutTable.ValidIndex(index))
    {
        u64 attribKey = layoutTable.GetKeyAtIndex(index);
        // Same one-type cast as above: DWARF attribcollection.cpp:457 types its local as Attrib::Node* and ARTIST reads
        // the bucket HashMap::Find returns through it (0x8280B14C..0x8280B1A4).
        Attrib::Node* node = reinterpret_cast<Attrib::Node*>(layoutTable.Find(attribKey));
        if (node != NULL)
        {
            // ARTIST 0x8280B1B8 (li r5,0x1cd): the assert sits at attribcollection.cpp:461.
            CGS_ASSERT_AT(node->IsValid(), "Invalid node found at valid index.", CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP, 461);

            void* data = node->GetPointer(mpData, this);
            if (data != NULL)
            {
                bool isArray = node->IsArray();
                bool releaseRequired = node->RequiresRelease();
                const TypeDesc& typeDesc = node->GetTypeDesc();
                FreeNodeData(isArray, data, releaseRequired, typeDesc);
                ++numAttributesCleared;
            }
        }
        else
        {
            CGS_FAIL_AT("Attribute wasn't freed from collection", CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP, 476);
        }
        index = layoutTable.GetNextValidIndex(index);
    }

    CGS_ASSERT_AT(numAttributes == numAttributesCleared,
               "Not all attributes were cleared in Collection::Clear", CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP, 482);
}
// ============================================================================
// Attrib::Collection::NextKey @ 0x828050D0
// ============================================================================
// Step the two-phase attribute walk. While lrbInLayoutTable is false the cursor
// is inside THIS collection's own bucket array: re-home luKey, and if it still
// names a live bucket scan on from it. When that phase is exhausted the walk
// flips to the owning class's shared layout table (classPrivate + 0x10) and
// restarts there. In the layout phase the same re-home/scan runs against that
// table; 0 ends the walk.
u64 Attrib::Collection::NextKey(u64 luKey, bool& lrbInLayoutTable) const
{
    u64 luNext = 0;
    if (!lrbInLayoutTable)
    {
        const unsigned int luIndex = FindIndex(luKey);
        if (ValidIndex(luIndex))
            luNext = ScanForValidKey<HashMap>(*this, luIndex);

        if (luNext == 0)
        {
            // Continue in the class layout after the collection table is exhausted.
            lrbInLayoutTable = true;
            const ClassPrivate* lpClassPrivate = mpClass->GetPrivates();
            luNext = ScanForValidKey<HashMap>(lpClassPrivate->mLayoutTable, 0xFFFFFFFFu);
        }
    }
    else
    {
        const ClassPrivate* lpClassPrivate =
            mpClass->GetPrivates();
        const HashMap& lrLayout = lpClassPrivate->mLayoutTable;
        const unsigned int luIndex = lrLayout.FindIndex(luKey);
        if (lrLayout.ValidIndex(luIndex))
            luNext = ScanForValidKey<HashMap>(lrLayout, luIndex);
    }
    return luNext;
}

// ============================================================================
// Attrib::AttributeIterator::AttributeIterator(const Collection*) @ 0x828051E0 (DWARF attribcollection.cpp:568)
// ============================================================================
// ARTIST 0x828051F4..0x82805204 stores the collection, a zero key and a false layout flag before the assert (0x82805208,
// line 570: attribcollection.cpp, message 0x820D8D74), then takes the first valid key of the collection's own table
// (ScanForValidKey 0x82803CC0, 0x82805238) and, when there is none, of the owning class's layout table (class +8 ->
// privates + 0x10, 0x82805248..0x82805258), flagging the walk as being in the layout.
Attrib::AttributeIterator::AttributeIterator(const Collection* lpCollection)
    : mCurrentKey(0)
    , mCollection(lpCollection)
    , mInLayout(false)
{
    CGS_ASSERT_AT(lpCollection != NULL, "Cannot create AttributeIterator for NULL collection.",
                  CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP, 570);

    mCurrentKey = lpCollection->FirstKey(mInLayout);
}

// Attrib::Collection::FirstKey (DWARF attribcollection.cpp:239, local `k` at :241): the first valid key of this collection's own
// table, else the first of the owning class's layout table (class +8 -> privates + 0x10), reporting the second case
// through lrbInLayoutTable.
u64 Attrib::Collection::FirstKey(bool& lrbInLayoutTable) const
{
    u64 k = ScanForValidKey<HashMap>(*this, 0xFFFFFFFFu);
    if (k == 0)
    {
        k = ScanForValidKey<HashMap>(mpClass->GetPrivates()->mLayoutTable, 0xFFFFFFFFu);
        lrbInLayoutTable = true;
    }
    else
    {
        lrbInLayoutTable = false;
    }
    return k;
}

// ============================================================================
// Attrib::Collection::Collection (the LOAD ctor) @ 0x82809740
// ============================================================================
// Build a live collection from one serialised CollectionLoadData export: size the
// attribute table from the load data, bind the collection's identity (key / owning
// class / layout block / source vault), take the references the collection owns
// (itself, its source vault, the class's shared layout table, and -- when the load
// data names a parent -- the parent collection), insert every serialised attribute
// entry into the table, and finally stamp each visible array attribute's header
// with its schema type index.
Attrib::Collection::Collection(const CollectionLoadData& loadData, Vault* v)
    : HashMap(loadData.mTableReserve, loadData.mTableKeyShift, true)
    , mpParent(NULL)
    , mKey(loadData.mKey)
{

    // Owning class (must already be registered -- ClassExportPolicy runs first).
    mpClass  = GetDatabasePrivate()->mClasses.Find(loadData.mClass);
    mpData   = reinterpret_cast<void*>(static_cast<uintptr_t>(loadData.mLayout));
    mpSource = v;

    AddRef();
    CGS_ASSERT_AT(mpClass != NULL, "Attrib::Class not found for collection.", CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP, 54);

    // The collection owns a reference on the vault its serialised data lives in
    // (X360 `++vault->mRefCount` inline).
    mpSource->AddRef(0);

    bool success = mpClass->GetPrivates()->mCollections.Add(mKey, this);
    CGS_ASSERT_AT(success, "Failed to add Attrib::Collection.", CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP, 59);

    // ... and one on the class's shared layout table it resolves inherited
    // attributes through.
    mpClass->GetPrivates()->mLayoutTable.AddRef();

    if (loadData.mParent != 0)
    {
        mpParent = mpClass->GetPrivates()->mCollections.Find(loadData.mParent);
        // ARTIST formats both assert messages into the shared format buffer (gacFormatBuffer, 0x8300FEC8) BEFORE each
        // check: 0x82809934 SPrintf("Parent collection %08x%08x not found for collection %08x%08x (class %08x%08x)",
        // the parent, key and class of the load record, each as a hi / lo pair) and the assert at attribcollection.cpp:70
        // (0x82809944, li r5,0x46); 0x82809998 SPrintf("Parent's class (%08x%08x) doesn't match child's class
        // (%08x%08x).", the parent's class key, this collection's class key) and the assert at :75 (0x828099B0, li r5,0x4b).
        // The second message reads through mpParent with no guard (0x82809974 lwz r10,0x18(r10)) and the parent's
        // reference is taken without a test (0x828099C8, the inlined AddRef): a missing parent already fired :70.
        CgsCore::SPrintf(gacFormatBuffer, sizeof(gacFormatBuffer),
            "Parent collection %08x%08x not found for collection %08x%08x (class %08x%08x)",
            static_cast<u32>(loadData.mParent >> 32), static_cast<u32>(loadData.mParent),
            static_cast<u32>(loadData.mKey >> 32), static_cast<u32>(loadData.mKey),
            static_cast<u32>(loadData.mClass >> 32), static_cast<u32>(loadData.mClass));
        CGS_ASSERT_AT(mpParent != NULL, gacFormatBuffer, CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP, 70);
        CgsCore::SPrintf(gacFormatBuffer, sizeof(gacFormatBuffer),
            "Parent's class (%08x%08x) doesn't match child's class (%08x%08x).",
            static_cast<u32>(mpParent->mpClass->GetKey() >> 32), static_cast<u32>(mpParent->mpClass->GetKey()),
            static_cast<u32>(mpClass->GetKey() >> 32), static_cast<u32>(mpClass->GetKey()));
        CGS_ASSERT_AT(mpParent->mpClass == mpClass, gacFormatBuffer, CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP, 75);
        mpParent->AddRef();
    }

    // ---- insert every serialised attribute entry ----------------------------
    // DWARF locals typeList :80, entries :81, i :82, entry :84, bytes :89 (by-value payloads of up to four bytes are
    // added to the census, ARTIST 0x82809AA4..0x82809AB8).
    const u64* typeList = loadData.GetTypes();
    const CollectionLoadData::AttribEntry* entries = loadData.GetEntries();
    for (u32 i = 0; i < loadData.mNumEntries; ++i)
    {
        const CollectionLoadData::AttribEntry& entry = entries[i];
        CGS_ASSERT_AT(!(entry.muTypeIndex > loadData.mNumTypes),
                   "Invalid type index while loading collection.", CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP, 85);

        if ((entry.mu8Flags & 0x40u) != 0)
        {
            const unsigned int bytes = Database::Get().GetTypeDesc(typeList[entry.muTypeIndex]).GetSize();
            if (bytes <= 4u)
                gByValueBytes += bytes;
        }

        // The value word is the serialised 32-bit pointer image the console passes to Add as its value argument (ARTIST
        // 0x82809AC8 `lwz r10,0x1c(r31)` / 0x82809AD8 `lwz r6,-4(r30)`, DWARF attribcollection.cpp:84 `entry`); the host
        // widens it to a pointer.
        Add(entry.mKey, typeList[entry.muTypeIndex],
            reinterpret_cast<void*>(static_cast<uintptr_t>(entry.muValue)),
            /*lbLaidOut*/ false, entry.mu8Flags, /*lbNoGrow*/ true, mpData);

        gSearchCacheLines += static_cast<u32>(CountSearchCacheLines(entry.mKey, 7));
        ++gTotalAttribNodes;
    }

    // ---- stamp the type index into every visible array header ---------------
    // Walk every attribute key this collection resolves (FirstKey / NextKey: the own table first, then the class
    // layout table) and, for the array-typed nodes THIS collection owns, write the node's schema type index into the
    // Array header (DWARF's call list: Node::GetArray, Node::GetTypeDesc, Array::SetTypeIndex). DWARF locals inLayout
    // :101, k :102, container :105, node :106.
    bool inLayout;
    u64 k = FirstKey(inLayout);
    while (k != 0)
    {
        const Collection* container = NULL;
        Attrib::Node* node = GetNode(k, container);
        if (this == container && node != NULL && node->IsArray())
            node->GetArray(mpData, this)->SetTypeIndex(node->GetTypeDesc().GetIndex());
        k = NextKey(k, inLayout);
    }
}

#undef CGS_ARTIST_FILE_ATTRIBCOLLECTION_CPP
#undef CGS_ARTIST_FILE_ATTRIBHASHMAP_H
#undef CGS_ARTIST_FILE_VECTOR_H
