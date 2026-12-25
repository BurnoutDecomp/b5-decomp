#include "GameSource/Sound/Collision/BrnHingeStateCache.h"

// =============================================================================
// BrnSound::Logic::Collision::HingeStateCache — out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnHingeStateCache.h for the
// CacheNode layout and the X360-32-bit-vs-host-64-bit offset note.
//
//   HingeStateCache::FindInCache  (inlined by UpdateHingingBodyParts @0x826D44D0)
//   HingeStateCache::Insert       @ 0x826831A8
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Collision
{

HingeStateCache::CacheNode* HingeStateCache::FindInCache(const CacheNode::JointedPartStateEvent& lrEvent)
{
    for (u32 i = 0; i < KU_CACHE_SIZE; ++i)
    {
        if (maEvents[i].mbValid && maEvents[i].mEvent.meType == lrEvent.meType &&
            maEvents[i].mEvent.mVehicleId == lrEvent.mVehicleId)
            return &maEvents[i];
    }
    return 0;
}

// ---------------------------------------------------------------------------
// HingeStateCache::Insert(const JointedPartStateEvent&)  @ 0x826831A8  (DWARF h:214)
//
//   the first node whose mbValid (`lbz 0x10`) is clear: mbValid = 1, then the event's four words
//   (+0x00 / +0x04 / +0x08 / +0x0C); all 32 valid -> null.
// ---------------------------------------------------------------------------
HingeStateCache::CacheNode* HingeStateCache::Insert(const CacheNode::JointedPartStateEvent& lrEvent)
{
    for (u32 i = 0; i < KU_CACHE_SIZE; ++i)
    {
        if (!maEvents[i].mbValid)
        {
            maEvents[i].mbValid = true;
            maEvents[i].mEvent = lrEvent;
            return &maEvents[i];
        }
    }
    return 0;
}

} // namespace Collision
} // namespace Logic
} // namespace BrnSound
