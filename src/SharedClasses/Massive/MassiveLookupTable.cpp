#include "SharedClasses/Massive/MassiveLookupTable.h"

#include "types.hpp"   // uintptr_t

namespace BrnMassive
{
    void MassiveLookupTable::FixUp(void* lpBase)
    {
        _AssertLayout();
        mpItems = reinterpret_cast<MassiveLookupTableItem*>(
            reinterpret_cast<uintptr_t>(lpBase) + reinterpret_cast<uintptr_t>(mpItems));

        // ARTIST 0x8267F114 and DecFIGS MassiveLookupTable.cpp:67/PS3 thunk 0x4C20A8.
        for (s32 luItemIndex = 0; luItemIndex < miNumberItems; ++luItemIndex)
            CgsResource::GtByteSwap(mpItems[luItemIndex].mSceneID);
    }

    void MassiveLookupTable::FixDown(void* lpBase)
    {
        // ARTIST 0x8267F16C and DecFIGS MassiveLookupTable.cpp:91/PS3 thunk 0x4C20A8.
        for (s32 luItemIndex = 0; luItemIndex < miNumberItems; ++luItemIndex)
            CgsResource::GtByteSwap(mpItems[luItemIndex].mSceneID);

        mpItems = reinterpret_cast<MassiveLookupTableItem*>(
            reinterpret_cast<uintptr_t>(mpItems) - reinterpret_cast<uintptr_t>(lpBase));
    }
}
