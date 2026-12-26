#include "SDKs/EATech/include/Apt/AptSharedPtr.h"

#include <xtl.h>   // _InterlockedIncrement / _InterlockedDecrement (MSVC)

#include "SDKs/EATech/include/Apt/AptFile.h"     // AptFile + ~AptFile (Delete)
#include "SDKs/EATech/include/Apt/AptDefine.h"   // gpNonGCPoolManager (Delete frees here)

// ===========================================================================
// AptSharedPtr<AptFile> -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// SHAPE from the DWARF; BODIES store-for-store from the X360
// pseudocode + assembly. The reference count is the first 32-bit word of the
// shared pointee (the lwarx/stwcx. operate on `*pData`). On X360 the count is
// mutated under an interrupt-masked load-linked/store-conditional loop
// (mfmsr/mtmsree/lwarx/stwcx.); the host-portable equivalent is the matching
// interlocked increment/decrement, which yields the SAME post-value used by the
// delete-when-zero test.
// ===========================================================================

// ---------------------------------------------------------------------------
// AptSharedPtr<AptFile>::Dispose(AptFile*)   @0x8284D158
//
//   STUB(a1, a2, a3);                 // entry debug hook (args passed through)
//   if ( pData ) {
//       count = AptSharedPtrDecRef(pData);
//       if ( !count )
//           AptSharedPtrDelete(pData);
//   }
//   STUB(...);                        // exit debug hook
//
// The two out-of-line helpers and the bracketing debug hook are FLAGGED in the
// header (un-homed / not recoverable). Store + branch order preserved.
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// The shared AptFile reference-count primitives. The count is the first 32-bit
// word of the AptFile (mnRefCount); the console mutates it under an
// interrupt-masked lwarx/stwcx. loop, the host equivalent is the interlocked
// op, which yields the same post-value the callers test.
//
//   AptSharedPtrIncRef  @0x7E9210   AptSharedPtrDecRef  @0x7E9240
//   AptSharedPtrDelete  @0x80CC64
// ---------------------------------------------------------------------------
int AptSharedPtrIncRef(AptFile* pData)
{
    // The address and the new count are locals: with a single expression the compiler takes the function for a smaller one and
    // expands Dispose in the callers ARTIST emits before it (0x82ADF410, 0x82AE5078, 0x82AEB270 and others call 0x8284D158).
    volatile long* const pCount = reinterpret_cast<volatile long*>(&pData->mnRefCount);
    const long nCount = _InterlockedIncrement(pCount);
    return static_cast<int>(nCount);
}

int AptSharedPtrDecRef(AptFile* pData)
{
    volatile long* const pCount = reinterpret_cast<volatile long*>(&pData->mnRefCount);
    const long nCount = _InterlockedDecrement(pCount);
    return static_cast<int>(nCount);
}

void AptSharedPtrDelete(AptFile* pData)
{
    if (pData)
    {
        pData->~AptFile();
        // ARTIST frees the 0x1C-byte AptFile allocated by Load.
        gpNonGCPoolManager->Deallocate(pData, sizeof(AptFile));
    }
}
