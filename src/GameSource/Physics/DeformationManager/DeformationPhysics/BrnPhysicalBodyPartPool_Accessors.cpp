// ============================================================================
// GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPartPool_Accessors.cpp
//
// BrnPhysics::Deformation::PhysicalBodyPartPool -- the three pool accessors the contact-spy
// bridge slice links against (via DetachedPartManager's inline wrappers):
//     GetPart (mutable) @ 0x825A0858
//     GetPart (const)   @ 0x825C1BE0   (a DISTINCT X360 body with its own assert set)
//     IsPartIndexUsed   @ 0x825A0758
// MOVED VERBATIM 2026-08-06 (bridge de-facade wave) out of the still-unmounted
// BrnPhysicalBodyPartPool.cpp (whose UpdateRWBodies/UpdateJoinedParts tail carries its own open
// closure) so these three can be on the mounted list on their own -- the established slice-TU
// pattern (BrnPhysicalBodyPartPool_Construct.cpp is the sibling precedent). Fold back into the
// home TU when it mounts.
// ============================================================================

// This slice's two functions (the mutable GetPart 0x825A0858 and IsPartIndexUsed 0x825A0758) come from the unit that
// reached CgsBitArray.h through the GameShared include root, so the file keeps the default spelling; the const GetPart
// 0x825C1BE0 (the nested spelling, BrnPhysicsUnity2's range) is defined in BrnPhysicalBodyPartPool.cpp.
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPartPool.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed bounds assert
#define CGS_ARTIST_BRNPHYSICALBODYPARTPOOL_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\deformationmanager\\deformationphysics\\BrnPhysicalBodyPartPool.h"
namespace BrnPhysics
{
namespace Deformation
{
    // ------------------------------------------------------------------------------------------
    // GetPart (mutable) @ 0x825A0858 (DWARF h:55; asserts on the header's :162 / :163)
    //   The bounds assert is STREAMED (ARTIST 0x825A0884.. : the message is built with operator<<(s32) of the index and a
    //   trailing "\n"; the test is the signed halfword against 50), then the inlined CgsBitArray "invalid index" assert of
    //   IsBitSet and the used-bit assert "mUsedParts.IsBitSet( liPartIndex )"; all non-gating. Returns &maParts[index].
    // ------------------------------------------------------------------------------------------
    PhysicalBodyPart* PhysicalBodyPartPool::GetPart(s16 li16Index)
    {
        CGS_ASSERT_STREAM_AT(li16Index < static_cast<s32>(KU_MAX_DETACHED_PARTS),
                             "Part index out of range: " << li16Index << "\n",
                             CGS_ARTIST_BRNPHYSICALBODYPARTPOOL_H_FILE, 162);
        const u32 luIndex = static_cast<u32>(li16Index);
        CGS_ASSERT_AT(mUsedParts.IsBitSet(luIndex), "mUsedParts.IsBitSet( liPartIndex )", CGS_ARTIST_BRNPHYSICALBODYPARTPOOL_H_FILE, 163);
        return &maParts[luIndex];
    }

    // GetPart (const) @ 0x825C1BE0 is defined in BrnPhysicalBodyPartPool.cpp (nested CgsBitArray.h spelling).

    // ------------------------------------------------------------------------------------------
    // IsPartIndexUsed @ 0x825A0758
    //   Single bounds assert (the inlined CgsBitArray "invalid index : N < 50", non-gating), then
    //   return the used-mask bit. The Hex-Rays `BOOL ... return ((a1 << SBYTE3(v14)) & v14) != 0`
    //   is the inlined IsBitSet bit-test.
    // ------------------------------------------------------------------------------------------
    bool PhysicalBodyPartPool::IsPartIndexUsed(s32 liIndex)
    {
        const u32 luIndex = static_cast<u32>(liIndex);
        return mUsedParts.IsBitSet(luIndex);
    }

}
}
