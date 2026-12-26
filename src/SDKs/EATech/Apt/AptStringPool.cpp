// ===========================================================================
// EATech Apt -- StringPool out-of-line bodies: the interned `__proto__` key
// (saConstant) + the temporary-string-pool teardown (ClearTemporaryPool).
//
// X360 ClearTemporaryPool @0x82AD8E20 (PS3 EXTERNAL _ZN10StringPool18ClearTemporary
// PoolEv @0x7E60FC). saConstant == X360 dword_8324E580 / PS3 _ZN10StringPool10sa
// ConstantE -- the interned "__proto__" property key the AS member-op fast path
// compares names against (AptNativeHash::Set/Lookup, hash 27581).
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptString/StringPool.h"   // StringPool (saConstant + ClearTemporaryPool + Initialize)
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"     // AptString (the pooled node) + gpNonGCPoolManager
#include "SDKs/EATech/include/Apt/AptValue/AptGCReleaseVector.h" // gValuesToRelease (Teardown drains it)
#include "SDKs/EATech/Apt/DogmaAllocator.h"                 // DOGMA_PoolManager (StringPool::Initialize bucket array)

#include <xtl.h>   // _InterlockedExchange (the Apt string-pool spin lock)
#include <cstring>    // memset / strcmp (bucket-array clear + pool key compare)

EAStringC StringPool::saConstant[StringPool::KU_CONSTANT_COUNT];

