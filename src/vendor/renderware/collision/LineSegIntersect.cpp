#include "vendor/renderware/collision/LineSegIntersect.hpp"
#include "vendor/renderware/collision/CollisionVolume.hpp"    // SphereVolume
#include "rw/math/vpu/matrix44affine_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_inline.h"   // Reciprocal

#include <cfloat>
#include <cmath>     // sqrt

// ===========================================================================
// The sphere's line tests: rwcSphereLineSegIntersect 0x82BA81D8 and SphereVolume::LineSegIntersect 0x82BA82C8. The other shapes' line tests stand
// in the files of their volumes, as ARTIST's addresses have them: a caller in ARTIST saves its registers over a test of another shape
// (0x82BAFF84, 0x82BAEFF4), so it did not see that test's body.
// ===========================================================================

namespace rw
{
namespace collision
{

// ===========================================================================
// rw::collision::rwcSphereLineSegIntersect @ 0x82BA81D8
//
// X360 register map (__fastcall):
//   r3 = lpDist   r4 = lpLineStart   r5 = lpLineDelta   r6 = lpCentre
//   f1 = afRadius
//
// rodata: flt_82001CC0 = 0.0f    flt_82001C98 = 1.0f
//
// Deferred-division near-root sphere test. toCentre = centre - start; a
// start strictly inside the sphere -> immediate hit t = 0/1. Otherwise
// require the segment to approach (dot(toCentre, delta) > 0, else -1), form
// the |delta|^2-scaled discriminant
//     disc = |delta|^2 * radius^2 - |cross(toCentre, delta)|^2
// (negative -> the infinite line misses), reject a near root past the
// segment end (proj - |delta|^2 > 0 with its square beyond disc), and return
// the near root as the Fraction (proj - sqrt(disc)) / |delta|^2.
//
// ===========================================================================
s32 rwcSphereLineSegIntersect(Fraction* lpDist,
                              const rw::math::vpu::Vector3* lpLineStart,
                              const rw::math::vpu::Vector3* lpLineDelta,
                              const rw::math::vpu::Vector3* lpCentre,
                              f32 afRadius)
{
    // ARTIST 0x82BA81E8-0x82BA827C uses the Vector3 subtract, dot and cross
    // operations, extracting the scalar dot products for the fraction tests.
    const rw::math::vpu::Vector3 toCentre = Subtract(*lpCentre, *lpLineStart);
    const f32 radiusSquare = afRadius * afRadius;
    const f32 distanceSquare = Dot(toCentre, toCentre).GetFloat();
    // No DecFIGS body. The two arms share one numerator store and return, 0x82BA82B8.
    if (distanceSquare < radiusSquare)
    {
        lpDist->num = 0.0f; // 0x82001CC0
        lpDist->den = 1.0f; // 0x82001C98
        return 1;
    }
    else
    {
        const f32 projection = Dot(toCentre, *lpLineDelta).GetFloat();
        if (!(projection > 0.0f)) return -1; // 0x82001CC0
        const f32 deltaSquare = Dot(*lpLineDelta, *lpLineDelta).GetFloat();
        const rw::math::vpu::Vector3 cross = Cross(toCentre, *lpLineDelta);
        const f32 crossSquare = Dot(cross, cross).GetFloat();
        const f32 discriminant = deltaSquare * radiusSquare - crossSquare;
        if (discriminant < 0.0f) return 0; // 0x82001CC0
        const f32 remaining = projection - deltaSquare;
        if (remaining > 0.0f && remaining * remaining > discriminant) return 0; // 0x82001CC0
        lpDist->num = projection - static_cast<f32>(std::sqrt(discriminant));
        lpDist->den = deltaSquare;
        return 1;
    }
}

// ===========================================================================
// SphereVolume::LineSegIntersect @ 0x82BA82C8 (136 insns) -- DWARF sphere.h:90
//     `RwBool LineSegIntersect(const Vector3&, const Vector3&, const Matrix44Affine*,
//                              VolumeLineSegIntersectResult&, float32_t) const`
// r3 = this, r4 = &pt1, r5 = &pt2, r6 = tm, r7 = &result, f1 = fatness.
//   0x82BA82EC  the centre is the frame's translation row, put through tm when there is one (three fused
//               vmaddfp: row0*c.x + row3, then row1*c.y, row2*c.z) -- else the row as it is (0x82BA8324)
//   0x82BA8328  result.v = this, BEFORE the test (a miss leaves it written and nothing else)
//   0x82BA8338  seg = pt2 - pt1 (vsubfp); R = radius + fatness (fadds 0x82BA8344)
//   0x82BA8360  rwcSphereLineSegIntersect(&dist, &pt1, &seg, &centre, R); not > 0 -> return 0
//   0x82BA8384  lineParam = num / den (fdivs); position = seg*t + pt1 (vmaddfp 0x82BA83AC);
//               normal = position - centre (vsubfp 0x82BA83B0)
//   0x82BA83BC  `fcmpu num, flt_82001CC0 (0.0) ; ble`: only a num that IS > 0 (ordered) scales the
//               normal by the refined 1/R (vrefp + 2 steps, 0x82BA83E0..0x82BA83F4); `ble` is TAKEN on an unordered
//               compare, so a NaN num takes the inside arm below;
//               else (the start was inside) the guarded length |n| (vmsum3fp128, rsqrt + 2 steps, the vcmpeqfp /
//               vsel that maps |n|^2 == 0 to 0) is compared `vcmpgtfp.` against unk_821800C0 (0x00800000,
//               FLT_MIN): all-true normalises n by the refined 1/sqrt(|n|^2) -- the console recomputes the same
//               value (0x82BA8468..0x82BA8498); otherwise n stays as it is
//   0x82BA84CC  position = position - normal * fatness (vmulfp128, vsubfp); return 1. volParam is not written.
// ===========================================================================
// 0x821800C0 (.rdata, 0x00800000 = FLT_MIN): a normal no longer than this stays as it is (read at 0x82BA841C). Our name: no build has one.
static const f32 KF_MINIMUM_NORMAL_LENGTH = FLT_MIN;

RwBool SphereVolume::LineSegIntersect(const Vector3& arPt1, const Vector3& arPt2,
                                      const Matrix44Affine* lpTransform,
                                      VolumeLineSegIntersectResult& arResult, f32 afFatness) const
{
    using namespace rw::math::vpu;

    Vector3 lCentre;
    if (lpTransform)
    {
        lCentre = TransformPoint(mTransform.wAxis, *lpTransform);
    }
    else
    {
        lCentre = mTransform.wAxis;
    }

    arResult.v = this;
    const Vector3 lSegment = arPt2 - arPt1;
    const f32 lfRadius = mfRadius + afFatness;
    Fraction lDistance;
    if (rwcSphereLineSegIntersect(&lDistance, &arPt1, &lSegment, &lCentre, lfRadius) <= 0)
    {
        return 0;
    }

    arResult.lineParam = lDistance.num / lDistance.den;
    arResult.position = arPt1 + lSegment * VecFloat(arResult.lineParam);
    arResult.normal = arResult.position - lCentre;
    if (lDistance.num > 0.0f)
    {
        arResult.normal *= Reciprocal(VecFloat(lfRadius));
    }
    else if (Magnitude(arResult.normal) > VecFloat(KF_MINIMUM_NORMAL_LENGTH))
    {
        arResult.normal = Normalize(arResult.normal);
    }
    arResult.position = arResult.position - arResult.normal * afFatness;
    return 1;
}

} // namespace collision
} // namespace rw
