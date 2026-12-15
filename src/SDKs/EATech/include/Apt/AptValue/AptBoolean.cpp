// ===========================================================================
// EATech Apt -- AptBoolean out-of-line bodies (X360 AptBoolean::Create @0x82AD5390
// + the reference shape). Two shared singletons; Create returns the matching one.
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"

AptBoolean* AptBoolean::spBooleanFalse = 0;
AptBoolean* AptBoolean::spBooleanTrue  = 0;

// AptBoolean::Create @0x82AD5390 (36 B, out of line): the matching shared singleton. Its only
// ARTIST callers outside the Apt unit are the Gui unit's two calls (0x82849960 GetCircleButtonAsSelect,
// 0x8284ADD8 SetObjectVariableBoolean); every Apt caller inlines it.
AptBoolean* AptBoolean::Create(const bool bValue)
{
    return bValue == true ? spBooleanTrue : spBooleanFalse;
}

// ARTIST 0x82AE71F0: allocate the pair if either singleton is missing.
void AptBoolean::Initialize()
{
    if (spBooleanFalse == 0 || spBooleanTrue == 0)
    {
        spBooleanFalse = new AptBoolean(false);
        spBooleanTrue = new AptBoolean(true);
    }
}

void AptBoolean::Shutdown()
{
    // ARTIST 0x82AD6E6C and 0x82AD6E94 dispatch ForceDelete through slot 0x2C.
    if (spBooleanFalse != 0)
    {
        spBooleanFalse->ForceDelete();
        spBooleanFalse = 0;
    }
    if (spBooleanTrue != 0)
    {
        spBooleanTrue->ForceDelete();
        spBooleanTrue = 0;
    }
}
