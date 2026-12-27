#include "SDKs/Realmc/RealmcIfaceBootupCheckTask.h"

#include "SDKs/Realmc/RealmcCore.h"
#include "SDKs/Realmc/RealmcCoreMessageClear.h"
#include "SDKs/Realmc/RealmcIfaceMessages.h"
#include "SDKs/Realmc/RealmcMessage.h"
#include "SDKs/Realmc/RealmcMemcardState.h"
#include "SDKs/Realmc/RealmcMessageQueue.h"
#include "SDKs/Realmc/RealmcTrc.h"

#include <cstring>
#include <new>

namespace RealmcIface
{

BootupCheckTask::BootupCheckTask(RealmcCore::MessageQueue* pMessageQueue,
                                 RealmcCore::MemcardState* pMemcardState,
                                 XenonUtil::State* pState,
                                 const GameInfo* pGameInfo,
                                 const SaveInfo& rSaveInfo,
                                 s32 iNumEntries,
                                 const LoadEntryInfo* pEntries,
                                 const TitleInfo& rTitleInfo)
    : XenonRunnableTask(pMessageQueue, pMemcardState, pState)
    , mpGameInfo(pGameInfo)
    , mSaveInfo(rSaveInfo)
    , mTitleInfo(rTitleInfo)
    , miNumEntries(iNumEntries)
    , mpEntries(0)
{
    if (iNumEntries > 0 && pEntries)
    {
        mpEntries = new LoadEntryInfo[iNumEntries];
        std::memcpy(mpEntries, pEntries, iNumEntries * sizeof(LoadEntryInfo));
    }
}

BootupCheckTask::~BootupCheckTask()
{
    ::operator delete[](mpEntries);
}

// ARTIST BootupCheckTask::DisplayTcrMessages @0x82B55668.
void BootupCheckTask::DisplayTcrMessages(const s32* pCardStatus)
{
    // A switch on the status (ARTIST 0x82B55688..0x82B556B0 is its lowering); the status is re-read for each send.
    switch (*pCardStatus)
    {
    case 1:
    case 2:
    {
        const RealmcCore::Trc lTrc(11, 3);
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
    case 4:
    {
        const RealmcCore::Trc lTrc(22, 3);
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

// ARTIST BootupCheckTask::Execute @0x82B55980.
void BootupCheckTask::Execute()
{
    s32 liResult = 0;

    if (miNumEntries != 0)
    {
        GetState()->mCardData = CardData::Empty();
        s32 liCardStatus = SelectDevice(static_cast<int>(mTitleInfo.GetTitle()), true, 0);

        if (liCardStatus == 7)
        {
            liResult = 2;
        }
        else
        {
            if (liCardStatus == 0)
            {
                XCONTENT_DATA lContentData;
                int liCardResult = XenonUtil::OpenContainer(
                    GetState(), &mSaveInfo, 1025, static_cast<int>(mTitleInfo.GetTitle()), &lContentData, 0);
                if (liCardResult == 0)
                    liCardResult = XenonUtil::LoadFiles(GetState(), 1025, miNumEntries, mpEntries);

                XenonUtil::CloseContainer(GetState(), &lContentData, DataBuffer());

                if (liCardResult != 0 && liCardResult != 2)
                {
                    int liRetries = 2;
                    if (liCardResult != 9)
                    {
                        int liPromptId = 11;
                        if (liCardResult == 8 || liCardResult == 7)
                            liPromptId = 10;

                        void* const lpErrorMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageTrc));
                        SendMessage(lpErrorMemory
                            ? new (lpErrorMemory) RealmcCore::MessageTrc(RealmcCore::Trc(liPromptId, 3), 0) : 0, 0);

                        // Answer 2 deletes the damaged container (0x82B55B80), any other one leaves the check.
                        const RealmcCore::Trc lDeleteTrc(18, 1798);
                        void* const lpDeleteMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageTrc));
                        if (2 == SendMessage(lpDeleteMemory
                                ? new (lpDeleteMemory) RealmcCore::MessageTrc(lDeleteTrc, 0) : 0, 0).GetValue())
                        {
                            if (VerifyActiveCard() == 0)
                                XenonUtil::DeleteContainer(GetState(), &lContentData);
                            else
                                liResult = 1;
                        }
                        else
                        {
                            liResult = 2;
                        }
                    }

                    if (liResult == 0)
                    {
                        if (static_cast<u64>(static_cast<s64>(mSaveInfo.mContentName.GetSize())) >
                            GetState()->mCardData.maCurrent.ulDeviceFreeBytes)
                        {
                            liCardResult = 6;
                            liResult = 1;
                        }
                        else
                        {
                            u32 luSentTime = 0xFFFFFFFFu;
                            void* const lpCreateMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageTrc));
                            SendMessage(lpCreateMemory
                                ? new (lpCreateMemory) RealmcCore::MessageTrc(
                                      RealmcCore::Trc(15, 0, reinterpret_cast<const char16_t*>(mSaveInfo.mContentName.GetTitle())),
                                      liCardResult)
                                : 0, &luSentTime);

                            void* const lpShowMemory = RealmcCore::AllocateMem(0, sizeof(MessageShowAutosaveIcon));
                            SendMessage(lpShowMemory
                                ? new (lpShowMemory) MessageShowAutosaveIcon(true) : 0, 0);

                            liCardResult = XenonUtil::OpenContainer(
                                GetState(), &mSaveInfo, 1539, static_cast<int>(mTitleInfo.GetTitle()), &lContentData, 0);
                            do
                            {
                                --liRetries;
                                if (liCardResult == 0)
                                {
                                    liCardResult = XenonUtil::SaveFiles(
                                        GetState(), &lContentData, mpGameInfo->GetThumbnail(), 1539, miNumEntries, mpEntries);
                                    if (liCardResult == 0)
                                        XenonUtil::FlushContainer(GetState());
                                }
                            }
                            while (liRetries != 0);

                            if (liCardResult == 0)
                            {
                                XenonUtil::CloseContainer(
                                    GetState(), &lContentData, mSaveInfo.mContentInfo);
                            }
                            else
                            {
                                XenonUtil::CloseContainer(GetState(), &lContentData, DataBuffer());
                                XenonUtil::DeleteContainer(GetState(), &lContentData);
                            }

                            if (luSentTime != 0xFFFFFFFFu)
                            {
                                const EA::Thread::ThreadTime luNow = EA::Thread::GetThreadTime();
                                if (luNow < luSentTime + 3000)
                                {
                                    const EA::Thread::ThreadTime luDelay = luSentTime - luNow + 3000;
                                    EA::Thread::ThreadSleep(&luDelay);
                                }
                            }

                            void* const lpHideMemory = RealmcCore::AllocateMem(0, sizeof(MessageShowAutosaveIcon));
                            SendMessage(lpHideMemory
                                ? new (lpHideMemory) MessageShowAutosaveIcon(false) : 0, 0);

                            void* const lpClearMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::MessageClear));
                            SendMessage(lpClearMemory
                                ? new (lpClearMemory) RealmcCore::MessageClear() : 0, 0);
                        }
                    }
                }

                liCardStatus = XenonUtil::CardResultToCardStatus(static_cast<u32>(liCardResult), GetState());
                if (liCardStatus != 0 && XenonUtil::CardExists(&GetState()->mCardData.maCurrent.DeviceID))
                    liCardStatus = 8;
            }

            if (liResult != 2)
            {
                liResult = 0 != liCardStatus;
                DisplayTcrMessages(&liCardStatus);
            }
        }

        // Sent only when there were entries to check (0x82B559A8 leaves past it).
        void* const lpDoneMemory = RealmcCore::AllocateMem(0, sizeof(MessageBootupDone));
        SendMessage(lpDoneMemory
            ? new (lpDoneMemory) MessageBootupDone(static_cast<u32>(liResult)) : 0, 0);
    }
}

} // namespace RealmcIface
