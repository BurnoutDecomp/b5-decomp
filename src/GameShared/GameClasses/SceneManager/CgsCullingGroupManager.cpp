#include "GameShared/GameClasses/SceneManager/CgsCullingGroupManager.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsSceneManager::CullingGroupManager::SetCullingGroupPair @ 0x828AA580
//
// Behaviour-faithful to the X360 asm (store-for-store). The culling table is a
// symmetric NxN adjacency bit grid; muHeight (the backing store's +4 word) is the
// row stride. For each of the two symmetric cells (A,B) and (B,A):
//   index = muHeight * row + col
//   word  = maBits[index >> 5]      (the asm's `(index >> 5) + 3` word offset is
//                                     the 3 header words before maBits)
//   bit   = 1 << (index & 0x1F)
// lbEnabled sets the bit (`word |= bit`); otherwise it clears it (`word &= ~bit`).

namespace CgsSceneManager
{

void CullingGroupManager::SetCullingGroupPair(CullingGroup lCullGroupA, CullingGroup lCullGroupB, bool lbCullCollisions)
{
    if (lbCullCollisions)
    {
        mpCullingTable->SetBit(lCullGroupA, lCullGroupB);
        mpCullingTable->SetBit(lCullGroupB, lCullGroupA);
    }
    else
    {
        mpCullingTable->ClearBit(lCullGroupA, lCullGroupB);
        mpCullingTable->ClearBit(lCullGroupB, lCullGroupA);
    }
}

}
