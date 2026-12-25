#include "rw/audio/core/EaLayer3Dec.h"

namespace rw
{
namespace audio
{
namespace core
{

// ARTIST 0x82B95EA0
bool EaLayer31Dec::CreateInstanceEvent(Decoder *pDecoder)
{
    return CreateInstance(pDecoder, 0);
}

} // namespace core
} // namespace audio
} // namespace rw
