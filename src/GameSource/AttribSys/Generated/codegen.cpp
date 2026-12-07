#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribarray.h"       // TypeDesc, ITypeHandler
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"    // RefSpec
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribclassprivate.h"  // ClassStaticDesc
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsysallochooks.h"      // AllocationAccounting
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h"
#include <new>

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   Attrib::Attrib_RefSpec_TypeHandler::Release @ 0x821F0300
//   Attrib::Attrib_RefSpec_TypeHandler::Retain  @ 0x821F02F8
//   Attrib::DefaultDataArea                      @ 0x821F0048
//   Attrib::TypeDesc::Lookup                     @ 0x821F00E8
//   Attrib::TypeDesc::NameToType                 @ 0x821F0150
//
// Generated AttribSys glue. The RefSpec handler retains/releases ref-spec values;
// DefaultDataArea hands back the shared zero-initialised default block for any type
// up to the largest generated size; TypeDesc::Lookup is the generated implicit
// binary-search over the sorted type-key table; NameToType hashes a name to a key.

namespace Attrib
{
    // ---------------------------------------------------------------------------------------
    // The generated type-handler registry, read off the image (2026-09-15, b5-decomp issue #30's
    // rival-creation crash): TypeDesc::Lookup @0x821F00E8 walks a sorted key table
    // (qword_82CDA330, count dword_82CD53AC) and returns the matching entry of a parallel
    // handler-pointer table (off_82CDA340). The ARTIST build has ONE entry:
    //     key 0x97C5113DE9BD1AD6 == StringToKey64("Attrib::RefSpec")  ->  off_82CDA348,
    // a static Attrib_RefSpec_TypeHandler whose vtable (0x82000CEC) is
    //     ~ @0x821F0308, Retain @0x821F02F8, Clone @0x821F0510, Clean @0x821F0300, Release @0x821F0300
    // (Clean and Release are the same body: `mr r3,r4 ; b Attrib::RefSpec::Clean`).
    //
    // Why it matters: Collection::Clean (run for EVERY collection by
    // CollectionExportPolicy::PrepareToDeinitialize at every vault unload) hands each node to
    // its type's handler->Clean. RefSpec::Clean releases the collection reference the RefSpec
    // cached in RefSpec::GetCollection. With this table EMPTY (the placeholder that lived here),
    // those references were never released, a vault's collections never reached refcount zero at
    // unload, Class::RemoveCollection never ran, and the class tables kept pointers into the
    // freed vault block -- the next reload of the same vehicle's vault resolved the stale entry
    // and VehicleAttribs::SetupAttribs faulted in Attrib::Instance::Instance (heap luck: it only
    // fires when the freed block has been reused).
    // ---------------------------------------------------------------------------------------
    class Attrib_RefSpec_TypeHandler : public ITypeHandler
    {
    public:
        virtual void* Retain(void* lpObj) { return lpObj; }                        // @0x821F02F8
        virtual void* Clone(void* lpObj)                                           // @0x821F0510
        {
            // The RefSpec allocation accounts for the bytes before requesting package storage.
            Attrib::AllocationAccounting(sizeof(RefSpec), true);
            void* lpBlock = CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->Malloc(sizeof(RefSpec), 0);
            return lpBlock != NULL ? new (lpBlock) RefSpec(*static_cast<const RefSpec*>(lpObj)) : NULL;
        }
        virtual void  Clean(void* lpObj)   { static_cast<RefSpec*>(lpObj)->Clean(); }   // @0x821F0300
        virtual void  Release(void* lpObj) { static_cast<RefSpec*>(lpObj)->Clean(); }   // @0x821F0300
    };

