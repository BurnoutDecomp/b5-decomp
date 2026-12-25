#pragma once

// ===========================================================================
// EATech Apt -- StringPool: the Apt temporary-string pool.
//
// MINIMAL HOME: only the static ClearTemporaryPool() entry point is declared
// here (X360 @0x82AD8E20), needed by AptGC::CleanAll's teardown. The full pool
// (the free-list walk + its node type) is its own TU; the body is supplied there.
// StringPool is forward-declared in EAString.h; this gives it the one method the
// GC teardown calls by name.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// saConstant: the interned `__proto__` property key (X360 dword_8324E580). The
// AS member-op fast path compares an assigned/looked-up member name against it to
// route the special `__proto__` slot (AptNativeHash::Set/Lookup, hash 27581).
// Declared `static const EAStringC` here; AptNativeHash.h carries a matching
// forward decl for the call sites. Defined in AptStringPool.cpp.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptExport.h"
#include "eathread/eathread_atomic.h"
#include "SDKs/EATech/include/Apt/AptString/EAString.h"   // EAStringC saConstant

class AptString;   // the pooled node (SDKs/EATech/include/Apt/AptValue/AptString.h)

class StringPool
{
public:
    // The interned AS-name TABLE (X360 dword_8324E580, 88 entries; PS3
    // _ZN10StringPool10saConstantE). Entry [0] is the "__proto__" key the AS
    // member-op fast path compares against (hash 27581); [56]=onEnterFrame,
    // [59]=onLoad, [69]=onUnload etc. drive the clip-event dispatch. The 88
    // names were extracted from the TARGET binaries: the record data block
    // sStringPoolData @0x82F733FC (stride 264, end 0x82F78EBC => 88) populated
    // by the CRT initializer sub_82C71F10 (string literals recovered from its
    // store set); StringPool::Initialize points each entry at its record.
    enum { KU_CONSTANT_COUNT = 88 };

    // Constant codes used by the native class bootstrap and name aliases.
    enum ConstantName
    {
        KU_NAME_PROTO = 0,   // "__proto__" (the reference's SC___proto__): the table's first entry
        KU_NAME_GLOBAL = 7,
        KU_NAME_AA = 29,             // the Color members, read through saConstant (0x8324E580): 0x82AF5A48
        KU_NAME_AB = 30,             // 0x82AF5AE8
        KU_NAME_ARRAY = 31,
        KU_NAME_BA = 32,             // 0x82AF5A20
        KU_NAME_BB = 33,             // 0x82AF5AC0
        KU_NAME_BOOLEAN = 34,
        KU_NAME_CENTER = 35,         // 0x82AF1990 (saConstant + 0x8c)
        KU_NAME_COLOR = 36,
        KU_NAME_CONTROLLER = 37,
        KU_NAME_DATE = 38,
        KU_NAME_ERROR = 39,
        KU_NAME_FALSE = 40,   // ARTIST 0x82AF9078 (saConstant + 0xa0)
        KU_NAME_FUNCTION = 41,
        KU_NAME_GA = 42,             // 0x82AF59F8
        KU_NAME_GB = 43,             // 0x82AF5A98
        KU_NAME_GETRGB = 44,         // 0x82AF8CE4
        KU_NAME_GETTRANSFORM = 45,   // 0x82AF8D64
        KU_NAME_LEFT = 46,           // 0x82AF19B0 (+0xb8)
        KU_NAME_MOVIECLIP = 48,
        KU_NAME_NULL = 50,
        KU_NAME_NUMBER = 51,
        KU_NAME_OBJECT = 52,
        KU_NAME_PROTOTYPE = 70,
        KU_NAME_RA = 71,             // 0x82AF59CC
        KU_NAME_RB = 72,             // 0x82AF5A70
        KU_NAME_RIGHT = 73,          // 0x82AF19A0 (+0x124)
        KU_NAME_SETRGB = 74,         // 0x82AF8C64
        KU_NAME_SETTRANSFORM = 75,   // 0x82AF8DE4
        KU_NAME_STRING = 77,
        KU_NAME_SUPER = 78,
        KU_NAME_TEXTFORMAT = 79,
        KU_NAME_THIS = 80,
        KU_NAME_TRUE = 81,    // ARTIST 0x82AF9070 (saConstant + 0x144)
        KU_NAME_UNDEFINED = 82,
        KU_NAME_XMAX = 83,   // ARTIST 0x82AF5F4C (saConstant + 0x14c)
        KU_NAME_XMIN = 84,   // 0x82AF5F68 (+0x150)
        KU_NAME_XML = 85,
        KU_NAME_YMAX = 86,   // 0x82AF5F80 (+0x158)
        KU_NAME_YMIN = 87,   // 0x82AF5F98 (+0x15c)
    };
    static EAStringC saConstant[KU_CONSTANT_COUNT];

    // GetString @PS3 0x7DF664 -- `return &saConstant[code]` (the StringCode
    // accessor the engine indexes handler names through).
    APT_EXPORT static const EAStringC* GetString(int nCode) { return &saConstant[nCode]; }

    // Initialize @0x82AE3630 -- intern the 88 AS names into saConstant + allocate
    // the string-pool bucket array (sized to the config's string-pool count).
    // Called once by AptCommonInitialize during the Apt bring-up.
    static void Initialize(int nBucketCount);

    // Teardown @0x82AE3720 -- the Apt-shutdown counterpart of Initialize: Release
    // every pooled node in every bucket chain, free the bucket array back to the
    // pool, and reset the interned AS-name table to empty. Called by AptCommonShutdown.
    static void Teardown();

    // GetFromPool @0x82AF2F68 -- intern an AS name: hash pName into a bucket chain and
    // return the pooled AptString for it, allocating + inserting (and AddRef'ing) a
    // fresh node on a miss. The returned value is GC-rooted (incGCRoot) so it survives
    // the collector. Called by AptActionInterpreter::_parseStream.
    static AptString* GetFromPool(const char* pName);

    // RemoveFromPool @0x82AD8C98 -- drop one GC-root reference to a pooled AptString;
    // permanently-pinned (root == MAX_GCROOT) values are untouched, and when the last
    // root goes away the node is unlinked from its bucket chain and Release()'d.
    static void RemoveFromPool(AptString* pValue);

    // ClearTemporaryPool @0x82AD8E20 -- release every temporary string node back
    // to its pool (the GC teardown's final step).
    static void ClearTemporaryPool();

    // FindOrCreate (XB1 sub_140838AE0) -- intern pName in the string-pool bucket
    // chain: return the existing node (GC-root bumped) or link a fresh one at the
    // bucket head (chain-AddRef'd + GC-rooted). The serialized constant-pool
    // string resolution (_parseStream) resolves every dictionary string through
    // this; the chain reference keeps pool strings alive across the deferred-
    // release drains for the life of the pool.
    static class AptString* FindOrCreate(const char* pName);

    // ReleaseString (XB1 sub_14083F2A0) -- the inverse of FindOrCreate's hit path:
    // decGCRoot the pooled string (a 63/pinned count is left alone); when the last
    // rooted use drops (pre-decrement count 1), unlink it from its intern bucket
    // chain and Release the chain's owning reference. The _parseStream unresolve
    // direction releases every dictionary string through this. Body in
    // AptStringPool.cpp.
    static void ReleaseString(class AptString* pString);

private:
    friend class AptString;
    static EA::Thread::AtomicUint32 sTemporaryLock;
    static AptString* spFirstFree;
    static AptString** spPool;
    static int32_t spPoolSize;

};
