#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"

namespace CgsResource
{
namespace Events
{
    // ARTIST 0x822770F8.
    void BundleLoaderEvent::SetFileName(const char* pcFileName)
    {
        if (pcFileName != 0)
        {
            CgsCore::StrCpy(macFileName, sizeof(macFileName), pcFileName);
        }
        else
        {
            macFileName[0] = '\0';
        }
    }

    // ARTIST 0x82661200.
    void AddPatchRequest::Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId,
                                    const char* lpcFileName, s32 liPriority)
    {
        mpUser = lpUser;
        miEventId = liEventId;
        CgsCore::StrCpy(macFileName, sizeof(macFileName), lpcFileName);
        miPriority = liPriority;
    }

    // ARTIST 0x82680278.
    void OpenStreamRequest::SetFileName(const char* lpcFileName)
    {
        if (lpcFileName == 0)
        {
            macFileName[0] = '\0';
            return;
        }
        CgsCore::StrCpy(macFileName, sizeof(macFileName), lpcFileName);
    }
}
}
