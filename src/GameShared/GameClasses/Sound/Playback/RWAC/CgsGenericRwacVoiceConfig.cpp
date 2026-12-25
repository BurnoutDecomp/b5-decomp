#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacVoiceConfig.h"

namespace CgsSound
{
namespace Playback
{
    void* GenericRwacVoiceConfig::operator new(size_t auSize, Environment& arEnvironment)
    {
        return arEnvironment.Allocate(auSize, 4, "GenericRwacVoiceConfig");
    }

    void GenericRwacVoiceConfig::operator delete(void* /*apMemory*/,
                                                  Environment& /*arEnvironment*/)
    {
    }
}
}
