#include "GameSource/Network/BrnNetworkInEventTypeDefs.h"

#include <cstddef>   // offsetof
namespace BrnNetwork
{
namespace BrnNetworkModuleIO
{
    void NetworkInSelectScoreboardEvent::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(NetworkInSelectScoreboardEvent, miCategory) == 0x00), "miCategory @+0x00");
        CGS_STATIC_ASSERT((offsetof(NetworkInSelectScoreboardEvent, miIndex) == 0x04), "miIndex @+0x04");
        CGS_STATIC_ASSERT((offsetof(NetworkInSelectScoreboardEvent, miVariation) == 0x08), "miVariation @+0x08");
        CGS_STATIC_ASSERT((offsetof(NetworkInSelectScoreboardEvent, meType) == 0x0C), "meType @+0x0C");
        CGS_STATIC_ASSERT((sizeof(NetworkInSelectScoreboardEvent) == 16), "queued as 16 bytes");
    }
}
} // namespace BrnNetwork
