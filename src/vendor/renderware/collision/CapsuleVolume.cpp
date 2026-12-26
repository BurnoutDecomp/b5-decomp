#include "vendor/renderware/collision/CapsuleVolume.hpp"
#include "vendor/renderware/collision/LineSegIntersect.hpp"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (DWARF volume.h:37), filled by 0x82C73C30 (slot 0x82CD3C48)
#include "rw/math/vpu/matrix44affine_operation.h"

#include "vendor/renderware/collision/GPInstance.hpp"   // GPInstance (CreateGPInstance)

#include <cmath>     // fabs
#include "types.hpp"   // uintptr_t (the console 32-bit mVolumeTag pointer image)
#include <cstring>   // memcpy (GetMaximumFeature edge copy)

// ===========================================================================
// rw::collision::CapsuleVolume -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// The X360 bodies are hand-vectorised VMX/AltiVec. Following this directory's
// precedent (CylinderVolume.cpp / TriangleVolume.cpp), these are SEMANTIC
// reconstructions lowered to portable scalar float maths, preserving the store
// order, offsets and every side effect. The vspltisw(-1)/vslw sign mask lowers
// to std::fabs; vmaddfp vD,vA,vB,vC == vA*vC + vB (the operand rule attested
// across this rw::collision family's asm, and reasserted at each site below).
// ===========================================================================

namespace rw
{
namespace collision
{

// ---------------------------------------------------------------------------
// X360 unk_82F918F0 -- the per-VolumeType GP callback table (the canonical
// static GPInstance::sVolumeMethods[6], DWARF volume.h:484). CreateGPInstance
// copies one row of it into GPInstance::mMethods.
//
// The table lives in .data (0x82CD0000-0x832BE424) and its CONTENTS ARE
// RECOVERED from the image; the rows are, by VolumeType index:
//   [0] UNUSED   { 0, 0, 0, 0 }
//   [1] SPHERE   { GPSphere::GetMaximumFeature   @0x82BA8088,
//                  GPSphere::GetInterval         @0x82BA80A8,
//                  GPSphere::GetIntervals        @0x82BA80C0,  STUB @0x82AD5078 }
//   [2] CAPSULE  { GPCapsule::GetMaximumFeature  @0x82BAFA80,
//                  GPCapsule::GetInterval        @0x82BAFB68,
//                  GPCapsule::GetIntervals       @0x82BAFC10,  STUB @0x82AD5078 }
//   [3] TRIANGLE { GPTriangle::GetMaximumFeature @0x82BBA158,
//                  GPTriangle::GetInterval       @0x82BBA6A0,
//                  GPTriangle::GetIntervals      @0x82BBA6E0,  STUB @0x82AD5078 }
//   [4] BOX      { GPBox::GetMaximumFeature      @0x82BA8918,
//                  GPBox::GetInterval            @0x82BA8650,
//                  GPBox::GetIntervals           @0x82BA9238,  STUB @0x82AD5078 }
//   [5] CYLINDER { GPCylinder::GetMaximumFeature @0x82BAE430,
//                  GPCylinder::GetInterval       @0x82BAD7F8,
//                  GPCylinder::GetIntervals      @0x82BAD938,  STUB @0x82AD5078 }
// The mGetBBox slot (+0xB0) is 0x82AD5078 in every populated row -- the
// binary's shared empty function (a lone `blr`, COMDAT-folded across the whole
// XEX), i.e. the GP GetBBox callback is a NO-OP on this build.
//
// The DEFINITION is NOT written here: this table is shared by every volume
// type's CreateGPInstance (CylinderVolume @0x82BAC7F8, TriangleVolume
// @0x82BBAA00, ...) and belongs to the un-recovered GP registration TU, which
// is also the only place GPSphere::GetMaximumFeature is declared. Declared
// extern only -- the same treatment the committed GPInstance.hpp gives the
// sibling dispatch table off_82F91800 (gapFindBestSeparatingDirection).
// FLAGGED: definition pending -> link blocker until that TU lands.

namespace
{
    // The transform prologue shared by CreateGPInstance @0x82BAF6F0 and
    // GetBBox @0x82BAF9C8 (byte-for-byte the same instruction sequence).
    // vmaddfp vD,vA,vB,vC == vA*vC + vB in this family's asm; all FOUR VMX
    // lanes are computed (for an affine matrix the w column is 0, but the
    // console does not special-case it, so neither does this).

