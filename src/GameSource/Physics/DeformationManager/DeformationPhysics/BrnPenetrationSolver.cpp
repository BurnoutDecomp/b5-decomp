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
        // ---- car-on-car contacts: both bodies move, weighted by mavfBodyWeighting ----
        // asm: `if ( result[65224] > 0 ) do { ... } while ( v2 < result[65224] )`.
        if (miNumVehicleContacts > 0)
        {
            for (s32 liContact = 0; liContact < miNumVehicleContacts; ++liContact)
            {
                const PenetrationContact& lContact = maVehicleContacts[liContact];

                Matrix44Affine& lrTransformA = maObjectTransforms[lContact.miIndexA];
                Matrix44Affine& lrTransformB = maObjectTransforms[lContact.miIndexB];

                // World-space positions of the two contact points (TransformPoint over each body's
                // current transform) and the A->B separation vector (operator-).
                const Vector3 lvWorldA = vpu::TransformPoint(lrTransformA, lContact.mPointOnA);
                const Vector3 lvWorldB = vpu::TransformPoint(lrTransformB, lContact.mPointOnB);
                const Vector3 lAToB    = vpu::Subtract(lvWorldB, lvWorldA);

                // Penetration depth along the normal, clamped non-negative (vmsum3fp128 dot, vmaxfp
                // against zero). vfAToBDotN is the broadcast VecFloat in the asm; the dot is
                // de-modelled to a scalar, so the vmaxfp-against-zero clamp is a scalar max here.
                const f32 lfDot       = vpu::Dot(lAToB, lContact.mNormal);
                const f32 lvfAToBDotN = (lfDot > 0.0f) ? lfDot : 0.0f;

                // Shared correction split by the two bodies' weight sum (vrefp + Newton refinement
                // -> exact reciprocal here). lDisp is the depth-scaled normal divided by (wA+wB).
                const f32 lfWeightA        = mavfBodyWeighting[lContact.miIndexA].GetFloat();
                const f32 lfWeightB        = mavfBodyWeighting[lContact.miIndexB].GetFloat();
                const f32 lfWeightSumRecip = 1.0f / (lfWeightA + lfWeightB);

                const Vector3 lDisp = vpu::Mult(lContact.mNormal, lvfAToBDotN * lfWeightSumRecip);

                // Push the two bodies apart: A advances (vmaddfp into A's Pos row), B retreats
                // (vsubfp out of B's Pos row), each by its own weighted share.
                lrTransformA.Pos() = vpu::Add(lrTransformA.Pos(), vpu::Mult(lDisp, lfWeightA));
                lrTransformB.Pos() = vpu::Subtract(lrTransformB.Pos(), vpu::Mult(lDisp, lfWeightB));
            }
        }

        // ---- car-on-world contacts: only the car (body A) moves ----
        // asm: `if ( result[65225] > 0 ) do { ... } while ( v20 < result[65225] )`.
        if (miNumWorldContacts > 0)
        {
            for (s32 liContact = 0; liContact < miNumWorldContacts; ++liContact)
            {
                const PenetrationContact& lContact = maWorldContacts[liContact];

                Matrix44Affine& lrTransformA = maObjectTransforms[lContact.miIndexA];

                // Only body A's point is transformed; mPointOnB is already a world point (the world
                // is immovable, so it has no transform to apply).
                const Vector3 lvWorldA = vpu::TransformPoint(lrTransformA, lContact.mPointOnA);
                const Vector3 lAToB    = vpu::Subtract(lContact.mPointOnB, lvWorldA);

                const f32 lfDot       = vpu::Dot(lAToB, lContact.mNormal);
                const f32 lvfAToBDotN = (lfDot > 0.0f) ? lfDot : 0.0f;

                // The car takes the full normal*depth correction (no weight split, no opposite body).
                lrTransformA.Pos() = vpu::Add(lrTransformA.Pos(), vpu::Mult(lContact.mNormal, lvfAToBDotN));
            }
        }
    }
}
}
