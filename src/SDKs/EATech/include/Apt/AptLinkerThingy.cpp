#include "SDKs/EATech/include/Apt/AptLinkerThingy.h"

#include <xtl.h>   // _InterlockedIncrement / _InterlockedDecrement

// ARTIST @0x82ADBF58. The member retains a copy, then the constructor's
// by-value parameter releases its own reference.
AptLinkerThingy::AptLinkerThingy(AptFilePtr file, AptCIH* pCIH)
    : mnRefCount(0), mpFile(file), mpCIH(pCIH), mbLinked(false)
{
}

int AptSharedPtrIncRef(AptLinkerThingy* pData)
{
    return static_cast<int>(_InterlockedIncrement(reinterpret_cast<volatile long*>(&pData->mnRefCount)));
}

int AptSharedPtrDecRef(AptLinkerThingy* pData)
{
    return static_cast<int>(_InterlockedDecrement(reinterpret_cast<volatile long*>(&pData->mnRefCount)));
}

void AptSharedPtrDelete(AptLinkerThingy* pData)
{
    delete pData;
}
