#include "SDKs/Realmc/RealmcIfaceSetActiveCardTask.h"

#include "SDKs/Realmc/RealmcCore.h"
#include "SDKs/Realmc/RealmcCardData.h"
#include "SDKs/Realmc/RealmcIfaceMessageSetActiveCardDone.h"
#include "SDKs/Realmc/RealmcMessageQueue.h"

#include <new>

namespace RealmcIface
{

SetActiveCardTask::SetActiveCardTask(RealmcCore::MessageQueue* pMessageQueue,
                                     RealmcCore::MemcardState* pMemcardState,
                                     XenonUtil::State* pState,
                                     const GameInfo* pGameInfo,
                                     s32 iField18, s32 iField1C, s32 iField20, u8 uField24)
    : XenonRunnableTask(pMessageQueue, pMemcardState, pState)
    , mpGameInfo(pGameInfo)
    , miField18(iField18)
    , miField1C(iField1C)
    , miField20(iField20)
    , muField24(uField24)
{
}

SetActiveCardTask::~SetActiveCardTask()
{
}

// ARTIST SetActiveCardTask::Execute @0x82B55018.
void SetActiveCardTask::Execute()
{
    if (miField18 == 0 || GetState()->mCardData == CardData::Empty())
        GetState()->mCardData = CardData::Empty();

    if (muField24)
    {
        switch (miField20)
        {
        case 0x100:
            GetState()->muContentFlags = 0x100;
            break;
        case 0x200:
            GetState()->muContentFlags = 0x200;
            break;
        default:
            GetState()->muContentFlags = 0;
            break;
        }
    }

    void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(MessageSetActiveCardDone));
    SendMessage(lpMemory ? new (lpMemory) MessageSetActiveCardDone(0, 0) : 0, 0);
}

} // namespace RealmcIface
