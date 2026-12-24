#include "GameShared/Jobs/RadixSort/RadixSortJob.h"
#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <algorithm>
#include "types.hpp"

// ARTIST82AD2818..82AD28B8. The name is historical:82AD28B0 calls
// std::_Sort<u64*,int>, over the complete unsigned records, in place.
void RadixSortJob::Execute(SortInfo* lpData)
{
    // The two 64-bit addresses are compared as pointers (0x82AD2830 cmplw).
    u64* lpaKeys    = reinterpret_cast<u64*>(static_cast<uintptr_t>(lpData->mu64KeyInAddress));
    u64* lpaKeysOut = reinterpret_cast<u64*>(static_cast<uintptr_t>(lpData->mu64KeyOutAddress));
    if (!(lpaKeys == lpaKeysOut))
    {
        CGS_JOB_ASSERT_LOG("D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\RadixSort\\RadixSortJob.cpp", 64,
                           "key_in == key_out");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG("D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\RadixSort\\RadixSortJob.cpp", 64,
                           "key_in == key_out");
        CGS_JOB_ASSERT_BREAK();
    }
    std::sort(lpaKeys, lpaKeys + lpData->mu16Count);
}
