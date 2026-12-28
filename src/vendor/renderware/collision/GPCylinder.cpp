#include "rw/math/vpu/matrix44affine_operation.h"   // TransformVector (GetMaximumFeature)
#include "vendor/renderware/collision/GPInstance.hpp"
#include <vectorintrinsics.h>

#include <cmath>   // fabs

// ===========================================================================
// rw::collision::GPCylinder -- the cylinder primitive's VolumeMethods
// callbacks, reconstructed from BURNOUT_X360_ARTIST.XEX (dedicated VMX pass
// wave 2).
//
//   GPCylinder::GetMaximumFeature  @ 0x82BAE430   (VolumeMethods +0xA4)
//   GPCylinder::GetInterval        @ 0x82BAD7F8   (VolumeMethods +0xA8)
//   GPCylinder::GetIntervals       @ 0x82BAD938   (VolumeMethods +0xAC)
//
// Native const members consume the direction by value in v1. GetMaximumFeature
// receives this/r3, winding/r4 and Feature&/r5. Real inherited Vector3 rows
// retain mV storage; no scalar callback facade is introduced here.
//
// The local-frame transpose and all product/fused accumulation boundaries are
// retained. VMX estimates receive the original ordered two refinements.
// ===========================================================================

namespace rw
{
namespace collision
{

namespace
{
    inline __vector4 ReciprocalRootTwice(__vector4 square)
    {
        const __vector4 one = __vcfsx(__vspltisw(1), 0);
        const __vector4 half = __vcfsx(__vspltisw(1), 1);
        __vector4 estimate = __vrsqrtefp(square);
        const __vector4 squareEstimate = __vmulfp(estimate, estimate);
        const __vector4 halfEstimate = __vmulfp(estimate, half);
        const __vector4 correction = __vnmsubfp(square, squareEstimate, one);
        estimate = __vmaddfp(halfEstimate, correction, estimate);
        const __vector4 squareRefined = __vmulfp(estimate, estimate);
        const __vector4 halfRefined = __vmulfp(estimate, half);
        const __vector4 refinedCorrection = __vnmsubfp(square, squareRefined, one);
        return __vmaddfp(halfRefined, refinedCorrection, estimate);
    }
}

// ===========================================================================
// rw::collision::GPCylinder::GetMaximumFeature @ 0x82BAE430   (VolumeMethods +0xA4; PS3 0xDD898C)
//
// The library has no DWARF: the locals are ours. The direction is taken into the cylinder's frame, whose z is the axis:
//   |z| > 0.9998   the end cap, an octagon of 8 edges with their walls; the winding is turned round when the cap faces -z.
//   |z| > 0.02     a point of the rim, no edge.
//   otherwise      the side line nearest to the direction, 1 edge. Its wall normal is not set, and the last loop rotates it all the same.
// The normal, the point and the edges are then taken back to world space; feature.pt is transformed on every path, set or not.
// Read from the code: the matrix of the four rows (0x82BAE468..0x82BAE47C) and its orthonormal inverse (merges with zero, 0x82BAE480..0x82BAE4AC),
// the eight corners built one by one and copied into the array (0x82BAE558..0x82BAE6C0), VecFloat sizes stored and read back as floats
// (0x82BAE510 / 0x82BAE514, 0x82BAE598 / 0x82BAE5A0), the negated height through a VecFloat (0x82BAE534..0x82BAE554).
// ===========================================================================
void GPCylinder::GetMaximumFeature(RwBool abCcw, math::vpu::Vector3 arDir,
                                   Feature& arFeature) const
{
    using namespace math::vpu;
    const Matrix44Affine lTransform(FaceNormal(2), FaceNormal(1), FaceNormal(0), Pos());
    const Vector3 lAxis(0.0f, 0.0f, 1.0f);
    const Vector3 lLocalDir = TransformVector(arDir, InverseOfMatrixWithOrthonormal3x3(lTransform));
    const f32 lfLocalZ = lLocalDir.GetZ();

    if (fabs(lfLocalZ) > 0.9998f)   // 0x821803A0
    {
        arFeature.ownNormal = lAxis;
        f32 lfHeight = VecFloat(mDimensions.GetX());
        if (lfLocalZ < 0.0f)
        {
            abCcw = !abCcw;
            arFeature.ownNormal = -lAxis;
            lfHeight = -VecFloat(lfHeight);
        }
        const f32 lfRadius = VecFloat(mDimensions.GetY());
        const f32 lfDiagonal = lfRadius * 0.70710677f;   // 0x821802F8
        Vector3 laCorners[8];
        laCorners[0] = Vector3(0.0f, lfRadius, lfHeight);
        laCorners[1] = Vector3(lfDiagonal, lfDiagonal, lfHeight);
        laCorners[2] = Vector3(lfRadius, 0.0f, lfHeight);
        laCorners[3] = Vector3(lfDiagonal, -lfDiagonal, lfHeight);
        laCorners[4] = Vector3(0.0f, -lfRadius, lfHeight);
        laCorners[5] = Vector3(-lfDiagonal, -lfDiagonal, lfHeight);
        laCorners[6] = Vector3(-lfRadius, 0.0f, lfHeight);
        laCorners[7] = Vector3(-lfDiagonal, lfDiagonal, lfHeight);
        for (u32 i = 0; i < 8; ++i)
        {
            Vector3 lBase;
            Vector3 lEdge;
            Vector3 lWall;
            if (abCcw)
            {
                lBase = laCorners[7 - i];
                lEdge = laCorners[(14 - i) & 7] - lBase;
                lWall = Cross(lEdge, lAxis);
            }
            else
            {
                lBase = laCorners[i];
                lEdge = laCorners[(i + 1) & 7] - lBase;
                lWall = Cross(lAxis, lEdge);
            }
            const VecFloat lLength = Magnitude(lEdge);
            arFeature.edges[i] = FeatureEdge(lBase, lEdge / lLength, lWall / lLength, lLength);
        }
        arFeature.numedges = 8;
    }
    else if (fabs(lfLocalZ) > 0.02f)   // 0x82005574
    {
        Vector3 lPoint = lLocalDir;
        lPoint.SetZ(0.0f);
        lPoint = Normalize(lPoint);
        lPoint *= VecFloat(mDimensions.GetY());
        lPoint.SetZ(VecFloat(mDimensions.GetX()));
        if (lfLocalZ < 0.0f)
        {
            lPoint.SetZ(-lPoint.GetZ());
        }
        arFeature.numedges = 0;
        arFeature.ownNormal = lLocalDir;
        arFeature.pt = lPoint;
    }
    else
    {
        Vector3 lTop = Normalize(lLocalDir) * VecFloat(mDimensions.GetY());
        lTop.SetZ(VecFloat(mDimensions.GetX()));
        Vector3 lBottom = lTop;
        lBottom.SetZ(-VecFloat(mDimensions.GetX()));
        const f32 lfLength = Magnitude(lTop - lBottom);
        arFeature.edges[0] = FeatureEdge(lTop, Normalize(lBottom - lTop), VecFloat(lfLength));
        arFeature.ownNormal = lLocalDir;
        arFeature.numedges = 1;
    }

    arFeature.ownNormal = TransformVector(arFeature.ownNormal, lTransform);
    arFeature.pt = TransformPoint(arFeature.pt, lTransform);
    for (s32 i = 0; i < arFeature.numedges; ++i)
    {
        arFeature.edges[i].base = TransformPoint(arFeature.edges[i].base, lTransform);
        arFeature.edges[i].dir = TransformVector(arFeature.edges[i].dir, lTransform);
        arFeature.edges[i].pn = TransformVector(arFeature.edges[i].pn, lTransform);
    }
}

// ===========================================================================
// rw::collision::GPCylinder::GetInterval @ 0x82BAD7F8
//
//   centreDot = dot3(mPos, dir); axisDot = dot3(mEdgeDirections[0], dir);
//   sinSq = |1.0 - axisDot^2| (fnmsubs + fabs);
//   sin   = (sinSq == 0) ? 0 : sinSq * rsqrt(sinSq)  (guarded sqrt);
//   proj  = halfHeight * |axisDot| + radius * sin;
//   min = centreDot - |proj|; max = |proj| + centreDot (this operand order);
//   interval.min/max = lane-0 broadcasts (padding words NOT touched).
// Hex-Rays's "int result" return is the r3 pass-through artifact -- void.
// ===========================================================================
void GPCylinder::GetInterval(rw::math::vpu::Vector3 arDir, Interval& arInterval) const
{
    using namespace math::vpu;
    const f32 axial = Dot(EdgeDirection(0), arDir);
    const VecFloat radius = mDimensions.GetY();
    const VecFloat halfHeight = mDimensions.GetX();
    const f32 extent = halfHeight * static_cast<f32>(fabs(axial)) + radius * Sqrt(VecFloat(fabs(1.0f - axial * axial)));
    const f32 center = Dot(Pos(), arDir);
    arInterval.min = center - static_cast<f32>(fabs(extent));
    arInterval.max = center + static_cast<f32>(fabs(extent));
}

void GPCylinder::GetIntervals(const rw::math::vpu::Vector3* lapDirs, u32 auNumDirs, Interval* lapIntervals) const
{
    using namespace math::vpu;
    for (u32 i = 0; i < auNumDirs; ++i)
    {
        const VecFloat center = Dot(mPos, lapDirs[i]);
        const VecFloat axisProjection = Dot(mEdgeDirections[0], lapDirs[i]);
        const VecFloat radius = mDimensions.GetY();
        const VecFloat halfHeight = mDimensions.GetX();
        const f32 axial = axisProjection.GetFloat();
        // ARTIST 0x82BAD9C0..0x82BAD9EC forms the radial square in scalar registers.
        const f32 square = std::fabs(1.0f - axial * axial);
        const f32 absoluteAxial = std::fabs(axial);
        const VecFloat squareVector(square);
        const __vector4 zero = __vspltisw(0);
        const __vector4 reciprocal = ReciprocalRootTwice(squareVector.mV);
        const __vector4 root = __vsel(__vmulfp(squareVector.mV, reciprocal), zero, __vcmpeqfp(zero, squareVector.mV));
        const VecFloat radial = radius * VecFloat(root);
        const VecFloat extent = halfHeight * absoluteAxial + radial;
        lapIntervals[i].min = center.GetFloat() - std::fabs(extent.GetFloat());
        lapIntervals[i].max = std::fabs(extent.GetFloat()) + center.GetFloat();
    }
}

void GPCylinder::GetBBox(AABBox&) const {} // ARTIST ICF 0x82AD5078

} // namespace collision
} // namespace rw
