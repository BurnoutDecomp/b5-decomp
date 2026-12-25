#pragma once

// ===========================================================================
// EATech Apt -- AptBoolean: the boolean ActionScript value. SHAPE verbatim from
// the LegacySrc reference. Unlike AptInteger/AptFloat it is NOT
// recycled: there are two shared singletons (spBooleanTrue / spBooleanFalse) with
// a pinned MAX_REFCOUNT, so Create just returns the matching one and AddRef/Release
// are no-ops. Bodies in AptBoolean.cpp (X360 AptBoolean::Create @0x82AD5390).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptExport.h"
#include <cstddef>   // size_t
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"   // AptValueNoGC
#include "SDKs/EATech/include/Apt/AptDefine.h"           // gpNonGCPoolManager + AptNonGC*SaveSize
#include "SDKs/EATech/Apt/DogmaAllocator.h"              // DOGMA_PoolManager::Allocate/Deallocate

void AptValueInitialize();          // AptInit.cpp @0x82B02800 -- the designated singleton bootstrap
void AptValueShutdownRemaining();   // AptValue.cpp @0x82AE3170 -- the teardown counterpart

class AptBoolean : public AptValueNoGC
{
    // The console's value-singleton bootstrap is the one external caller of the
    // protected Initialize (it builds the pinned true/false pair at Apt bring-up).
    friend void ::AptValueInitialize();
    // ...and AptValueShutdownRemaining @0x82AE3170 is the sole external caller of the
    // protected Shutdown (the teardown mirror of Initialize) -- additive friend grant,
    // symmetric to the Initialize one above.
    friend void ::AptValueShutdownRemaining();

public:
    static void* operator new(size_t size)              { return gpNonGCPoolManager->Allocate(size); }
    static void  operator delete(void* p, size_t size)  { gpNonGCPoolManager->Deallocate(p, size); }
    static void* operator new[](size_t size)            { return AptNonGCAllocSaveSize(size); }
    static void  operator delete[](void* p)             { AptValueNoGC::VerifyAptValueNoGC(); AptNonGCFreeSavedSize(p); }

    APT_EXPORT bool GetBool() const { return mbValue; }
    // Out of line in AptBoolean.cpp (D12 record, gui r51): ARTIST keeps one 36 B copy (0x82AD5390) whose only
    // callers are the two Gui calls (0x82849960, 0x8284ADD8); every Apt caller inlines it because the unity
    // (BB_runtime.Apt.cpp) includes AptBoolean.cpp before them (D12 record: the inline-or-call split is the unity's).
    APT_EXPORT static AptBoolean* Create(const bool bValue);

protected:
    AptBoolean()
        : AptValueNoGC(AptVFT_Boolean)
    {
        mbValue = false;
        setIsDefined(1);
        setRefCount(MAX_REFCOUNT);   // pinned: the singletons are never freed
    }

    static void Initialize();
    static void Shutdown();

    virtual void AddRef()  {}
    virtual void Release() {}

    APT_EXPORT virtual ~AptBoolean() {}

private:
    bool mbValue;

    static AptBoolean* spBooleanFalse;
    static AptBoolean* spBooleanTrue;

    AptBoolean(bool bVal)
        : AptValueNoGC(AptVFT_Boolean)
    {
        mbValue = bVal;
        setIsDefined(1);
        setRefCount(MAX_REFCOUNT);
    }
};
