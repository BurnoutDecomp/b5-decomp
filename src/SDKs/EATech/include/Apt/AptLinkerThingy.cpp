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
    volatile long* const pCount = reinterpret_cast<volatile long*>(&pData->mnRefCount);
    const long nCount = _InterlockedIncrement(pCount);
    return static_cast<int>(nCount);
}

int AptSharedPtrDecRef(AptLinkerThingy* pData)
{
    volatile long* const pCount = reinterpret_cast<volatile long*>(&pData->mnRefCount);
    const long nCount = _InterlockedDecrement(pCount);
    return static_cast<int>(nCount);
}

void AptSharedPtrDelete(AptLinkerThingy* pData)
{
    delete pData;
}
