#include "rw/audio/core/EaLayer3Dec.h"

namespace rw
{
namespace audio
{
namespace core
{

// ARTIST 0x82B95EA8
bool EaLayer32PcmDec::CreateInstanceEvent(Decoder *pDecoder)
{
    return CreateInstance(pDecoder, 1);
}

} // namespace core
} // namespace audio
} // namespace rw
