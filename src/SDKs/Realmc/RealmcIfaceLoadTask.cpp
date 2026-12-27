#include "SDKs/Realmc/RealmcIfaceLoadTask.h"

#include "SDKs/Realmc/RealmcCore.h"
#include "SDKs/Realmc/RealmcCoreMessageClear.h"
#include "SDKs/Realmc/RealmcMemcardState.h"
#include "SDKs/Realmc/RealmcMessageQueue.h"
#include "SDKs/Realmc/RealmcTrc.h"
#include "SDKs/Realmc/RealmcIfaceMessageCheckLoadedData.h"
#include "SDKs/Realmc/RealmcIfaceMessageLoadDone.h"

#include <new>

namespace RealmcIface
{

LoadTask::LoadTask(RealmcCore::MessageQueue* pMessageQueue,
                   RealmcCore::MemcardState* pMemcardState,
                   XenonUtil::State* pState,
                   const GameInfo* pGameInfo,
                   const EntryContentName& rEntryContentName,
                   s32 iNumEntries,
                   const LoadEntryInfo* pEntries,
                   s32 iFlags,
                   const TitleInfo& rTitleInfo)
    : XenonRunnableTask(pMessageQueue, pMemcardState, pState)
    , miNumEntries(iNumEntries)
    , maEntries()
    , mEntryContentName(rEntryContentName)
    , mpGameInfo(pGameInfo)
    , mTitleInfo(rTitleInfo)
    , miFlags(iFlags)
{
    for (s32 i = 0; i < miNumEntries; ++i)
        maEntries[i] = pEntries[i];
}

// ARTIST LoadTask::DisplayTcrMessages @0x82B57138.
void LoadTask::DisplayTcrMessages(const s32* pCardStatus)
{
    switch (*pCardStatus)
    {
    case 1:
    case 2:
    {
        const RealmcCore::Trc lTrc(11, 3, reinterpret_cast<const char16_t*>(mEntryContentName.GetTitle()));
        void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageTrc));
        SendMessage(lpMemory ? new (lpMemory) RealmcCore::MessageTrc(lTrc, *pCardStatus) : 0, 0);
        break;
    }
    case 3:
    {
        const RealmcCore::Trc lTrc(27, 3, GetCardName());
        void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageTrc));
        SendMessage(lpMemory ? new (lpMemory) RealmcCore::MessageTrc(lTrc, *pCardStatus) : 0, 0);
        break;
    }
    case 5:
    {
        const RealmcCore::Trc lTrc(23, 3);
        void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageTrc));
        SendMessage(lpMemory ? new (lpMemory) RealmcCore::MessageTrc(lTrc, *pCardStatus) : 0, 0);
        break;
    }
    case 6:
    case 7:
    case 8:
    {
        const RealmcCore::Trc lTrc(12, 3, GetCardName());
        void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageTrc));
        SendMessage(lpMemory ? new (lpMemory) RealmcCore::MessageTrc(lTrc, *pCardStatus) : 0, 0);
        break;
    }
    }
}

// ARTIST LoadTask::Execute @0x82B57410.
void LoadTask::Execute()
{
    s32 liResult = 4;
    int liCardResult = 0;

    mpMemcardState->SetAutosaveState((miFlags & 1) != 0);
    const int liSelectResult = SelectDevice(static_cast<int>(mTitleInfo.GetTitle()), miFlags, 0);
    if (liSelectResult == 7)
        liResult = 2;

    if (liSelectResult == 0)
    {
        XCONTENT_DATA lContentData;
        liCardResult = XenonUtil::OpenContainer(
            GetState(), &mEntryContentName, 1025, static_cast<int>(mTitleInfo.GetTitle()), &lContentData, 0);

        if (liCardResult == 0)
        {
            if (lContentData.szDisplayName[0])
                mEntryContentName.SetTitle(lContentData.szDisplayName);

            liCardResult = XenonUtil::LoadFiles(GetState(), 1025, miNumEntries, maEntries);

            void* const lpClearMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageClear));
            SendMessage(lpClearMemory ? new (lpClearMemory) RealmcCore::MessageClear() : 0, 0);

            mEntryContentName.SetTitle(lContentData.szDisplayName);

            if (liCardResult == 0)
            {
                void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(MessageCheckLoadedData));
                const RealmcCore::ResponsePtr lResponse = SendMessage(lpMemory
                    ? new (lpMemory) MessageCheckLoadedData(static_cast<u32>(miNumEntries), maEntries) : 0, 0);
                liCardResult = 0 != lResponse.GetValue() ? 8 : 0;
            }
        }

        XenonUtil::CloseContainer(GetState(), &lContentData, DataBuffer());
    }

    s32 liCardStatus = XenonUtil::CardResultToCardStatus(static_cast<u32>(liCardResult), GetState());
    if (liCardStatus != 0 && XenonUtil::CardExists(&GetState()->mCardData.maCurrent.DeviceID))
        liCardStatus = 8;

    if (liResult != 2)
    {
        liResult = 0 != liCardStatus;
        DisplayTcrMessages(&liCardStatus);
    }

    void* const lpDoneMemory = RealmcCore::AllocateMem(0, sizeof(MessageLoadDone));
    SendMessage(lpDoneMemory
        ? new (lpDoneMemory) MessageLoadDone(static_cast<u32>(liResult), liCardStatus, mEntryContentName.GetFileName(),
                                             static_cast<u32>(miNumEntries), maEntries)
        : 0, 0);
}

} // namespace RealmcIface
