#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceBasePool.h"

namespace CgsResource
{
    // ARTIST828D9418 broadcasts the handle and complete three-word resource value.
    void BaseResourcePtr::Propogate()
    {
        CGS_ASSERT_STREAM_AT(mHandle.mpSourceEntry != 0,
            "ERROR: Resource pointer has not been initialized\n",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourcePtr.cpp", 72);
        for (BaseResourcePtr* lpNode = mpNext; lpNode != this; lpNode = lpNode->mpNext)
        {
            lpNode->mHandle = mHandle;
            const SmallResource* lpResource = static_cast<const SmallResource*>(mHandle.mpResourceMemory);
            lpNode->mResourceMemory = *lpResource;
        }
    }

    // ARTIST828D93A0 reads the source value unconditionally, then relinks aliases.
    void BaseResourcePtr::CreateFromHandle(const ResourceHandle* lpSrcHandle)
    {
        // DWARF CgsResourcePtr.cpp:40 calls RemoveFromCurrentList and AddToNewList; ARTIST 0x828D93A0 re-reads the
        // stored handle's resource pointer for the three-word copy, then unlinks (next first) and relinks.
        mHandle = *lpSrcHandle;
        mResourceMemory = *mHandle.GetResource();
        RemoveFromCurrentList();
        if (mHandle.mpSourceEntry != 0)
            AddToNewList(&mHandle.mpSourceEntry->mPtr);
    }
}
