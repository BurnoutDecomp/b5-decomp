// SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribsupport.cpp
//
// AttribSys runtime -- the "support" TU. Reconstructed from BURNOUT_X360_ARTIST.XEX
// (AttribSys v1.2.1.2):
//   Attrib::RefSpec::operator=                @ 0x8280DFB0
//   Attrib::RefSpec::Clean                    @ 0x8280DB60
//   Attrib::RefSpec::GetClass                 @ 0x828084B0
//   Attrib::RefSpec::GetCollection            @ 0x82808530
//   Attrib::RefSpec::GetCollectionWithDefault @ 0x828085C0
//   Attrib::Private::GetLength                @ 0x82803558
//   Attrib::AssertOnClassCheck                @ 0x828034D0
//   Attrib::ITypeHandler::~ITypeHandler       @ 0x828035F0
//   Attrib::FindCollection                    @ 0x82808378   (landed 2026-07-31)
//
// Attrib::FindCollection @ 0x82808378 used to be deliberately skipped here, because the
// committed declaration `FindCollection(int liKey, void* lpOwner = nullptr)` was
// irreconcilable with the true X360 two-key signature. That reconciliation is DONE: the
// declaration in GameSource/AttribSys/Generated/attrib_findcollection.h now carries the
// asm-verified `(u64 luClassKey, u64 luCollectionKey)` shape, every generated ctor was
// re-pointed at it, and the body lives below. (The consumer count was 9 generated ctors +
// one hand-written caller, not the 57 this comment used to estimate.)

#include "types.hpp" // uintptr_t
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsysallochooks.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h"

#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"     // RefSpec, Collection, Collection_AddRef/Release, AssertOnClassCheck
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribarray.h"        // ITypeHandler
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsys.h"                  // Database::IsInitialized
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribclassprivate.h" // GetDatabasePrivate
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabaseprivate.h" // DatabasePrivate::mClasses (by NAME, not +8)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/vechashmap.h"                 // Class, VecHashMap_Attrib_Class_TablePolicy_0_16
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"                         // Attrib::FindCollection (the canonical decl this TU bodies)
#include "GameSource/AttribSys/Generated/attrib_private.h"                                // Attrib::Private
#include "GameShared/GameClasses/Core/CgsAssert.h"                                        // CGS_ASSERT + CgsDev::Assert::*
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                   // CgsCore::SPrintf
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribformatbuffer.h"       // gacFormatBuffer

// DWARF GameSource/AttribSys/attribuserinclude.cpp:23: the package's one assert-format buffer (external linkage).
char gacFormatBuffer[1024];

