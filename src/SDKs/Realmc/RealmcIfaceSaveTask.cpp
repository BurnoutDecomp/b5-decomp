#include "SDKs/Realmc/RealmcIfaceSaveTask.h"

#include "SDKs/Realmc/RealmcCore.h"
#include "SDKs/Realmc/RealmcMemcardState.h"
#include "SDKs/Realmc/RealmcMessageQueue.h"
#include "SDKs/Realmc/RealmcTrc.h"
#include "SDKs/Realmc/RealmcIfaceMessageSaveDone.h"
#include "SDKs/Realmc/RealmcCoreMessageClear.h"

#include <new>

namespace RealmcIface
{

SaveTask::SaveTask(RealmcCore::MessageQueue* pMessageQueue,
                   RealmcCore::MemcardState* pMemcardState,
                   XenonUtil::State* pState,
                   const GameInfo* pGameInfo,
                   const SaveInfo& rSaveInfo,
                   s32 iNumEntries,
                   const LoadEntryInfo* pEntries,
                   s32 iFlags,
                   const TitleInfo& rTitleInfo)
    : XenonRunnableTask(pMessageQueue, pMemcardState, pState)
    , mpGameInfo(pGameInfo)
    , miNumEntries(iNumEntries)
    , maEntries()
    , mSaveInfo(rSaveInfo)
    , mTitleInfo(rTitleInfo)
    , miFlags(iFlags)
{
    for (s32 i = 0; i < miNumEntries; ++i)
        maEntries[i] = pEntries[i];
}

// ARTIST SaveTask::DisplayTcrMessages @0x82B56380.
void SaveTask::DisplayTcrMessages(const s32* pCardStatus)
{
    // Status 3 shares the 6..8 message (ARTIST 0x82B563B4 branches to the id 17 block).
    switch (*pCardStatus)
    {
    case 1:
    case 2:
    {
        const RealmcCore::Trc lTrc(16, 3, reinterpret_cast<const char16_t*>(mSaveInfo.mContentName.GetTitle()));
        void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageTrc));
        SendMessage(lpMemory ? new (lpMemory) RealmcCore::MessageTrc(lTrc, *pCardStatus) : 0, 0);
        break;
    }
    case 4:
    {
        const RealmcCore::Trc lTrc(22, 3);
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
    case 3:
    case 6:
    case 7:
    case 8:
    {
        const RealmcCore::Trc lTrc(17, 3, GetCardName());
        void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageTrc));
        SendMessage(lpMemory ? new (lpMemory) RealmcCore::MessageTrc(lTrc, *pCardStatus) : 0, 0);
        break;
    }
    }
}

// ARTIST SaveTask::Execute @0x82B56620.
void SaveTask::Execute()
{
    s32 liResult = 4;
    s32 liCardStatus = 0;

    mpMemcardState->SetAutosaveState((miFlags & 1) != 0);
    liCardStatus = SelectDevice(static_cast<int>(mTitleInfo.GetTitle()), miFlags, 0);
    if (liCardStatus == 7)
        liResult = 2;

    if (liCardStatus == 0)
    {
        u32 luSentTime = 0xFFFFFFFFu;
        bool lbSkipFreeSpaceCheck = false;
        XCONTENT_DATA lContentData;

        liResult = 0;
        int liCardResult = XenonUtil::OpenContainer(
            GetState(), &mSaveInfo, 1025, static_cast<int>(mTitleInfo.GetTitle()), &lContentData, 0);

        XenonUtil::CloseContainer(GetState(), &lContentData, DataBuffer());

        if (liCardResult != 9 && liCardResult != 2)
        {
            const int liPromptId = (liCardResult == 8 || liCardResult == 7) ? 25 : 14;

            // The prompt names the container that is on the card (0x82B56708), not the one about to be written.
            const RealmcCore::Trc lOverwriteTrc(
                liPromptId, 1798, reinterpret_cast<const char16_t*>(lContentData.szDisplayName), GetCardName());
            void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageTrc));
            if (2 == SendMessage(lpMemory ? new (lpMemory) RealmcCore::MessageTrc(lOverwriteTrc, 0) : 0, 0).GetValue())
            {
                if (0 == VerifyActiveCard())
                    liResult = 0;
                else
                    liResult = 1;
            }
            else
            {
                liResult = 2;
            }

            if (liResult == 0)
            {
                if (liCardResult == 8 || liCardResult == 7)
                    XenonUtil::DeleteContainer(GetState(), &lContentData);
                else
                    lbSkipFreeSpaceCheck = true;
            }
        }

        if (liResult == 0)
        {
            if (!lbSkipFreeSpaceCheck &&
                static_cast<u64>(static_cast<s64>(mSaveInfo.mContentName.GetSize())) >
                    GetState()->mCardData.maCurrent.ulDeviceFreeBytes)
            {
                liCardResult = 6;
                liResult = 1;
            }
            else
            {
                liCardResult = XenonUtil::OpenContainer(
                    GetState(), &mSaveInfo, 1539, static_cast<int>(mTitleInfo.GetTitle()), &lContentData, 0);
                if (liCardResult != 0)
                {
                    liResult = 1;
                }
                else
                {
                    void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageTrc));
                    SendMessage(lpMemory
                        ? new (lpMemory) RealmcCore::MessageTrc(
                              RealmcCore::Trc(15, 0, reinterpret_cast<const char16_t*>(mSaveInfo.mContentName.GetTitle())), 0)
                        : 0, &luSentTime);

                    liCardResult = XenonUtil::SaveFiles(
                        GetState(), &lContentData, mpGameInfo->GetThumbnail(), 1539, miNumEntries, maEntries);
                }
            }
        }

        if (liCardResult == 0)
        {
            XenonUtil::CloseContainer(
                GetState(), &lContentData, mSaveInfo.mContentInfo);
        }
        else
        {
            XenonUtil::CloseContainer(GetState(), &lContentData, DataBuffer());
        }

        if (luSentTime != 0xFFFFFFFFu)
        {
            const EA::Thread::ThreadTime luNow = EA::Thread::GetThreadTime();
            if (luNow < luSentTime + 3000)
            {
                const EA::Thread::ThreadTime luDelay = luSentTime - luNow + 3000;
                EA::Thread::ThreadSleep(&luDelay);
            }

            void* const lpClearMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageClear));
            SendMessage(lpClearMemory ? new (lpClearMemory) RealmcCore::MessageClear() : 0, 0);
        }

        liCardStatus = XenonUtil::CardResultToCardStatus(static_cast<u32>(liCardResult), GetState());
        if (liCardStatus != 0 && XenonUtil::CardExists(&GetState()->mCardData.maCurrent.DeviceID))
            liCardStatus = 8;
    }
    else if (liResult != 2)
    {
        liResult = 1;
    }

    if (liResult != 2)
    {
        liResult = 0 != liCardStatus;
        DisplayTcrMessages(&liCardStatus);
    }

    void* const lpDoneMemory = RealmcCore::AllocateMem(0, sizeof(MessageSaveDone));
    SendMessage(lpDoneMemory
        ? new (lpDoneMemory) MessageSaveDone(static_cast<u32>(liResult), mSaveInfo.mContentName.GetFileName(),
                                             static_cast<u32>(liCardStatus))
        : 0, 0);
}

} // namespace RealmcIface
