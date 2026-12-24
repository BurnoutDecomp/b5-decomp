#include "GameSource/Sound/Collision/BrnHingeStateCache.h"

// =============================================================================
// BrnSound::Logic::Collision::HingeStateCache — out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnHingeStateCache.h for the
// CacheNode layout and the X360-32-bit-vs-host-64-bit offset note.
//
//   HingeStateCache::Update       @ 0x826830D8
//   HingeStateCache::FindInCache  (inlined by UpdateHingingBodyParts @0x826D44D0)
//   HingeStateCache::Insert       @ 0x826831A8
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Collision
{

// ---------------------------------------------------------------------------
// HingeStateCache::Update(f32 lfTime)  @ 0x826830D8
//
//   v2 = this + 16;  v3 = 8;            ; node cursor + loop count (4 nodes/iter)
//   do {
//     if (*v2)        *v2      = (lfTime - *(v2+4))  < 0.1;  ; node[k+0]
//     if (*(v2+28))   *(v2+28) = (lfTime - *(v2+32)) < 0.1;  ; node[k+1]
//     if (*(v2+56))   *(v2+56) = (lfTime - *(v2+60)) < 0.1;  ; node[k+2]
//     if (*(v2+84))   *(v2+84) = (lfTime - *(v2+88)) < 0.1;  ; node[k+3]
//     v2 += 112; --v3;
//   } while (v3);                       ; 4 nodes x 8 iters = 32 = KU_CACHE_SIZE
//
// For every node whose validity flag is currently set, the flag stays set only
// while the node was seen within the last 0.1 seconds; otherwise it is cleared.
// This expires stale hinge-state cache entries each frame. Bodied BY NAME over
// maEvents[i] (touching mbValid / mfTimeLastSeen), not as a raw offset walk; the
// 4-nodes-per-iteration unroll is a pure X360 codegen detail and collapses to the
// flat 32-entry loop below.
// ---------------------------------------------------------------------------
// DWARF locals: KF_HINGE_ILDE_TIME (BrnCollisionStateManager.h:183), i (:185), lfAge (:189).
void HingeStateCache::Update(f32 lfTime)
{
    const f32 KF_HINGE_ILDE_TIME = 0.1f;   // 0x820ABB14
    for (u32 i = 0; i < KU_CACHE_SIZE; ++i)
    {
        if (maEvents[i].mbValid)
        {
            f32 lfAge = lfTime - maEvents[i].mfTimeLastSeen;
            maEvents[i].mbValid = lfAge < KF_HINGE_ILDE_TIME;
        }
    }
}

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