namespace Attrib
{

// DWARF attribsupport.cpp:9 / :10: the two census counters, file-scope in namespace Attrib. The dump prints them
// without `extern`, so their linkage is internal. ARTIST keeps both at 0x83011BF8 (peak) and 0x83011BFC (current),
// read from one base by HashMapTablePolicy::Free (0x82804690), Attrib::Free (0x82804270) and every inlined copy:
// peak at +0 and current at +4 (lwz 4(r11) / 0(r11) at 0x828034A0 / 0x828034B4). The XDK gives that layout to
// statics written with an explicit zero initialiser (toy compiles, scratch c52); a bare `static unsigned int x;`
// puts the pair in the opposite order and reaches current at -4. The initialiser records the layout, not a value.
static unsigned int gPeakMemory = 0;
static unsigned int gCurrMemory = 0;

// DWARF attribsupport.cpp:12 lists no local: the counters are read and written in place.
void AllocationAccounting(size_t bytes, bool add)
{
    if (add)
        gCurrMemory += bytes;
    else
        gCurrMemory -= bytes;
    if (gCurrMemory > gPeakMemory)
        gPeakMemory = gCurrMemory;
}

// Attrib::Free @ 0x82804270 -- the AttribSys library's generic deallocation hook (declared in attribsysallochooks.h):
// the census update, then the package allocator's Free when both block and size are non-zero. It shares this
// unity member with AllocationAccounting (0x82803490), so Array::Destroy 0x828093A0 and the other free sites
// inline it (the census block with one stw ahead of the branch, 0x828093E0..0x82809400).
void Free(void* ptr, size_t bytes, const char* name)
{
    AllocationAccounting(bytes, false);

    if (ptr != NULL && bytes != 0)
        CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->Free(ptr, static_cast<s32>(bytes), name);
}

// ===========================================================================
// Attrib::FindCollection @ 0x82808378
// ===========================================================================
// Resolve a collection by (class key, collection key) against the process attribute
// database. Two chained hash lookups:
//   1. the class registry -- DatabasePrivate::mClasses, which the X360 reaches as
//      `Database::sThis->mPrivates + 8` (the same seam RefSpec::GetClass below uses).
//      ⚠️ +8 IS A CONSOLE OFFSET; on x64 the member sits at +16. Read it BY NAME.
//   2. that class's collection table -- ClassPrivate::mCollections, which the X360
//      reaches as `Class::mpPrivates + 0x1C` and which Class::GetCollection already
//      wraps by name.
// NULL when either lookup misses. GetDatabasePrivate() carries the console's
// "Attribute database not initialized." assert (attribsys.h:649), so the null-sThis
// guard the X360 open-codes here is not repeated.
//
// NOTE the console does NOT AddRef the collection it hands back -- the caller's
// Attrib::Instance ctor takes the reference. Do not add one here.
Collection* FindCollection(u64 luClassKey, u64 luCollectionKey)
{
    // ARTIST 0x82808390..0x828083BC open-codes the database's own check (Database::Get's header-inline body:
    // `if (!sThis) assert("Attribute database not initialized."), reload sThis`, attribsys.h:649) and then reaches the
    // registry through it; GetDatabasePrivate() below is that body, so no separate null test exists here. (A PC-only
    // boot-order guard that returned 0 for an uninitialised database stood here; ARTIST has none, and the native tree
    // carries no host adapters.)
    //
    // ⚠️ FIXED 2026-08-01 (Prepare wave): this used to be
    //     reinterpret_cast<VecHashMap...*>(reinterpret_cast<u8*>(GetDatabasePrivate()) + 8)
    // -- the CONSOLE byte offset of DatabasePrivate::mClasses. On x64 the Database base is
    // {vptr, mPrivates} == 16 bytes, not 8, so that pointed EIGHT BYTES SHORT: the table
    // header was read as {mPrivates-tail, mpTable, muTableSize...} shifted by one pointer,
    // giving a nonsense bucket count and a garbage bucket array. The observable symptom was
    // an unbounded storm of "Invalid node found during search; table invariant is broken"
    // (vechashmap.cpp:113) the moment anything actually resolved a collection -- which
    // nothing did until Prepare landed. Read the member by NAME (the x64-gate rule); the
    // sibling Class::GetCollectionTable already did.
    const Class* lpClass = GetDatabasePrivate()->mClasses.Find(luClassKey);
    if (lpClass)
        return lpClass->GetCollection(luCollectionKey);
    return 0;
}

// @0x82808400 -- identical two-stage resolve to FindCollection, except the
// class collection lookup falls back to that class's default collection.
Collection* FindCollectionWithDefault(u64 luClassKey, u64 luCollectionKey)
{
    const Class* lpClass = GetDatabasePrivate()->mClasses.Find(luClassKey);
    if (lpClass)
        return lpClass->GetCollectionWithDefault(luCollectionKey);
    return 0;
}

// ===========================================================================
// Attrib::RefSpec::operator= @ 0x8280DFB0
// ===========================================================================
// Release the destination's currently-resolved collection, copy the source's {class key,
// collection key, resolved-collection pointer}, then AddRef the newly-shared collection --
// the X360 folds Collection::AddRef into a bounded ++refcount (with the overflow assert).
RefSpec& RefSpec::operator=(const RefSpec& lrOther)
{
    if (mpCollectionPtr)
    {
        mpCollectionPtr->Release(static_cast<u64>(-1));
        mpCollectionPtr = 0;
    }

    mClassKey = lrOther.mClassKey;
    mCollectionKey = lrOther.mCollectionKey;
    mpCollectionPtr = lrOther.mpCollectionPtr;

    if (mpCollectionPtr)
    {
        mpCollectionPtr->HashMap::AddRef();
    }
    return *this;
}

// ===========================================================================
// Attrib::RefSpec::Clean @ 0x8280DB60
// ===========================================================================
// Release the resolved collection (if any) and forget it.
void RefSpec::Clean() const
{
    if (mpCollectionPtr)
    {
        mpCollectionPtr->Release(static_cast<u64>(-1));
        mpCollectionPtr = 0;
    }
}

// ===========================================================================
// Attrib::RefSpec::GetClass @ 0x828084B0
// ===========================================================================
// If a collection is already resolved, return the class it belongs to (collection+0x18).
// Otherwise -- when a class key is set -- resolve it against the process attribute
// database's class-registry table (DatabasePrivate+8 == VecHashMap<Key,Class,...,16u>);
// null when no class key is set.
const Class* RefSpec::GetClass() const
{
    if (mpCollectionPtr)
        return reinterpret_cast<const Class*>(mpCollectionPtr->mpClass);

    // ARTIST 0x828084E4..0x82808500: the key test falls through to `bl Database::Get` (a call here, the body ARTIST
    // keeps out of line at 0x828021A0) and the registry lookup through its privates; `li r3,0` closes the function.
    if (mClassKey != 0)
        return Database::Get().GetClass(mClassKey);
    return 0;
}

// ===========================================================================
// Attrib::RefSpec::GetCollection @ 0x82808530
// ===========================================================================
// Lazily resolve (and AddRef + cache) the referenced collection: look the class up, then
// find the collection stored under mCollectionKey in that class's collection table. Null
// when no collection key is set or the class/collection is absent.
const Collection* RefSpec::GetCollection() const
{
    if (mCollectionKey == 0)
        return 0;

    if (!mpCollectionPtr)
    {
        const Class* lpClass = GetClass();
        if (!lpClass)
            return 0;

        Collection* lpCollection = lpClass->GetCollection(mCollectionKey);
        mpCollectionPtr = lpCollection;
        if (lpCollection)
            lpCollection->AddRef(static_cast<u64>(-1));
    }
    return mpCollectionPtr;
}

// ===========================================================================
// Attrib::RefSpec::GetCollectionWithDefault @ 0x828085C0
// ===========================================================================
// As GetCollection, but resolves the collection *with the class's default-collection
// fallback* (Attrib::Class::GetCollectionWithDefault) so a missing key still yields the
// class default. AddRefs + caches the resolved collection. (Unlike GetCollection, the X360
// does not early-out on a zero collection key here -- it relies on GetClass returning null.)
const Collection* RefSpec::GetCollectionWithDefault() const
{
    if (!mpCollectionPtr)
    {
        const Class* lpClass = GetClass();
        if (!lpClass)
            return 0;

        Collection* lpCollection = lpClass->GetCollectionWithDefault(mCollectionKey);
        mpCollectionPtr = lpCollection;
        if (lpCollection)
            lpCollection->AddRef(static_cast<u64>(-1));
    }
    return mpCollectionPtr;
}

// ===========================================================================
// Attrib::Private::GetLength @ 0x82803558
// ===========================================================================
// The live element count of the variable-length array attribute this 8-byte header
// fronts (X360 `lhz r3, 2(r3)`). Attrib::Private IS the Attrib::Array header
// (attribarray.h) seen through the generated accessors' opaque 8-byte spelling, so
// the count is read BY NAME through that type rather than by raw byte offset.
unsigned int Private::GetLength() const
{
    return reinterpret_cast<const Array*>(mData)->muNumElements;
}

// ===========================================================================
// Attrib::AssertOnClassCheck @ 0x828034D0
// ===========================================================================
// Format a diagnostic naming the collection and the mismatched class keys, then fire the
// AttribSys class-check assert. The X360 formats each of the three values as a %08x%08x
// hi/lo pair (they ride in 64-bit registers) in {collection, class, expected} order, and
// -- per the asm (cmpld/bne at 0x82803528) -- fires the assert when liClass equals
// liExpectedClass. The message buffer is the X360 file-scope scratch (byte_8300FEC8).
//
// The SPrintf format string is the MEASURED rodata literal at 0x820D9088 (dumped whole
// via headless IDA, 2026-08-04; an earlier pass only saw IDA's display-truncated
// "Collection %08x%08x of incorrect class "... and invented a ", should be class" tail).
// Six %08x conversions, three hi/lo pairs, matching the six staged words in the asm
// (r6..r10 + one stack word).
void AssertOnClassCheck(u64 luClass, u64 luExpected, u64 luCollectionKey)
{
    const u64 luCollection = luCollectionKey;

    CgsCore::SPrintf(gacFormatBuffer, sizeof(gacFormatBuffer),
        "Collection %08x%08x of incorrect class (%08x%08x) being used to create instance of type %08x%08x",
        static_cast<u32>(luCollection >> 32), static_cast<u32>(luCollection),
        static_cast<u32>(luClass >> 32), static_cast<u32>(luClass),
        static_cast<u32>(luExpected >> 32), static_cast<u32>(luExpected));

    if (luClass == luExpected)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(gacFormatBuffer,
            CGS_ASSERT_LOCATION("..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attribsupport.cpp",
            114));
        CgsDev::Assert::EndAssert();
    }
}

// ===========================================================================
// Attrib::ITypeHandler::~ITypeHandler @ 0x828035F0
// ===========================================================================
// The base virtual destructor: the X360 body only re-installs the ITypeHandler vtable
// pointer into the object, which the compiler emits implicitly for a virtual destructor;
// the reconstructed body is therefore empty.
ITypeHandler::~ITypeHandler()
{
}

} // namespace Attrib
