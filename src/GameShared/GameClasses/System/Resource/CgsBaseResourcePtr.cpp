#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceBasePool.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"

namespace CgsResource
{
    // BaseResourcePtr::BaseResourcePtr (ARTIST 0x82204E20) is header-inline: CgsResourcePtr.h.

    // ARTIST821F1E18.
    BaseResourcePtr::~BaseResourcePtr()
    {
        BaseResourcePtr* lpNext = mpNext;
        if (lpNext != 0) lpNext->mpPrev = mpPrev;
        BaseResourcePtr* lpPrev = mpPrev;
        if (lpPrev != 0) lpPrev->mpNext = mpNext;
        mpNext = this;
        mpPrev = this;
    }

    void BaseResourcePtr::GetResource(SmallResource* lpResource) const
    {
        *lpResource = mResourceMemory;
    }
    void BaseResourcePtr::GetResourceHandle(ResourceHandle* lpHandle) const
    {
        *lpHandle = mHandle;
    }
    ResourceHandle BaseResourcePtr::GetResourceHandle() const
    {
        return mHandle;
    }

    CgsDev::StrStreamBase& operator<<(CgsDev::StrStreamBase& lrStream, const Entry& lrEntry)
    {
        lrStream << "[";
        const u32 luTypeId = lrEntry.mpResourceType->GetCachedId();
        const ResourceHandle lHandle = lrEntry.mPtr.GetResourceHandle();
        lrStream << "ID: " << lrEntry.mID << ", Address: " << lHandle.GetResource()->GetMemoryResource()
            << ", TypeID: " << CgsDev::E_PRINTMODE_HEXONCE << luTypeId;
        lrStream << "]";
        return lrStream;
    }

    // Three-word resource assignment followed by propagation is inlined in
    // ARTIST Pool::ReAllocateMemoryForEntry828F6880 at Entry+28.
    void BaseResourcePtr::SetResource(const SmallResource* lpResource)
    {
        mResourceMemory = *lpResource;
        Propogate();
    }

    // BaseResourcePtr::IsEqual (ARTIST 0x8227D298) is header-inline: CgsResourcePtr.h.

    void BaseResourcePtr::RemoveFromCurrentList()
    {
        if (mpPrev != 0) mpPrev->mpNext = mpNext;
        if (mpNext != 0) mpNext->mpPrev = mpPrev;
        mpNext = this;
        mpPrev = this;
    }

    // ARTIST828D6230 inserts this detached node immediately before lpList.
    void BaseResourcePtr::AddToNewList(BaseResourcePtr* lpList)
    {
        CGS_ASSERT_STREAM_AT(mpNext == this && mpPrev == this,
            "ERROR: Must remove from current list before adding to new list\n",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourcePtr.h", 384);
        mpNext = lpList;
        mpPrev = lpList->mpPrev;
        lpList->mpPrev = this;
        mpPrev->mpNext = this;
    }

}
