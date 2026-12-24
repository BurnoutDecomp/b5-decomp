#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceBasePool.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"   // ARTIST 0x82CD2FB4..0x82CD2FC0, ahead of _mUThreadId

namespace CgsResource
{
    EA::Thread::ThreadId BaseResourcePtr::_mUThreadId = EA::Thread::GetThreadId();   // ARTIST slot 0x82CD2FC4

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

    // DWARF CgsResourcePtr.cpp:98 (ARTIST 0x828E3658): the pointer's entry streams through the Entry formatter
    // 0x828E0A10; a pointer with no source entry prints "[NULL]" (0x820F9F84).
    CgsDev::StrStreamBase& operator<<(CgsDev::StrStreamBase& lLhs, const BaseResourcePtr& lPointer)
    {
        if (lPointer.mHandle.mpSourceEntry != 0)
            return lLhs << *lPointer.mHandle.mpSourceEntry;
        lLhs << "[NULL]";
        return lLhs;
    }

    // ARTIST828D93A0 reads the source value unconditionally, then relinks aliases.
    void BaseResourcePtr::CreateFromHandle(const ResourceHandle* lpSrcHandle)
    {
        // DWARF CgsResourcePtr.cpp:40 calls RemoveFromCurrentList and AddToNewList; ARTIST 0x828D93A0 re-reads the
        // stored handle's resource pointer for the three-word copy, then unlinks (next first) and relinks.
        mHandle = *lpSrcHandle;
        mResourceMemory = *static_cast<const SmallResource*>(mHandle.mpResourceMemory);
        RemoveFromCurrentList();
        if (mHandle.mpSourceEntry != 0)
            AddToNewList(&mHandle.mpSourceEntry->mPtr);
    }
}