// ARTIST CRT initializer 0x82C71F10 (slot 0x82CD3BD4) builds these writable 0x108-byte records at start-up: the lengths are
// strlen calls, which the compiler folds but does not take for constants.
// No allocator is needed before StringPool::Initialize publishes their addresses.
static EAStringC::StaticStringHelperT sStringPoolData[StringPool::KU_CONSTANT_COUNT] = {
    {{1, strlen("__proto__"), 1, 0}, "__proto__"},
    {{1, strlen("_alpha"), 1, 0}, "_alpha"},
    {{1, strlen("_currentframe"), 1, 0}, "_currentframe"},
    {{1, strlen("_down"), 1, 0}, "_down"},
    {{1, strlen("_droptarget"), 1, 0}, "_droptarget"},
    {{1, strlen("_focusrect"), 1, 0}, "_focusrect"},
    {{1, strlen("_framesloaded"), 1, 0}, "_framesloaded"},
    {{1, strlen("_global"), 1, 0}, "_global"},
    {{1, strlen("_height"), 1, 0}, "_height"},
    {{1, strlen("_highquality"), 1, 0}, "_highquality"},
    {{1, strlen("_left"), 1, 0}, "_left"},
    {{1, strlen("_name"), 1, 0}, "_name"},
    {{1, strlen("_quality"), 1, 0}, "_quality"},
    {{1, strlen("_right"), 1, 0}, "_right"},
    {{1, strlen("_rotation"), 1, 0}, "_rotation"},
    {{1, strlen("_soundbuftime"), 1, 0}, "_soundbuftime"},
    {{1, strlen("_target"), 1, 0}, "_target"},
    {{1, strlen("_totalframes"), 1, 0}, "_totalframes"},
    {{1, strlen("_type"), 1, 0}, "_type"},
    {{1, strlen("_up"), 1, 0}, "_up"},
    {{1, strlen("_url"), 1, 0}, "_url"},
    {{1, strlen("_visible"), 1, 0}, "_visible"},
    {{1, strlen("_width"), 1, 0}, "_width"},
    {{1, strlen("_x"), 1, 0}, "_x"},
    {{1, strlen("_xmouse"), 1, 0}, "_xmouse"},
    {{1, strlen("_xscale"), 1, 0}, "_xscale"},
    {{1, strlen("_y"), 1, 0}, "_y"},
    {{1, strlen("_ymouse"), 1, 0}, "_ymouse"},
    {{1, strlen("_yscale"), 1, 0}, "_yscale"},
    {{1, strlen("aa"), 1, 0}, "aa"},
    {{1, strlen("ab"), 1, 0}, "ab"},
    {{1, strlen("array"), 1, 0}, "array"},
    {{1, strlen("ba"), 1, 0}, "ba"},
    {{1, strlen("bb"), 1, 0}, "bb"},
    {{1, strlen("boolean"), 1, 0}, "boolean"},
    {{1, strlen("center"), 1, 0}, "center"},
    {{1, strlen("color"), 1, 0}, "color"},
    {{1, strlen("controller"), 1, 0}, "controller"},
    {{1, strlen("date"), 1, 0}, "date"},
    {{1, strlen("error"), 1, 0}, "error"},
    {{1, strlen("false"), 1, 0}, "false"},
    {{1, strlen("function"), 1, 0}, "function"},
    {{1, strlen("ga"), 1, 0}, "ga"},
    {{1, strlen("gb"), 1, 0}, "gb"},
    {{1, strlen("getRGB"), 1, 0}, "getRGB"},
    {{1, strlen("getTransform"), 1, 0}, "getTransform"},
    {{1, strlen("left"), 1, 0}, "left"},
    {{1, strlen("loadvars"), 1, 0}, "loadvars"},
    {{1, strlen("movieclip"), 1, 0}, "movieclip"},
    {{1, strlen("none"), 1, 0}, "none"},
    {{1, strlen("null"), 1, 0}, "null"},
    {{1, strlen("number"), 1, 0}, "number"},
    {{1, strlen("object"), 1, 0}, "object"},
    {{1, strlen("onData"), 1, 0}, "onData"},
    {{1, strlen("onDragOut"), 1, 0}, "onDragOut"},
    {{1, strlen("onDragOver"), 1, 0}, "onDragOver"},
    {{1, strlen("onEnterFrame"), 1, 0}, "onEnterFrame"},
    {{1, strlen("onKeyDown"), 1, 0}, "onKeyDown"},
    {{1, strlen("onKeyUp"), 1, 0}, "onKeyUp"},
    {{1, strlen("onLoad"), 1, 0}, "onLoad"},
    {{1, strlen("onMouseDown"), 1, 0}, "onMouseDown"},
    {{1, strlen("onMouseMove"), 1, 0}, "onMouseMove"},
    {{1, strlen("onMouseUp"), 1, 0}, "onMouseUp"},
    {{1, strlen("onMouseWheel"), 1, 0}, "onMouseWheel"},
    {{1, strlen("onPress"), 1, 0}, "onPress"},
    {{1, strlen("onRelease"), 1, 0}, "onRelease"},
    {{1, strlen("onReleaseOutside"), 1, 0}, "onReleaseOutside"},
    {{1, strlen("onRollOut"), 1, 0}, "onRollOut"},
    {{1, strlen("onRollOver"), 1, 0}, "onRollOver"},
    {{1, strlen("onUnload"), 1, 0}, "onUnload"},
    {{1, strlen("prototype"), 1, 0}, "prototype"},
    {{1, strlen("ra"), 1, 0}, "ra"},
    {{1, strlen("rb"), 1, 0}, "rb"},
    {{1, strlen("right"), 1, 0}, "right"},
    {{1, strlen("setRGB"), 1, 0}, "setRGB"},
    {{1, strlen("setTransform"), 1, 0}, "setTransform"},
    {{1, strlen("sound"), 1, 0}, "sound"},
    {{1, strlen("string"), 1, 0}, "string"},
    {{1, strlen("super"), 1, 0}, "super"},
    {{1, strlen("textformat"), 1, 0}, "textformat"},
    {{1, strlen("this"), 1, 0}, "this"},
    {{1, strlen("true"), 1, 0}, "true"},
    {{1, strlen("undefined"), 1, 0}, "undefined"},
    {{1, strlen("xMax"), 1, 0}, "xMax"},
    {{1, strlen("xMin"), 1, 0}, "xMin"},
    {{1, strlen("XML"), 1, 0}, "XML"},
    {{1, strlen("yMax"), 1, 0}, "yMax"},
    {{1, strlen("yMin"), 1, 0}, "yMin"},
};

// ARTIST 0x8324E4F4 and 0x8324E4F8. The intern table owns its chains.
AptString** StringPool::spPool = 0;
int32_t StringPool::spPoolSize = 0;

namespace
{
    EA::Thread::AtomicUint32 gStringPoolTableLock;  // ARTIST 0x8324E7D4
}

// ARTIST @0x82AE3630: publish the static names, then allocate the bucket table.
void StringPool::Initialize(int nBucketCount)
{
    while (!gStringPoolTableLock.SetValueConditional(1, 0)) {}
    for (int32_t i = 0; i < KU_CONSTANT_COUNT; ++i)
    {
        if (!saConstant[i].IsValid())
            saConstant[i].Validate();
        saConstant[i] = sStringPoolData[i];
    }

    spPool = static_cast<AptString**>(gpNonGCPoolManager->Allocate(sizeof(AptString*) * nBucketCount));
    std::memset(spPool, 0, sizeof(AptString*) * nBucketCount);
    spPoolSize = nBucketCount;
    gStringPoolTableLock.SetValue(0);
}

