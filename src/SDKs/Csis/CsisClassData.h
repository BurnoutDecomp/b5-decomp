// ARTIST native Csis ABI; DecFIGS corroborates member/signature names.
#ifndef CSIS_CLASSDATA_H
#define CSIS_CLASSDATA_H

#include "SDKs/Csis/CsisDefinition.h"
#include "SDKs/Csis/CsisSLinkList.h"
#include "coreallocator/icoreallocator_interface.h"

// DWARF csisi.h:33. The allocator Csis::System::SetAllocator installs; ARTIST's ClassData::DecRefInline and
// Class::CreateInstanceFast read it directly (0x82B0F574, 0x82B0FCDC: `lwz r3,-0x16fc(r11)` from 0x8324E904).
extern EA::Allocator::ICoreAllocator* gpCoreAllocator;

namespace Csis
{

union Parameter;

struct ClassDataClient
{
    typedef void (*NotifyFn)(Parameter* pParameter, void* pContext);

    ClassDataClient* mpNext;     // +0x0  forward link (0 == end)
    ClassDataClient* mpPrev;     // +0x4  back link
    NotifyFn         mpfnNotify; // +0x8  callback
    void*            mpContext;  // +0xC  callback context
};

// DWARF csisi.h:42. The state behind a Csis::Class handle: Csis::Class (csis.h:1008) is the opaque public type and
// ARTIST hands `this` straight to ClassData::SendParameters (0x82B0F5D4), so a Class* is a ClassData*.
struct ClassData
{
    CsisDef::ClassDesc* GetClassDesc() const { return mpClassDesc; } // csisi.h:46

    void SendParameters(Parameter* pParameter);                     // csisi.h:54

    void AddRefInline() { ++mRefCount; }                            // csisi.h:56

    // csisi.h:61. The last reference frees the record through the allocator (ARTIST 0x82B0F56C..0x82B0F594).
    void DecRefInline()
    {
        if (--mRefCount == 0)
        {
            if (gpCoreAllocator)
                gpCoreAllocator->Free(this, 0);
        }
    }

    CsisDef::ClassDesc* mpClassDesc;     // +0x0  csisi.h:91
    s32                    mRefCount;       // +0x4  csisi.h:95
    CListDStack            mUpdateClients;  // +0x8  csisi.h:102
    CListDStack            mDestroyClients; // +0xC  csisi.h:104
};

} // namespace Csis

#endif // CSIS_CLASSDATA_H

CGS_STATIC_ASSERT(sizeof(Csis::ClassData) == 16, "ARTIST class data");
CGS_STATIC_ASSERT(sizeof(Csis::ClassDataClient) == 16, "ARTIST class data client");
CGS_STATIC_ASSERT(offsetof(Csis::ClassDataClient, mpfnNotify) == 8, "ARTIST data callback");
CGS_STATIC_ASSERT(offsetof(Csis::ClassData, mUpdateClients) == 8, "ARTIST update list");