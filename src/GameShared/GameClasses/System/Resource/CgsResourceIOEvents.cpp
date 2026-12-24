#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"

namespace CgsResource
{
namespace Events
{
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
