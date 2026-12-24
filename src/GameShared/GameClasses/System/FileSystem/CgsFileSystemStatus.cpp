#include "GameShared/GameClasses/System/FileSystem/CgsFileSystem.h"

namespace CgsFileSystem
{
    // ARTIST 0x830EA574 / 0x830EA578: each start-up initializer (0x82C70420, 0x82C70448) exchanges a zero in.
    EA::Thread::AtomicInt32 FileSystem::mDiskErrorOccured(0);
    EA::Thread::AtomicInt32 FileSystem::mReleasing(0);

    // Inlined in ResourceModule::Update82907948; CgsFileSystem.h:246.
    bool FileSystem::HasDiskErrorOccured() const
    {
        return mDiskErrorOccured.GetValueRaw() != 0;
    }

    // ARTIST828E8B20: ignore the callback index, atomically latch1, return false.
    bool FileSystem::RWDiskErrorHandler(s32)
    {
        mDiskErrorOccured.SetValue(1);
        return false;
    }
}
