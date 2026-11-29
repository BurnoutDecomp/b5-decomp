// ===========================================================================
// EATech Apt -- AptFloat out-of-line bodies (X360 AptFloat::Create @0x82AE7C08 +
// the reference shape; mirror of AptInteger -- see AptInteger.cpp for the shared
// free-list spin-lock leaf + the base-ctor deferred-release note).
// ===========================================================================

// XDK size optimization matches ARTIST at 0x82AE5EE0.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif

#include "SDKs/EATech/include/Apt/AptValue/AptFloat.h"
#include "eathread/eathread_atomic.h"   // _InterlockedExchange (the free-list spin lock)
#include "SDKs/EATech/include/Apt/AptValue/AptGCReleaseVector.h"

AptFloat* AptFloat::spFirstFree = 0;

namespace
{
    EA::Thread::AtomicUint32 gAptFloatFreeListLock;
}

// Reuse a pooled value without reconstructing its GC registration.
AptFloat* AptFloat::Create(const float fValue)
{
    if (spFirstFree)
    {
        while (!gAptFloatFreeListLock.SetValueConditional(1, 0)) {}
        AptFloat* pValue = spFirstFree;
        if (pValue)
        {
            pValue->SetReleaseAtEnd();
            gpValuesToRelease->PushValue(pValue);
            spFirstFree = pValue->mpNextFree;
            pValue->mfValue = fValue;
            gAptFloatFreeListLock.SetValue(0);
            return pValue;
        }
        gAptFloatFreeListLock.SetValue(0);
    }

    return new AptFloat(fValue);
}

void AptFloat::Destroy()
{
    while (!gAptFloatFreeListLock.SetValueConditional(1, 0)) {}
    mpNextFree = spFirstFree;
    spFirstFree = this;
    gAptFloatFreeListLock.SetValue(0);
}

void AptFloat::ClearPool()
{
    while (!gAptFloatFreeListLock.SetValueConditional(1, 0)) {}
    while (spFirstFree)
    {
        AptFloat* const pNext = spFirstFree->mpNextFree;
        spFirstFree->DestroyGCPointers();
        delete spFirstFree;
        spFirstFree = pNext;
    }
    gAptFloatFreeListLock.SetValue(0);
}
