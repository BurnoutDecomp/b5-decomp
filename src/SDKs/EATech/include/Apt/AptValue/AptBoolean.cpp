// ===========================================================================
// EATech Apt -- AptBoolean out-of-line bodies (X360 AptBoolean::Create @0x82AD5390
// + the reference shape). Two shared singletons; Create returns the matching one.
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"
#include <new>   // placement new

AptBoolean* AptBoolean::spBooleanFalse = 0;
AptBoolean* AptBoolean::spBooleanTrue  = 0;

// AptBoolean::Create @0x82AD5390 (36 B, out of line): the matching shared singleton. Its only
// ARTIST callers outside the Apt unit are the Gui unit's two calls (0x82849960 GetCircleButtonAsSelect,
// 0x8284ADD8 SetObjectVariableBoolean); every Apt caller inlines it.
AptBoolean* AptBoolean::Create(const bool bValue)
{
    return bValue == true ? spBooleanTrue : spBooleanFalse;
}

// Create the two shared singletons -- called by AptValueInitialize (AptInit.cpp
// @0x82B02800) after AptAllocatorInitialize wires gpNonGCPoolManager; the
// null-pool guard keeps a pre-boot call inert (the singletons come up with the
// runtime).
void AptBoolean::Initialize()
{
    if (gpNonGCPoolManager == 0)
        return;
    if (spBooleanFalse == 0)
    {
        void* lpMem = gpNonGCPoolManager->Allocate(sizeof(AptBoolean));
        if (lpMem != 0)
            spBooleanFalse = ::new (lpMem) AptBoolean(false);
    }
    if (spBooleanTrue == 0)
    {
        void* lpMem = gpNonGCPoolManager->Allocate(sizeof(AptBoolean));
        if (lpMem != 0)
            spBooleanTrue = ::new (lpMem) AptBoolean(true);
    }
}

void AptBoolean::Shutdown()
{
    if (spBooleanTrue != 0)
    {
        spBooleanTrue->~AptBoolean();
        gpNonGCPoolManager->Deallocate(spBooleanTrue, sizeof(AptBoolean));
        spBooleanTrue = 0;
    }
    if (spBooleanFalse != 0)
    {
        spBooleanFalse->~AptBoolean();
        gpNonGCPoolManager->Deallocate(spBooleanFalse, sizeof(AptBoolean));
        spBooleanFalse = 0;
    }
}
