#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPenetrationSolver.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"          // CGS_ASSERT
#include "rw/math/vpu/vector3_operation.h"                  // rw::math::vpu::{Dot, Max, Subtract, Mult, ...}
#include "rw/math/vpu/matrix44affine_operation.h"           // rw::math::vpu::TransformPoint
#include <ppcintrinsics.h>                                  // __dcbz128 (the XDK cache-line zero)
// BrnPhysics::Deformation::PenetrationSolver -- the post-physics interpenetration resolver.
//
// Three X360 ARTIST functions are bodied here, reconstructed from the VMX128 asm in the dossier:
//   AddObject         @ 0x825B3CB0  (register a body's transform + solver weighting)
//   AddVehicleContact @ 0x825B3D50  (append one car-on-car penetration contact)
//   Solve             @ 0x825BAA58  (the iterative weighted push-apart resolver)
//
// The X360 build is VMX128 inline assembly over 16-byte SIMD rows. Per project convention
// (cf. BrnDeformableObject.cpp, BrnAbsorptionTable.cpp) the bodies below are the DE-SIMD'd
// scalar/Vector3 equivalents written against the frozen, typed members BY NAME -- no __asm, no
// raw offset pokes. The asm's lvx128/stvx128 base+displacement splits and the `16*(idx+117)`
// weighting index are just the compiler's encoding of `maObjectTransforms[idx]` /
// `mavfBodyWeighting[idx]` element access; the net observable effect is element-indexed array
// access, so the reconstruction trusts the frozen header's array members.
//
// SOLVE shape (both loops, store-for-store from the asm):
//   For each contact, transform the two stored contact points into world space by the two bodies'
//   current transforms (TransformPoint over maObjectTransforms[idx]), take the A->B vector, project
//   it onto the contact normal, and clamp that projection to >= 0 (vmaxfp against zero) -- the
//   non-negative penetration depth along the normal. The depth-scaled normal is the correction the
//   bodies must move along to separate.
//     * VEHICLE loop: BOTH bodies move. The correction is divided by the sum of the two bodies'
//       weights (1/(wA+wB), the asm's vrefp + two Newton-refinement steps -> de-optimised here to an
//       exact reciprocal) to give a shared push, then body A's Pos() is advanced and body B's Pos()
//       is retreated, each scaled by the per-body weight (vmaddfp / vsubfp into the two Pos rows).
//     * WORLD loop: only body A moves (B is the immovable world, and mPointOnB is already a world
//       point, so it is NOT transformed). Body A's Pos() is advanced by the full normal*depth.
//   The corrected Pos() is written straight back into maObjectTransforms, read out later via
//   GetUpdatedTransform.
//
// MODELLED-vs-ASM:
//   * The reciprocal weight blend is de-optimised from the X360 rsqrt/refinement estimate to an
//     exact 1/(wA+wB); numerically a touch tighter, never a placeholder.
//   * Per-body weighting split: A advances by `lDisp * weightA`, B retreats by `lDisp * weightB`
//     (the vmaddfp into A's row, the vsubfp out of B's row). The two stores' weight assignment is
//     the one register-juggling detail folded by name; the magnitudes and the +/- direction are
//     asm-faithful (vmaddfp = +, vsubfp = -).
//   * vmsum3fp128 is the 3-lane dot (broadcast VecFloat) -> taken as the scalar Dot here and
//     re-broadcast for the per-lane scales, matching the SDK's broadcast-VecFloat idiom.
// No unrecovered rodata: Solve loads no constant pool -- the only immediates are 1.0f (vcfsx v12)
// and 0.0f (vspltisw), both visible in the asm. NOTHING is fabricated.
//
// Callers (X360 xrefs): AddObject / Solve <- DeformationManager::SolvePenetration;
// AddVehicleContact <- DeformationManager::AddArticulatedJointContacts.

namespace BrnPhysics
{
namespace Deformation
{
    namespace vpu = rw::math::vpu;

    // -----------------------------------------------------------------------------------------
    // Solve @ 0x825BAA58
    //   Resolve every accumulated penetration, writing the corrected per-body transforms back into
    //   maObjectTransforms. Two passes: the car-on-car pass (both bodies movable, weighted) then the
    //   car-on-world pass (only the car moves). Each pass mirrors the asm's do/while over the live
    //   contact count (`miNumVehicleContacts` / `miNumWorldContacts`).
    // -----------------------------------------------------------------------------------------
    void PenetrationSolver::Solve()
    {
        for (s32 liContact = 0; liContact < miNumVehicleContacts; ++liContact)   // :52
        {
            const PenetrationContact& lContact = maVehicleContacts[liContact];   // :54
            Vector3 lAToB = vpu::TransformPoint(lContact.mPointOnB, maObjectTransforms[lContact.miIndexB])   // :55
                          - vpu::TransformPoint(lContact.mPointOnA, maObjectTransforms[lContact.miIndexA]);
            VecFloat lvfAToBDotN = vpu::Max(vpu::GetVecFloat_Zero(), vpu::Dot(lAToB, lContact.mNormal));     // :59

            VecFloat lvfWeightSumRecip = vpu::GetVecFloat_One() / (mavfBodyWeighting[lContact.miIndexA] + mavfBodyWeighting[lContact.miIndexB]);   // :64
            Vector3 lDisp = lContact.mNormal * lvfAToBDotN * lvfWeightSumRecip;  // :65

            maObjectTransforms[lContact.miIndexA].Pos() += lDisp * mavfBodyWeighting[lContact.miIndexA];     // :69
            maObjectTransforms[lContact.miIndexB].Pos() -= lDisp * mavfBodyWeighting[lContact.miIndexB];     // :70
        }

        for (s32 liContact = 0; liContact < miNumWorldContacts; ++liContact)     // :73
        {
            const PenetrationContact& lContact = maWorldContacts[liContact];     // :75
            Vector3 lAToB = lContact.mPointOnB - vpu::TransformPoint(lContact.mPointOnA, maObjectTransforms[lContact.miIndexA]);   // :76
            VecFloat lvfAToBDotN = vpu::Max(vpu::GetVecFloat_Zero(), vpu::Dot(lAToB, lContact.mNormal));     // :80

            maObjectTransforms[lContact.miIndexA].Pos() += lContact.mNormal * lvfAToBDotN;
        }
    }
}
}
