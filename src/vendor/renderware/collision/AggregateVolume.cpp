// ===========================================================================
// rw::collision::AggregateVolume -- bounding-box queries. Reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//     GetBBox      @ 0x82BBBA10
//     GetBBoxDiag  @ 0x82BBBB58
// The PowerPC asm is authoritative. Both bodies read the aggregate's cached box
// (Aggregate::m_AABB @ +0x00) and transform it via the committed AABBox::Transform
// (rw::collision::AAB @ 0x828B6788). See AggregateVolume.hpp for layout.
// ===========================================================================

#include "vendor/renderware/collision/AggregateVolume.hpp"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (DWARF volume.h:37), filled by 0x82C73E30 (slot 0x82CD3C84)
#include "vendor/renderware/collision/AABBox.hpp"
#include "vendor/renderware/collision/Aggregate.hpp"
#include "rw/math/vpu/matrix44affine_operation.h"   // Mult (the composed transform)
#include "rw/math/vpu/vector3_operation.h"

namespace rw
{
namespace collision
{

// ---------------------------------------------------------------------------
// rw::collision::AggregateVolume::GetBBox @ 0x82BBBA10
//
// Canonical signature (DWARF aggregatevolume.h:122):
//   RwBool GetBBox(const Matrix44Affine* lpTransform, RwBool, AABBox& arBBox) const
// The RwBool second arg is part of the ABI shape but is NOT consumed by this
// body -- the asm tests r4 (the matrix pointer), not r5 (the RwBool).
//
//   r11 = *(this+0x44)              -> GetAggregate() (Volume-base union slot)
//   var_90 = aggregate->m_AABB      (4x ld/std: 32-byte cached AABBox copy)
//   if (lpTransform != NULL):
//       var_50 = Mult(this->mTransform, *lpTransform)   (committed affine Mult;
//                this transform rows @+0/0x10/0x20/0x30 broadcast against arg rows)
//       arBBox = var_90.Transform(&var_50)
//   else:
//       arBBox = var_90.Transform(&this->mTransform)    (AAB r5 = this =
//                &mTransform @ +0x00, since Volume::transform sits at +0x00)
//                                   (the result is copied into arBBox, 4x ld/std, straight from the call's buffer)
//   return 1                        (li r3,1)
// ---------------------------------------------------------------------------
RwBool AggregateVolume::GetBBox(const math::vpu::Matrix44Affine* lpTransform,
                                RwBool /*abInstanced*/,
                                AABBox& arBBox) const
{
    // r11 = *(this+0x44); the cached AABBox lives at Aggregate+0x00 (m_AABB).
    const AABBox lAggBox = GetAggregate()->GetBBox();

    if (lpTransform != 0)
    {
        // rwmath Mult (splat-first, 0x82BBBA80..0x82BBBAF0). ARTIST makes ONE Transform call (0x82BBBB18)
        // with the matrix pointer chosen per arm, and its result goes straight into arBBox (0x82BBBB1C..0x82BBBB3C):
        // no result local (73.3 with one, 93.8 without). Left: ARTIST loads the cached box's four doublewords
        // before storing them (0x82BBBA38..0x82BBBA44), ours interleaves them through one register.
        const math::vpu::Matrix44Affine lCombined = math::vpu::Mult(mTransform, *lpTransform);
        arBBox = lAggBox.Transform(&lCombined);
    }
    else
    {
        // Non-transform path: AAB(var_70, var_90, r5=this) -- r5 == &mTransform.
        arBBox = lAggBox.Transform(&mTransform);
    }

    return 1;           // li r3,1
}

// ---------------------------------------------------------------------------
// rw::collision::AggregateVolume::GetBBoxDiag @ 0x82BBBB58
//
// Canonical signature (DWARF aggregatevolume.h:125): Vector3 GetBBoxDiag() const
// (returned through the hidden r3 slot -> r31).
//
//   var_50 = aggregate->m_AABB                    (4x ld/std, 32-byte copy)
//   var_30 = var_50.Transform(&this->mTransform)  (bl AAB, r5 = this =
//                                                  &mTransform; no caller matrix)
//   diag   = var_30.max - var_30.min              (lvx min, lvx max, vsubfp)
//   return diag                                    (stvx128 -> r31)
// ---------------------------------------------------------------------------
math::vpu::Vector3 AggregateVolume::GetBBoxDiag() const
{
    // r11 = *(this+0x44); cached AABBox at Aggregate+0x00 (see GetBBox above on the
    // accessor.
    AABBox lAggBox = GetAggregate()->GetBBox();

    // AAB(var_30, var_50, r5=this): transform the cached box by the volume's
    // own transform (no caller matrix on this path).
    AABBox lBox;
    lBox = lAggBox.Transform(&mTransform);

    // ARTIST 0x82BBBBB0-0x82BBBBB8 subtracts the two Vector3 corners.
    return lBox.Max() - lBox.Min();
}

} // namespace collision
} // namespace rw

// ARTIST folds these genuine per-type methods to 82BAC980, 82B0F1B8 or 82AD5078.
namespace rw { namespace collision {
RwBool AggregateVolume::GetMaximumFeature(RwBool, const Vector3&, Feature&) const { return 0; }
RwBool AggregateVolume::CreateGPInstance(GPInstance&, const Matrix44Affine*) const { return 0; }
void AggregateVolume::Release() {}
} }
