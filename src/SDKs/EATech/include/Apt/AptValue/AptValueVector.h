#pragma once

// ===========================================================================
// AptValueVector: a fixed-capacity list of values that will be released later (gpValuesToRelease 0x8324E51C,
// gpAptZombieVector 0x8324E528). Capacity at +0, live count at +4, slots at +8 (constructor 0x82AE32F0).
// The interpreter's operand stack is another class with the count first: AptValuePtrStack (AptValuePtrStack.h).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptExport.h"
#include <cstddef>
#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptDefine.h"
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"
#include "SDKs/EATech/Apt/DogmaAllocator.h"   // DOGMA_PoolManager

// ---------------------------------------------------------------------------
// The global DOGMA pool that backs the operand-stack array. The X360 binary
// loads it from off_8324D808 in Shutdown. Defined in AptGlobals.cpp; wired to
// the shared DOGMA pool by AptAllocatorInitialize (AptInit.cpp @0x82ADD118).
// ---------------------------------------------------------------------------
extern DOGMA_PoolManager* gpNonGCPoolManager;   // off_8324D808

class AptValueVector
{
public:
    // ARTIST 0x82AE32F0. Construct the deferred-release vector.
    explicit AptValueVector(int32_t nCapacity);

    // ARTIST expands it where the vectors are deleted (0x82B0C2A0..0x82B0C2B0, 0x82B0ACB8..0x82B0ACC8): the slots go
    // back to the pool without a null test.
    ~AptValueVector() { gpNonGCPoolManager->Deallocate(mppItems, sizeof(AptValue*) * mnMaxValues); }

    // PopValue @ 0x82AD5350 (export 0x13D) -- take the last value without releasing it; the caller owns the reference.
    APT_EXPORT AptValue* PopValue() { return mppItems[--mnNumValues]; }

    static void* operator new(size_t size)
    {
        return gpNonGCPoolManager->Allocate(size);
    }

    static void operator delete(void* memory, size_t size)
    {
        gpNonGCPoolManager->Deallocate(memory, size);
    }

    // GetAt @0x82ADBFD0 -- mppItems[nIndex] (no bounds check; raw indexed load).
    // x64 signature parity: non-const (the x64 export's GetAt @0x140838220 takes a
    // mutable this).
    APT_EXPORT AptValue* GetAt(int32_t nIndex);

    // SetAt @0x82ADBFE0 -- mppItems[nIndex] = pValue (no bounds check).
    APT_EXPORT void      SetAt(int32_t nIndex, AptValue* pValue);

    // GetNumValues @0x82AD5228 -- the live count.
    APT_EXPORT int32_t GetNumValues() const { return mnNumValues; }

    // IsVectorFull @0x82ADC130. The x64 export returns int, not bool.
    APT_EXPORT int     IsVectorFull() const { return (mnNumValues >= mnMaxValues) ? 1 : 0; }

    void PushValue(AptValue* pValue)
    {
        if (mnNumValues >= mnMaxValues)
            pValue->ClearReleaseAtEnd();
        else
            mppItems[mnNumValues++] = pValue;
    }

    // ReleaseValues @0x82ADCF60 -- drain the deferred-release vector.
    void ReleaseValues();

    // RemoveAt @0x82ADBFF0 -- drop the element at nIndex (shift the tail down one,
    // clear the vacated top slot). NOTE: does not Release the removed value (the
    // caller owns it), matching the X360.
    APT_EXPORT void    RemoveAt(int32_t nIndex);

    int32_t     mnMaxValues;   // +0x00
    int32_t     mnNumValues;   // +0x04
    AptValue**  mppItems;      // +0x08
};