    // The registry's own variables (DWARF codegen.cpp:168 / :171 / :172 / :178; none prints `extern`, so internal
    // linkage; the key array and the handler array hold two slots). The image holds all of them initialised, not
    // const: the count at 0x82CD53AC is 1, the ids at 0x82CDA330 are { 0x97C5113DE9BD1AD6, 0 }, the handlers at
    // 0x82CDA340 are { &singleton, 0 }, and the singleton's vtable word sits at 0x82CDA348. TypeDesc::Lookup reads the
    // count and both tables from memory (0x821F00F4 / 0x821F0100 / 0x821F0148). The key type is the 64-bit
    // Attribute::Type (DWARF attribsys.h:118; ARTIST compares the whole doubleword, cmpld).
    // Remaining difference (STUCK): ARTIST addresses the count at -0x4F94 from the handler table, because the generated
    // schema vault data (KAC_ATTRIB_SCHEMA_VLT_DATA, 0x4F80 bytes at 0x82CD53B0, its size word at 0x82CD53A8; DWARF's
    // _GLOBAL__I_KAC_ATTRIB_SCHEMA_VLT_DATA_size is codegen.cpp:201) sits between the count and the id table in this
    // unit's .data. The data blob is image content that no source carries, so the displacement cannot be reproduced.
    static Attrib_RefSpec_TypeHandler Attrib_RefSpec_singleton;
    static unsigned int  kTypeHandlerCount = 1;
    static u64           kTypeHandlerIds[2] = { 0x97C5113DE9BD1AD6ull, 0 };
    static ITypeHandler* kTypeHandlers[2] = { &Attrib_RefSpec_singleton, 0 };

    // The shared default-data area; the largest generated type is 0x1D48 bytes.
    static u8 gaDefaultData[0x1D48] = {};
    static const u32 KU_MAX_DEFAULT_DATA_SIZE = 0x1D48;

    u64  StringToKey(const char* pcName);

    void* DefaultDataArea(u32 luSize)
    {
        CGS_ASSERT_AT(luSize <= KU_MAX_DEFAULT_DATA_SIZE,
            "DefaultData requested for type which is too large.",
                "..\\..\\..\\GameSource\\AttribSys\\Generated/codegen.cpp", 14 /* ARTIST 0x821F0064 */);

        return gaDefaultData;
    }

    // TypeDesc::Lookup @0x821F00E8 -- implicit binary search over the sorted key table
    // (child of node i is 2i+1 / 2i+2 by the compare), the handler table parallel to it.
    ITypeHandler* TypeDesc::Lookup(u64 luType)
    {
        if (kTypeHandlerCount == 0u)
            return NULL;
        u32 luIndex = 0;
        for (;;)
        {
            const u64 luKey = kTypeHandlerIds[luIndex];
            if (luKey == luType)
                break;
            luIndex = 2u * luIndex + (luKey < luType ? 1u : 0u) + 1u;
            if (luIndex >= kTypeHandlerCount)
                return NULL;
        }
        return (luIndex < kTypeHandlerCount) ? kTypeHandlers[luIndex] : NULL;
    }

    // TypeDesc::NameToType @0x821F0150 -- the full 64-bit key (StringToKey64); the earlier
    // u32 narrowing here was a leftover of a forked StringToKey declaration.
    u64 TypeDesc::NameToType(const char* pcName)
    {
        return StringToKey(pcName);
    }

    // ClassStaticDesc::GetTable / GetStatic (DWARF codegen.cpp:113 / :120; locals index / count :122, table :123, branch
    // :129): the generated table of static-class descriptors and its implicit binary search (the same walk as
    // TypeDesc::Lookup above). The shipped table is empty, so GetStatic is `li r3,0 ; blr` (ARTIST 0x827E2F38, folded
    // with the other `return 0` bodies; its callers ClassExportPolicy::PrepareToClean 0x8280B4D8 / Initialize 0x8280EEDC and
    // RetrieveAttribDbDataPointer call it out of line, which is why this stays a unit of its own).
    const ClassStaticDesc* ClassStaticDesc::GetTable(unsigned int& lruCount)
    {
        lruCount = 0;
        return NULL;
    }

    const ClassStaticDesc* ClassStaticDesc::GetStatic(u64 luKey)
    {
        unsigned int luCount = 0;
        const ClassStaticDesc* lpTable = GetTable(luCount);
        unsigned int luIndex = 0;
        while (luIndex < luCount)
        {
            const u64 luTableKey = lpTable[luIndex].mKey;
            if (luTableKey == luKey)
                return &lpTable[luIndex];
            luIndex = 2u * luIndex + (luTableKey < luKey ? 1u : 0u) + 1u;
        }
        return NULL;
    }
}
