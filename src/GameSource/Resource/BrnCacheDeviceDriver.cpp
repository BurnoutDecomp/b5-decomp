#include "GameShared/GameClasses/Development/Log/CgsLogChannelOutput.h"   // CgsDev::Log::LogChannelOutput
#include "SDKs/EATech/eathread/eathread_mutex.h"                          // EA::Thread::Mutex

// Last member of DWARF's BrnResourceUnity.cpp compile unit. ARTIST keeps only its two file-scope objects: their start-up
// initialisers close the unit's block of the CRT table (0x82CD1BD8, 0x82CD1BDC), right after BrnResourceAllocator.cpp's
// allocators. No ARTIST function is named after the cache device driver. DWARF's KAC_CACHEFILEMAGICNUMBER (:50) and
// KAC_UNITCACHEFILEMAGICNUMBER (:51), both const char[5], are not recovered.
namespace BrnResource
{
    const s32 KI_CACHEFILEVERSION = 1;    // BrnCacheDeviceDriver.cpp:54
    const s32 KI_HASH_DATA_LENGTH = 32;   // BrnCacheDeviceDriver.cpp:55

    EA::Thread::Mutex              gCacheDeviceDebugMutex;         // BrnCacheDeviceDriver.cpp:57, 0x82FFA9C0, set at 0x82C5FFF0
    CgsDev::Log::LogChannelOutput  gCacheDeviceLogChannelOutput;   // BrnCacheDeviceDriver.cpp:58, 0x82F2C87C, set at 0x82C60030
}