// ---------------------------------------------------------------------------
// FindOrCreate -- the pool-string INTERNER (XB1 sub_140838AE0; the x64-primary
// Apt rung). Every serialized constant-pool string resolves through here (the
// _parseStream Push/DefineDictionary entry resolution), NOT through a plain
// temporary AptString::Create: an interned string enters the string-pool bucket
// chain ONCE with a chain-held reference (AddRef on insert) plus a GC root, so
// it outlives the deferred-release drain for the life of the pool. A temp
// Create'd copy is queued in gValuesToRelease when its node is a RECYCLED
// free-list allocation and dies at the next drain, dangling every dictionary
// slot that held it (the 2026-07-09 'BuildName'/'Initialize' pool-string death
// storm: onLoad's method names resolved to recycled corpses, so component
// registration broke after the first drain).
//
// TWIN PROOF (2026-08-07 audit): XB1 sub_140838AE0 IS StringPool::GetFromPool
// @0x82AF2F68 on the x64 rung. Same lock word (dword_14147A5A0 == X360
// unk_8324E7D4), same probe (bucket = hash % count; the 16-bit hash cached at
// record+6 short-circuits, the byte compare decides), same miss path (fresh
// node + cached hash + bucket-head link + vtbl[0] AddRef + GCRootCount+1 under
// the GC flag lock), same clamped incGCRoot on a hit. The hash the XB1 inlines
// (h = 403 * (h ^ tolower(c)), seed 0x9DC5, zero collapses to 0x4567) is
// exactly EAStringC::CalculateHashValue's 16-bit fold (403 == low-16 of the
// FNV prime 0x01000193, 0x9DC5 == low-16 of the FNV basis), which the X360
// body calls by name. ONE body (GetFromPool below) serves both names; the XB1
// probes the table unconditionally (StringPool::Initialize, from
// AptCommonInitialize, precedes the first intern on every rung), so no
// pre-Initialize arm exists to model.
// ---------------------------------------------------------------------------
AptString* StringPool::FindOrCreate(const char* pName)
{
    return GetFromPool(pName);
}

// ---------------------------------------------------------------------------
// ReleaseString (XB1 sub_14083F2A0) -- HOMED 2026-07-10 (retiring the {} stub):
// the INVERSE of FindOrCreate's hit path, called by _parseStream's unresolve
// direction per released pool string.
//
// TWIN PROOF (2026-08-07 audit): XB1 sub_14083F2A0 IS StringPool::RemoveFromPool
// @0x82AD8C98 on the x64 rung. Same lock word (dword_14147A5A0 == X360
// unk_8324E7D4), same pinned check (GC-root count 63 left alone), same decGCRoot
// (the (v4-1)<<18 merge under the GC flag lock), and on the last rooted use
// (pre-decrement count 1) the same bucket unlink -- bucket derived from the
// 16-bit hash CACHED in the string record (XB1 *(m_pData+6) % count; every
// interned node stores it on insert) -- then the chain's owning Release (vtbl[1],
// the XB1 (*(*a1+8))(a1)). One body (RemoveFromPool below) serves both names.
// ---------------------------------------------------------------------------
void StringPool::ReleaseString(AptString* pString)
{
    if (pString == 0)   // host guard: the engine never unresolves a null slot
        return;
    RemoveFromPool(pString);
}

// ARTIST 0x8324E4FC and 0x8324E8E8. The temporary list owns its own lock.
AptString* StringPool::spFirstFree = 0;
EA::Thread::AtomicUint32 StringPool::sTemporaryLock;

void StringPool::ClearTemporaryPool()
{
    while (!sTemporaryLock.SetValueConditional(1, 0)) {}
    while (spFirstFree)
    {
        AptString* const pNext = spFirstFree->GetNext();
        spFirstFree->DestroyGCPointers();
        delete spFirstFree;
        spFirstFree = pNext;
    }
    sTemporaryLock.SetValue(0);
}

