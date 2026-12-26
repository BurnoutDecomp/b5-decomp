// ===========================================================================
// EATech Apt -- AptInteger out-of-line bodies. Reconstructed from the X360 ARTIST
// (AptInteger::Create @0x82AE7D48, AptInteger::Destroy @0x82AD77C0).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"
#include "eathread/eathread_atomic.h"   // _InterlockedExchange (the free-list spin lock)
#include "SDKs/EATech/include/Apt/AptValue/AptGCReleaseVector.h"

AptInteger* AptInteger::spFirstFree = 0;

namespace
{
    EA::Thread::AtomicInt32 MutexIntegerPool(0);   // ARTIST 0x8324E718, start-up initialiser 0x82C71E80; PS3's name
}

// Reuse a pooled value without reconstructing its GC registration.
AptInteger* AptInteger::Create(const int nValue)
{
    if (spFirstFree)
    {
        while (!MutexIntegerPool.SetValueConditional(1, 0)) {}
        AptInteger* pValue = spFirstFree;
        if (pValue)
        {
            pValue->SetReleaseAtEnd();
            gpValuesToRelease->PushValue(pValue);
            spFirstFree = pValue->mpNextFree;
            pValue->mnValue = nValue;
            MutexIntegerPool.SetValue(0);
            return pValue;
        }
        MutexIntegerPool.SetValue(0);
    }

    return new AptInteger(nValue);
}

void AptInteger::Destroy()
{
    while (!MutexIntegerPool.SetValueConditional(1, 0)) {}
    mpNextFree = spFirstFree;
    spFirstFree = this;
    MutexIntegerPool.SetValue(0);
}

void AptInteger::ClearPool()
{
    while (!MutexIntegerPool.SetValueConditional(1, 0)) {}
    while (spFirstFree)
    {
        AptInteger* const pNext = spFirstFree->mpNextFree;
        spFirstFree->DestroyGCPointers();
        delete spFirstFree;
        spFirstFree = pNext;
    }
    MutexIntegerPool.SetValue(0);
}
