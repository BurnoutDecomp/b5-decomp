// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. DeformationState::GetCarStateFromEntityId 0x822CC340): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationState.h"
#include <cstddef>   // offsetof
#define CGS_ARTIST_BRNDEFORMATIONSTATE_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\deformationmanager\\sharedio\\BrnDeformationState.h"
// X360-attested shape (DeformationState::GetCarStateFromEntityId @ 0x822CC340): the per-car record array
// base is this+0 with a 1712-byte stride, the car-id table is at this+47936, and the live-slot
// BitArray is at this+48048. (The private-member offset pins are checked in _AssertLayout below,
// which has member access; the public element stride is asserted here.)
CGS_STATIC_ASSERT((sizeof(BrnPhysics::Deformation::CarStateRecord) == 0x6B0), "CarStateRecord stride 1712");

// BrnPhysics::Deformation::DeformationState::GetCarStateFromEntityId @ 0x822CC340
// Reconstructed from BURNOUT_X360_ARTIST.XEX (asm authoritative). The deformation manager keeps
// a fixed pool of up to KU_MAX_DEFORMATION_MODELS(28) per-car deformation records; a parallel
// car-id table records which car owns each slot, and a BitArray marks the live slots. This is the
// "find the live record owning this car" lookup:
//   - GetFirstNonZeroBit() finds the first live slot (the X360 inlines the BitArray's
//     field*64 + (63 - clz64(field & -field)) lowest-set-bit idiom; the committed
//     BitArray<28>::GetFirstNonZeroBit reproduces it value-identically, returning -1 when none
//     or when the computed bit is out of range -- matching the asm's `>= 28 || < 0` -> return 0).
//   - for each live slot it compares maCarIds[slot] (a 32-bit word at this + 47936 + 4*slot)
//     against luCarId; on a match it returns &maCarStates[slot] (this + 1712*slot).
//   - GetNextNonZeroBit(slot) advances to the next live slot (the asm's within-field bit walk
//     + field-crossing), returning -1 when the pool is exhausted -> the function returns nullptr.
//   - each visited slot index is asserted < KU_MAX_DEFORMATION_MODELS (the X360 baked
//     "liCarLoop < (int32_t)KU_MAX_DEFORMATION_MODELS", BrnDeformationState.h:109) -- a
//     non-gating tripwire that never trips for a valid bit index.
// The X360 return is a pointer (ABI-returned record address); modelled as the CarStateRecord* the
// member-by-name access yields, nullptr for the not-found case (the asm's `li r3,0`).

namespace BrnPhysics
{
namespace Deformation
{
    void DeformationState::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(DeformationState, maCarStates) == 0), "maCarStates @0");
        CGS_STATIC_ASSERT((offsetof(DeformationState, maCarIds) == 47936), "maCarIds @47936");
        CGS_STATIC_ASSERT((offsetof(DeformationState, mxLiveSlots) == 48048), "mxLiveSlots @48048");
    }

    const CarStateRecord* DeformationState::GetCarStateFromEntityId(CgsSceneManager::EntityId lId) const
    {
        s32 liSlot = mxLiveSlots.GetFirstNonZeroBit();
        while (liSlot >= 0)
        {
            CGS_ASSERT_AT(liSlot < static_cast<s32>(KU_MAX_DEFORMATION_MODELS),
                       "liCarLoop < (int32_t)KU_MAX_DEFORMATION_MODELS", CGS_ARTIST_BRNDEFORMATIONSTATE_H_FILE, 109);
            if (maCarIds[liSlot] == static_cast<u32>(lId))
            {
                return &maCarStates[liSlot];
            }
            liSlot = mxLiveSlots.GetNextNonZeroBit(liSlot);
        }
        return 0;
    }
}
}