// ---------------------------------------------------------------------------
// GetFromPool @0x82AF2F68 -- intern an AS name into the string pool.
//
// Hash pName (EAStringC::CalculateHashValue) to a bucket, then walk that bucket's
// mpNext chain for a node whose cached hash + buffer match. On a HIT, GC-root the
// existing node (incGCRoot, unless it is already permanently pinned at MAX_GCROOT)
// and return it. On a MISS, allocate a fresh pooled AptString holding pName, cache
// its hash, prepend it to the chain, AddRef + incGCRoot it, and return it.
//
// The whole probe/insert runs under the pool-table lock (X360 unk_8324E7D4 ==
// XB1 dword_14147A5A0 -- see the FindOrCreate twin proof above).
// ---------------------------------------------------------------------------
AptString* StringPool::GetFromPool(const char* pName)
{
    while (!gStringPoolTableLock.SetValueConditional(1, 0)) {}
    const uint16_t hash = EAStringC::CalculateHashValue(pName);
    const uint16_t bucket = hash % spPoolSize;
    AptString* pNode = spPool[bucket];
    while (pNode != 0)
    {
        EAStringC* pKey = pNode->GetInternalString();
        if (pKey->GetHashValue() == hash && pKey->Equal(pName))
        {
            if (pNode->getGCRoot() != AptValue::MAX_GCROOT)
                pNode->incGCRoot();
            gStringPoolTableLock.SetValue(0);
            return pNode;
        }

        pNode = pNode->mpNext;
    }

    pNode = AptString::Create("");
    pNode->str = pName;
    pNode->str.CalculateHashValue();
    pNode->mpNext = spPool[bucket];
    spPool[bucket] = pNode;
    pNode->AddRef();
    pNode->incGCRoot();
    gStringPoolTableLock.SetValue(0);
    return pNode;
}

// ---------------------------------------------------------------------------
// RemoveFromPool @0x82AD8C98 -- drop one GC-root reference to a pooled AptString.
//
// Under the pool-table lock: a value whose root count is MAX_GCROOT is a permanently
// pinned constant -- left untouched. Otherwise decGCRoot; and when the original root
// count was exactly 1 (so it has now reached 0) the node is unlinked from its bucket
// chain and Release()'d (X360 vtable slot +4). Any higher root count just decrements.
// ---------------------------------------------------------------------------
void StringPool::RemoveFromPool(AptString* pValue)
{
    while (!gStringPoolTableLock.SetValueConditional(1, 0)) {}

    const uint32_t oldRoot = pValue->getGCRoot();
    if (oldRoot == AptValue::MAX_GCROOT)
    {
        gStringPoolTableLock.SetValue(0);
        return;
    }

    pValue->decGCRoot();
    if (oldRoot != 1)
    {
        gStringPoolTableLock.SetValue(0);
        return;
    }

    const uint16_t hash = pValue->GetInternalString()->GetHashValue();
    const uint16_t bucket = hash % spPoolSize;
    AptString* pCurrent = spPool[bucket];
    if (pCurrent == pValue)
    {
        spPool[bucket] = pValue->mpNext;
        pValue->Release();
        gStringPoolTableLock.SetValue(0);
        return;
    }

    while (pCurrent->mpNext != pValue)
        pCurrent = pCurrent->mpNext;

    pCurrent->mpNext = pValue->mpNext;
    pValue->Release();
    gStringPoolTableLock.SetValue(0);
}

// ---------------------------------------------------------------------------
// Teardown @0x82AE3720 -- the Apt-shutdown counterpart of Initialize.
//
// Under the pool-table lock: for every bucket, Release() each node in its mpNext
// chain; when a bucket held any nodes, drain the GC deferred-release vector
// (gValuesToRelease) so the just-Released values are actually reclaimed. Then free
// the bucket array back to the pool, zero the count, and reset the interned AS-name
// table (saConstant) to empty strings (X360 stores the empty-string sentinel into
// each of the 88 slots).
// ---------------------------------------------------------------------------
void StringPool::Teardown()
{
    while (!gStringPoolTableLock.SetValueConditional(1, 0)) {}

    for (int32_t i = 0; i < spPoolSize; ++i)
    {
        bool removed = false;
        AptString* pNode = spPool[i];
        while (pNode != 0)
        {
            AptString* const pNext = pNode->mpNext;
            pNode->Release();
            pNode = pNext;
            removed = true;
        }
        if (removed)
            gpValuesToRelease->ReleaseValues();
    }

    gpNonGCPoolManager->Deallocate(spPool, sizeof(AptString*) * spPoolSize);
    spPoolSize = 0;
    for (int32_t i = 0; i < KU_CONSTANT_COUNT; ++i)
        saConstant[i].ClearConstantValue();
    gStringPoolTableLock.SetValue(0);
}