    // Rotate a direction row by the transform's 3x3:
    //   vmulfp128 v8,axis.x,row0 ; vmaddfp axis.y,row1 ; vmaddfp axis.z,row2
    inline Vec4 RotateByTransform3x3(const Vec4& arDir, const Vec4* lapRows)
    {
        Vec4 lvOut;
        lvOut.x = arDir.x * lapRows[0].x;
        lvOut.y = arDir.x * lapRows[0].y;
        lvOut.z = arDir.x * lapRows[0].z;
        lvOut.w = arDir.x * lapRows[0].w;

        lvOut.x = arDir.y * lapRows[1].x + lvOut.x;
        lvOut.y = arDir.y * lapRows[1].y + lvOut.y;
        lvOut.z = arDir.y * lapRows[1].z + lvOut.z;
        lvOut.w = arDir.y * lapRows[1].w + lvOut.w;

        lvOut.x = arDir.z * lapRows[2].x + lvOut.x;
        lvOut.y = arDir.z * lapRows[2].y + lvOut.y;
        lvOut.z = arDir.z * lapRows[2].z + lvOut.z;
        lvOut.w = arDir.z * lapRows[2].w + lvOut.w;
        return lvOut;
    }

    // Transform a point by the full affine matrix. ACCUMULATION ORDER is the
    // asm's: row3 is folded in FIRST (vmaddfp v12, centre.x, row0, row3), then
    // centre.y*row1, then centre.z*row2.
    inline Vec4 TransformPointByTransform(const Vec4& arPoint, const Vec4* lapRows)
    {
        Vec4 lvOut;
        lvOut.x = arPoint.x * lapRows[0].x + lapRows[3].x;
        lvOut.y = arPoint.x * lapRows[0].y + lapRows[3].y;
        lvOut.z = arPoint.x * lapRows[0].z + lapRows[3].z;
        lvOut.w = arPoint.x * lapRows[0].w + lapRows[3].w;

        lvOut.x = arPoint.y * lapRows[1].x + lvOut.x;
        lvOut.y = arPoint.y * lapRows[1].y + lvOut.y;
        lvOut.z = arPoint.y * lapRows[1].z + lvOut.z;
        lvOut.w = arPoint.y * lapRows[1].w + lvOut.w;

        lvOut.x = arPoint.z * lapRows[2].x + lvOut.x;
        lvOut.y = arPoint.z * lapRows[2].y + lvOut.y;
        lvOut.z = arPoint.z * lapRows[2].z + lvOut.z;
        lvOut.w = arPoint.z * lapRows[2].w + lvOut.w;
        return lvOut;
    }
}

// ---------------------------------------------------------------------------
// CapsuleVolume::CreateGPInstance @ 0x82BAF6F0
//
// r3 = this, r4 = &arInst, r5 = lpTransform (may be NULL). No null guard on
// r4 -- the console dereferences it unconditionally.
//
//   cmplwi cr6, r5, 0 ; beq -> local path
//   [transform path -- the SAME prologue as GetBBox @0x82BAF9C8]
//     v0  = rotate(maFrame[2] (+0x20), transform 3x3)
//     v13 = transform(maFrame[3] (+0x30)) as a point
//   [local path]
//     v0  = maFrame[2] ; v13 = maFrame[3]
//   then, in store order:
//     stw     r11, 0x84(r4)   mVolumeTag        = (console 32-bit) this
//     stvx128 v13, r0, r4     mPos      (+0x00) = centre        (all 4 lanes)
//     stb     0,   0x8C(r4)   mNumFaceNormals   = 0
//     stw     0,   0x88(r4)   mUserTag          = 0
//     stw     2,   0x90(r4)   mVolumeType       = 2  (GPInstance::CAPSULE)
//     stb     1,   0x8D(r4)   mNumEdgeDirections= 1
//     lfs f0,0x50(r11) ; stfs f0,0x80(r4)   mFatness = mfRadius
//     stvx128 v0, r4, 0x40    mEdgeDirections[0] = axis          (all 4 lanes)
//     lvx128 +0x70 ; stfs mfHalfHeight into lane 0 ; stvx128 back to +0x70
//                             mDimensions.x = mfHalfHeight -- a read-modify-
//                             write through the stack: lanes y/z/w of
//                             mDimensions are left EXACTLY as the caller's
//                             buffer had them (NOT zeroed).
//     lwz r11,0x90(r4)        (the type is RE-READ from the instance, not
//                              reused from the immediate)
//     stw r8, 0x94(r4)        mFlags = this->muFlags (+0x5C)
//     mMethods (+0xA4) = unk_82F918F0[type]   (4 words on console)
//     li r3, 1 ; blr
//
// CHECKLIST A: the console copies the row with 4 lwz/stw pairs after
// `slwi r11, r11, 4` (its VolumeMethods is 4 x 4-byte pointers = 0x10). Those
// literals are CONSOLE-ONLY and stay in this comment: GPInstance::mMethods is
// pointer-widened on x64 (GPInstance.hpp:164), so the copy here is a
// whole-struct assignment and the index is a typed array index -- never a
// byte base + (type << 4).
// ---------------------------------------------------------------------------
RwBool CapsuleVolume::CreateGPInstance(GPInstance& arInst, const Matrix44Affine* lpTransform) const
{
    Matrix44Affine lTransform;
    if (lpTransform)
    {
        lTransform = math::vpu::Mult(mTransform, *lpTransform);
    }
    else
    {
        lTransform = mTransform;
    }
    static_cast<GPCapsule&>(arInst).Initialize(lTransform.GetW(), lTransform.GetZ(), mCapsuleData.mfHalfHeight,
                                               mfRadius, reinterpret_cast<u32>(this), 0, muFlags);
    return 1;
}

// ---------------------------------------------------------------------------
// CapsuleVolume::GetBBoxDiag @ 0x82BAF6A8
//
//   vspltisw v0,-1 ; vslw v0,v0,v0            ; per-lane 0x80000000 sign mask
//   lvlx     v12, r4+0x50 ; vspltw 0          ; mfRadius splat      (addend, vB)
//   vspltisw v13,2 ; vcfsx v13,v13,0          ; 2.0f
//   lvlx     v11, r4+0x44 ; vspltw 0          ; mfHalfHeight splat  (mult, vC)
//   lvx128   v10, r4+0x20                      ; maFrame[2] (oriented axis)
//   vandc    v0, v10, v0                       ; |maFrame[2]| (clear sign bit)
//   vmaddfp  v0, v0, v12, v11                  ; vA*vC+vB = |axis|*mfHalfHeight + mfRadius
//   vmulfp128 v0, v0, v13                       ; * 2.0
//   stvx128  v0, r0, r3                         ; -> 16-byte return slot
// The diagonal is exactly twice the GetBBox half-extent (max - min).
// ---------------------------------------------------------------------------
math::vpu::Vector3 CapsuleVolume::GetBBoxDiag() const
{
    const __vector4 ones = __vspltisw(-1);
    const __vector4 sign = __vslw(ones, ones);
    const __vector4 axis = __vandc(mTransform.zAxis.mV, sign);
    const __vector4 height = __vspltw(__lvlx(&mCapsuleData.mfHalfHeight, 0), 0);
    const __vector4 radius = __vspltw(__lvlx(&mfRadius, 0), 0);
    return math::vpu::Vector3(__vmulfp(__vmaddfp(axis, height, radius), __vcfsx(__vspltisw(2), 0)));
}

// ---------------------------------------------------------------------------
// CapsuleVolume::GetMaximumFeature @ 0x82BAF808
//
//   axis   = maFrame[1] (+0x10)   centre = maFrame[3] (+0x30)
//   h      = mfHalfHeight (+0x44, splat via lvlx)
//   P0     = axis*h + centre      (vmaddfp v0, v0, v13, v11: vA*vC+vB, vA=axis,
//                                  vC=v11=h, vB=v13=centre)
//   P1     = centre - axis*h      (vmulfp128 v12,v0,v12 ; vsubfp v13,v13,v12)
//   FeatureEdge(edge, P0, P1) ; memcpy(feature+0x10, edge, 0x40) ; numedges = 1
// abCcw (r4) / arDir (r5) are dead in the asm.
// ---------------------------------------------------------------------------
RwBool CapsuleVolume::GetMaximumFeature(RwBool /*abCcw*/, const Vector3& /*arDir*/, Feature& arResult) const
{
    // The two ends as rwmath expressions, each half height its own VecFloat(const float&) (ARTIST loads it twice,
    // lvlx at 0x82BAF838 / 0x82BAF844; the minus end first, right to left), assigned from the constructor's
    // returned this (mr r4,r3 at 0x82BAF870).
    arResult.edges[0] = FeatureEdge(mTransform.wAxis + mTransform.yAxis * VecFloat(GetHalfHeight()),
                                    mTransform.wAxis - mTransform.yAxis * VecFloat(GetHalfHeight()));
    arResult.numedges = 1;
    return 1;
}

// ---------------------------------------------------------------------------
// CapsuleVolume::GetBBox @ 0x82BAF9C8
//
// Two paths (asm-attested; there is NO tight/loose split -- r5 is dead):
//   1. lpTransform == NULL: axis = maFrame[2], centre = maFrame[3] (local).
//   2. lpTransform != NULL: the volume's frame times the transform, rwmath's
//      Mult(Matrix44Affine, Matrix44Affine): its splat-first multiplies are
//      ARTIST's (0x82BAFA08 vmulfp128 sp2*bx, 0x82BAFA10 vmaddfp sp3*bx + w);
//      only the zAxis (axis) and wAxis (centre) rows are used, the other two
//      are dead code. TransformVector/TransformPoint multiply row-first and
//      cannot produce this order.
// Both paths: extent[i] = |axis[i]| * mfHalfHeight + mfRadius,
//             min = centre - extent, max = centre + extent; returns 1.
// ---------------------------------------------------------------------------
RwBool CapsuleVolume::GetBBox(const Matrix44Affine* lpTransform, RwBool /*abTight*/, AABBox& arResult) const
{
    using math::vpu::Abs;
    using math::vpu::VecFloat;
    Vector3 axis;
    Vector3 centre;
    if (lpTransform)
    {
        const Matrix44Affine lTransform = math::vpu::Mult(mTransform, *lpTransform);
        axis = lTransform.zAxis;
        centre = lTransform.wAxis;
    }
    else
    {
        axis = mTransform.zAxis;
        centre = mTransform.wAxis;
    }
    const VecFloat radius(mfRadius);
    const VecFloat height(mCapsuleData.mfHalfHeight);
    const __vector4 extent = __vmaddfp(Abs(axis).mV, height.mV, radius.mV);
    arResult.mMin = Vector3(__vsubfp(centre.mV, extent));
    arResult.mMax = Vector3(__vaddfp(centre.mV, extent));
    return 1;
}

// ===========================================================================
// rw::collision::rwcCylinderLineSegIntersect @ 0x82BAF8A0
//
// X360 register map (__fastcall; the vector InParams ride in VMX v1..v4, the
// two scalar floats in f1/f2 shadowing the r4/r5 GPR slots, so the flags
// land in r6/r7 -- exactly the two integers the asm tests):
//   r3 = lpDist         f1 = afAxisLengthSq   f2 = afRadius
//   r6 = abInvert       r7 = abIgnoreInside
//   v1 = aLineStart(orig)  v2 = aLineDelta(seg)  v3 = aBase(center)  v4 = aAxis
//
// rodata: flt_82001CC0 = 0.0f  flt_82001C98 = 1.0f  flt_820037C8 = -1.0f
//
// INFINITE cylinder of radius `radius` around (base, axis), everything
// |axis|^2-scaled so no normalisation is needed. With toBase = base - start:
//   radialSq(t) = |cross(toBase - t*delta, axis)|^2
//               = crossBaseSq - 2t*proj + t^2*crossDeltaSq,
//   proj         = dot3(cross(toBase, axis), cross(delta, axis)),
//   hit when radialSq(t) = |axis|^2 * r^2, i.e.
//   t = (proj -/+ sqrt(disc)) / crossDeltaSq,
//   disc = crossDeltaSq*|axis|^2*r^2 + proj^2 - crossDeltaSq*crossBaseSq.
// abIgnoreInside suppresses the radially-inside immediate accept (t = 0/1);
// abInvert selects the FAR root (exit surface, sign -1, only when the exit
// lies strictly inside the segment) and drops the receding-line -1 abort.
//
// The projection is converted to f32 implicitly (0x82BAF918..0x82BAF920), the squared lengths are read in place.
// ===========================================================================
s32 rwcCylinderLineSegIntersect(Fraction* lpDist, f32 afAxisLengthSq, f32 afRadius,
                                u32 abInvert, u32 abIgnoreInside,
                                rw::math::vpu::Vector3 aLineStart,
                                rw::math::vpu::Vector3 aLineDelta,
                                rw::math::vpu::Vector3 aBase,
                                rw::math::vpu::Vector3 aAxis)
{
    using namespace rw::math::vpu;
    // No DecFIGS body. ARTIST 0x82BAF8A0-0x82BAF8D0 forms Cross(base - start, axis)
    // and its squared length, then compares the full unsigned flags at 0x82BAF8DC/0x82BAF908.
    const Vector3 relative = Subtract(aBase, aLineStart);
    const Vector3 cross0 = Cross(relative, aAxis);
    const f32 distanceSquare = Dot(cross0, cross0).GetFloat();
    const f32 radiusLimit = (afAxisLengthSq * afRadius) * afRadius;
    if (distanceSquare < radiusLimit && !abIgnoreInside)
    {
        lpDist->num = 0.0f; // ARTIST 0x82001CC0
        lpDist->den = 1.0f; // ARTIST 0x82001C98
        return 1;
    }
    const Vector3 crossDelta = Cross(aLineDelta, aAxis);
    const f32 projection = Dot(cross0, crossDelta);
    if (!abInvert && !(projection > 0.0f)) return -1; // ARTIST 0x82001CC0
    const f32 deltaSquare = Dot(crossDelta, crossDelta).GetFloat();
    const f32 discriminant = deltaSquare * radiusLimit + (projection * projection - deltaSquare * distanceSquare);
    if (discriminant < 0.0f) return 0; // ARTIST 0x82001CC0
    const f32 remaining = projection - deltaSquare;
    if (!abInvert && remaining >= 0.0f && remaining * remaining >= discriminant) return 0;
    if (abInvert && (remaining >= 0.0f || remaining * remaining <= discriminant)) return 0;
    const f32 sign = abInvert ? -1.0f : 1.0f;
    lpDist->num = projection - sign * static_cast<f32>(std::sqrt(discriminant));
    lpDist->den = deltaSquare;
    return 1;
}

// ===========================================================================
// CapsuleVolume::LineSegIntersect @ 0x82BAFCF8 (428 insns) -- DWARF capsule.h:144
//     `RwBool LineSegIntersect(const Vector3&, const Vector3&, const Matrix44Affine*,
//                              VolumeLineSegIntersectResult&, float32_t) const`
// r3 = this (r30), r4 = &pt1, r5 = &pt2, r6 = tm (r28), r7 = &result (r29), f1 = fatness (f21). The PS3 DecFIGS twin 0xDD79BC has the same structure.
// The capsule is the segment z in [-hh, +hh] of its frame (hh = +0x44), rounded by R = radius + fatness
// (fadds 0x82BAFE74); the barrel is the infinite cylinder of radius R around the frame's z axis.
//   0x82BAFD60  result.v = this, first
//   0x82BAFD90  the frame: this->maFrame composed with tm, or as it is; pt1 / pt2 into it; delta = end - start
//   0x82BAFEE0  the cap the start is beyond: +1 when start.z > hh, -1 when start.z < -hh (both ORDERED: the
//               `ble` / `bge` are taken on an unordered compare), else 0 (the barrel) -- a NaN start.z is the barrel
//   0x82BAFF18  lineParam = 0; the walk keeps its current point IN result.position (0x82BAFF28)
//   loop, at most three steps (li r24, 3 ; addic. -1 @0x82BB0088), delta.z reloaded each time:
//     a cap c (0x82BAFF48): the sphere at (0, 0, c*hh) -- a start inside it hits at once; if the line moves back
//       toward the barrel (delta.z*c NOT >= 0) the cap plane is an event {c*z - hh (fnmsubs), -(delta.z*c)},
//       valid while num <= den; the sphere strictly earlier (or no event) is the hit, the plane first steps into
//       the barrel, neither misses. A sphere that recedes (-1) is just no hit here.
//     the barrel (0x82BB0008): the cylinder test (|axis|^2 1, radius R, no invert, no ignore-inside) -- not > 0
//       misses, a start inside hits at once; else the cap it moves toward, c = fsel(delta.z) (+1 / -1), is an
//       event {hh - z*c (fmadds), delta.z*c}: an event past the segment (num > den), or no earlier than the
//       cylinder (cyl.den*num >= cyl.num*den), leaves the cylinder the hit; else the line steps into that cap
//     each step: t = num / den, lineParam += t, start = delta*t + start (fused), delta = end - start
//   the hits (position and normal in the frame):
//     cap     immediate: position = the ORIGINAL local start (the console stores v127, the frame-local pt1,
//                        not the current point -- reproduced), normal = (start - cap centre) * rsqrt|.|^2
//             sphere:    delta*t + start, (hit - cap centre) * refined 1/R, lineParam += t
//     barrel  immediate: the current point, its radial part (p - axis*(p.axis), fused) * rsqrt|.|^2
//             cylinder:  delta*t + start, the radial part * refined 1/R, lineParam += t, c = 0
//   0x82BB02AC  position / normal back out of the frame; volParam = (c, delta.z of the last step, the local
//               start's z, 0) -- the three words the console stores (0x82BB0364..0x82BB0380);
//               position -= normal * fatness; return 1.
// A miss leaves result.position holding the last point and lineParam the steps taken, as on the console.
// ===========================================================================
RwBool CapsuleVolume::LineSegIntersect(const rw::math::vpu::Vector3& arPt1, const rw::math::vpu::Vector3& arPt2, const rw::math::vpu::Matrix44Affine* lpTransform,
                                       VolumeLineSegIntersectResult& arResult, f32 afFatness) const
{
    using namespace rw::math::vpu;

    s32 liRegions = 3;
    const Vector3 lOrigin(0.0f, 0.0f, 0.0f);
    const Vector3 lAxis(0.0f, 0.0f, 1.0f);
    arResult.v = this;

    Matrix44Affine lTransform;
    Matrix44Affine lLocal;
    if (lpTransform)
    {
        lLocal = mTransform * *lpTransform;
        lTransform = lLocal;
    }
    else
    {
        lLocal = mTransform;
    }
    const Matrix44Affine lInverse = InverseOfMatrixWithOrthonormal3x3(lLocal);

    const Vector3 lStart = TransformPoint(arPt1, lInverse);
    const Vector3 lEnd = TransformPoint(arPt2, lInverse);
    Vector3 lSegment = lEnd - lStart;
    const f32 lfHalfHeight = mCapsuleData.mfHalfHeight;
    const f32 lfRadius = mfRadius + afFatness;
    const f32 lfStartZ = lStart.Z();

    // The region the line is in: 1 and -1 are the caps, 0 is the barrel.
    f32 lfCap;
    if (lfStartZ > lfHalfHeight)
    {
        lfCap = 1.0f;
    }
    else if (lfStartZ < -lfHalfHeight)
    {
        lfCap = -1.0f;   // 0x820037C8
    }
    else
    {
        lfCap = 0.0f;
    }

    arResult.lineParam = 0.0f;
    arResult.position = lStart;

    f32 lfSegmentZ;
    do
    {
        RwBool lbHit = 0;
        f32 lfNumerator = 0.0f;
        f32 lfDenominator = 0.0f;
        lfSegmentZ = lSegment.Z();
        if (lfCap != 0.0f)
        {
            Fraction lDistance;
            Vector3 lCentre;
            lCentre = Vector3(0.0f, 0.0f, lfCap * lfHalfHeight);
            const s32 liSphere = rwcSphereLineSegIntersect(&lDistance, &arResult.position, &lSegment, &lCentre, lfRadius);
            if (liSphere > 0 && lDistance.num == 0.0f)
            {
                arResult.position = lStart;
                arResult.normal = Normalize(lStart - lCentre);
                lbHit = 1;
            }
            else
            {
                // The plane between the cap and the barrel.
                s32 liPlane;
                if (lfSegmentZ * lfCap < 0.0f)
                {
                    liPlane = 1;
                    lfDenominator = -(lfSegmentZ * lfCap);
                    const f32 lfHeight = -arResult.position.GetZ().GetFloat();
                    lfNumerator = -lfHalfHeight - lfHeight * lfCap;
                    if (lfNumerator > lfDenominator)
                    {
                        liPlane = 0;
                    }
                }
                else
                {
                    liPlane = 0;
                }

                if (liSphere > 0 && (liPlane <= 0 || lDistance.num * lfDenominator < lDistance.den * lfNumerator))
                {
                    const f32 lfTime = lDistance.num / lDistance.den;
                    arResult.lineParam += lfTime;
                    arResult.position += lSegment * VecFloat(lfTime);
                    arResult.normal = arResult.position - lCentre;
                    arResult.normal /= VecFloat(lfRadius);
                    lbHit = 1;
                }
                else
                {
                    if (liPlane <= 0)
                    {
                        return 0;
                    }
                    lfCap = 0.0f;
                }
            }
        }
        else
        {
            Fraction lDistance;
            if (rwcCylinderLineSegIntersect(&lDistance, 1.0f, lfRadius, 0, 0, arResult.position, lSegment, lOrigin, lAxis) <= 0)
            {
                return 0;
            }
            if (lDistance.num == 0.0f)
            {
                arResult.normal = arResult.position - lOrigin;
                arResult.normal += lAxis * -Dot(arResult.normal, lAxis);
                arResult.normal = Normalize(arResult.normal);
                lbHit = 1;
            }
            else
            {
                f32 lfHeight = Dot(arResult.position, lAxis);
                lfHeight = -lfHeight;
                lfCap = lfSegmentZ >= 0.0f ? 1.0f : -1.0f;
                lfDenominator = lfSegmentZ * lfCap;
                lfNumerator = lfHalfHeight + lfHeight * lfCap;
                if (lfNumerator > lfDenominator || lDistance.den * lfNumerator >= lDistance.num * lfDenominator)
                {
                    const f32 lfTime = lDistance.num / lDistance.den;
                    lfCap = 0.0f;
                    arResult.lineParam += lfTime;
                    arResult.position += lSegment * VecFloat(lfTime);
                    arResult.normal = arResult.position - lOrigin;
                    arResult.normal += lAxis * -Dot(arResult.normal, lAxis);
                    arResult.normal /= VecFloat(lfRadius);
                    lbHit = 1;
                }
            }
        }

        if (lbHit)
        {
            if (lpTransform)
            {
                arResult.position = TransformPoint(arResult.position, lTransform);
                arResult.normal = TransformVector(arResult.normal, lTransform);
            }
            else
            {
                arResult.position = TransformPoint(arResult.position, mTransform);
                arResult.normal = TransformVector(arResult.normal, mTransform);
            }
            arResult.position -= arResult.normal * afFatness;
            arResult.volParam = Vector3(lfCap, lfSegmentZ, lfStartZ);
            return 1;
        }

        // On to the next region.
        const f32 lfTime = lfNumerator / lfDenominator;
        arResult.lineParam += lfTime;
        arResult.position += lSegment * VecFloat(lfTime);
        lSegment = lEnd - arResult.position;
    } while (--liRegions);
    return 0;
}

} // namespace collision
} // namespace rw

// ARTIST folds these genuine per-type methods to 82BAC980, 82B0F1B8 or 82AD5078.
namespace rw { namespace collision {
RwBool CapsuleVolume::GetInterval(const Vector3&, Interval&) const { return 1; }
void CapsuleVolume::Release() {}
} }
