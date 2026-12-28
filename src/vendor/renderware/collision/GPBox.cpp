#include "vendor/renderware/collision/GPInstance.hpp"

#include <cmath>   // fabs

// ===========================================================================
// rw::collision::GPBox -- the box primitive's VolumeMethods callbacks,
// reconstructed from BURNOUT_X360_ARTIST.XEX (dedicated VMX pass wave 2).
//
//   GPBox::GetMaximumFeature  @ 0x82BA8918   (VolumeMethods +0xA4)
//   GPBox::GetInterval        @ 0x82BA8650   (VolumeMethods +0xA8)
//   GPBox::GetIntervals       @ 0x82BA9238   (VolumeMethods +0xAC)
//
// DecFIGS and the actual X360 entry agree on non-static const members.
// GetMaximumFeature receives this in r3, winding in r4, direction by value
// in v1 and Feature& in r5. The inherited native Vector3 rows carry their
// genuine mV values; mDimensions contains the half-extents.
//
// GPBox::GetBBox exists in the binary at another address outside this TU and
// is not homed here.
//
// VMX arithmetic is retained through the real XDK intrinsic type/operations.
// The wall cross products and their two fused reciprocal-root refinements
// preserve the original rounding boundaries and all four lanes.
// ===========================================================================

namespace rw
{
namespace collision
{

namespace
{
    // ARTIST 0x82BA8B50..0x82BA8BC4: a wall normal is brought to unit length by the twice-refined reciprocal root, unless it is degenerate.
    // ARTIST expands all three uses and keeps no copy.
    __forceinline void NormaliseWall(math::vpu::Vector3& wall)
    {
        const f32 lengthSq = MagnitudeSquared(wall);
        if (lengthSq > math::fpu::EPSILON)
        {
            const math::vpu::VecFloat value(lengthSq);
            const __vector4 one = __vcfsx(__vspltisw(1), 0);
            const __vector4 half = __vcfsx(__vspltisw(1), 1);
            __vector4 estimate = __vrsqrtefp(value.mV);
            estimate = __vmaddfp(__vmulfp(estimate, half), __vnmsubfp(value.mV, __vmulfp(estimate, estimate), one), estimate);
            estimate = __vmaddfp(__vmulfp(estimate, half), __vnmsubfp(value.mV, __vmulfp(estimate, estimate), one), estimate);
            wall *= math::vpu::VecFloat(estimate);
        }
    }
}

// ARTIST's initialised data, 0x82F91794..0x82F917EB: the corner signs and offset indices around a face, and the other two axes of each axis.
f32 gafCornerParams[4][2] =
{
    {  1.0f,  1.0f },
    {  1.0f, -1.0f },
    { -1.0f, -1.0f },
    { -1.0f,  1.0f }
};

s32 gaiCornerIndices[4][2] =
{
    { 0, 0 },
    { 0, 1 },
    { 1, 1 },
    { 1, 0 }
};

s32 gaiOtherAxes[3][2] =
{
    { 1, 2 },
    { 0, 2 },
    { 0, 1 }
};

// ===========================================================================
// rw::collision::GPBox::GetMaximumFeature @ 0x82BA8918
//
// The direction is compared with the three face axes; one is perpendicular when its |dot| is below 0.2 (0x82004744). Two perpendicular axes
// give the face along the third one, one gives the best of its four parallel edges, and any other count the best of the eight vertices.
// ===========================================================================
void GPBox::GetMaximumFeature(RwBool abCcw, math::vpu::Vector3 arDir, Feature& arFeature) const
{
    using namespace math::vpu;

    f32 maxDot = 0.0f;
    Vector3 point = GetVector3_Zero();
    s32 numPerpendicular = 0;
    s32 alignedAxis = 0;
    s32 perpendicularAxis = 0;
    for (s32 i = 0; i < 3; ++i)
    {
        const f32 dot = Dot(arDir, FaceNormal(i));
        if (fabs(dot) < 0.2f)   // ARTIST 0x82004744
        {
            ++numPerpendicular;
            perpendicularAxis = i;
        }
        else
        {
            alignedAxis = i;
        }
    }

    if (numPerpendicular == 2)
    {
        f32 sign = Dot(FaceNormal(alignedAxis), arDir).GetFloat() > 0.0f ? 1.0f : -1.0f;
        const Vector3 center = Pos() + FaceNormal(alignedAxis) * (VecFloat(mDimensions[alignedAxis]) * sign);
        if (alignedAxis == 1)
        {
            sign = -sign;
        }


        Vector3 uOffsets[2];
        uOffsets[0] = FaceNormal(gaiOtherAxes[alignedAxis][0]) * VecFloat(mDimensions[gaiOtherAxes[alignedAxis][0]]);
        uOffsets[1] = FaceNormal(gaiOtherAxes[alignedAxis][0]) * -VecFloat(mDimensions[gaiOtherAxes[alignedAxis][0]]);
        Vector3 vOffsets[2];
        vOffsets[0] = FaceNormal(gaiOtherAxes[alignedAxis][1]) * VecFloat(mDimensions[gaiOtherAxes[alignedAxis][1]]);
        vOffsets[1] = FaceNormal(gaiOtherAxes[alignedAxis][1]) * -VecFloat(mDimensions[gaiOtherAxes[alignedAxis][1]]);

        Vector3 directions[4];
        directions[0] = -FaceNormal(gaiOtherAxes[alignedAxis][1]);
        directions[1] = -FaceNormal(gaiOtherAxes[alignedAxis][0]);
        directions[2] = FaceNormal(gaiOtherAxes[alignedAxis][1]);
        directions[3] = FaceNormal(gaiOtherAxes[alignedAxis][0]);

        Vector3 walls[4];
        if (abCcw)
        {
            walls[2] = Cross(directions[2], arDir);
            NormaliseWall(walls[2]);
            walls[3] = Cross(directions[3], arDir);
            NormaliseWall(walls[3]);
        }
        else
        {
            walls[2] = Cross(arDir, directions[2]);
            NormaliseWall(walls[2]);
            walls[3] = Cross(arDir, directions[3]);
            NormaliseWall(walls[3]);
        }
        walls[0] = -walls[2];
        walls[1] = -walls[3];

        f32 lengths[2];
        lengths[0] = VecFloat(mDimensions[gaiOtherAxes[alignedAxis][1]]) * 2.0f;
        lengths[1] = VecFloat(mDimensions[gaiOtherAxes[alignedAxis][0]]) * 2.0f;

        if ((sign < 0.0f) == abCcw)
        {
            for (s32 i = 0; i < 4; ++i)
            {
                arFeature.edges[i] = FeatureEdge(center + uOffsets[gaiCornerIndices[i][0]] + vOffsets[gaiCornerIndices[i][1]],
                                                 directions[i], walls[i], VecFloat(lengths[i & 1]));
            }
        }
        else
        {
            for (s32 i = 0; i < 4; ++i)
            {
                arFeature.edges[3 - i] = FeatureEdge(center + uOffsets[gaiCornerIndices[(i - 3) & 3][0]] + vOffsets[gaiCornerIndices[(i - 3) & 3][1]],
                                                     directions[(i - 2) & 3], walls[(i - 2) & 3], VecFloat(lengths[(i - 2) & 1]));
            }
        }

        arFeature.ownNormal = FaceNormal(alignedAxis) * VecFloat(-sign);
        arFeature.numedges = 4;
    }
    else
    {
        if (numPerpendicular == 1)
        {
            s32 best = -1;
            for (s32 i = 0; i < 4; ++i)
            {
                const Vector3 corner = Pos() + FaceNormal(gaiOtherAxes[perpendicularAxis][0]) * (VecFloat(mDimensions[gaiOtherAxes[perpendicularAxis][0]]) * gafCornerParams[i][0])
                                     + FaceNormal(gaiOtherAxes[perpendicularAxis][1]) * (VecFloat(mDimensions[gaiOtherAxes[perpendicularAxis][1]]) * gafCornerParams[i][1]);
                const f32 dot = Dot(corner, arDir);
                if (best < 0 || dot > maxDot)
                {
                    point = corner;
                    maxDot = dot;
                    best = i;
                }
            }

            // The half edge is worked out for each end, both before either end is stored (0x82BA9078..0x82BA90A0).
            const Vector3 toStart = FaceNormal(perpendicularAxis) * VecFloat(mDimensions[perpendicularAxis]);
            const Vector3 toEnd = FaceNormal(perpendicularAxis) * VecFloat(mDimensions[perpendicularAxis]);
            arFeature.edges[0] = FeatureEdge(point - toStart, point + toEnd);
            arFeature.numedges = 1;
        }
        else
        {
            s32 best = -1;
            for (s32 i = 0; i < 8; ++i)
            {
                const Vector3 corner = Pos() + FaceNormal(0) * (VecFloat(mDimensions[0]) * (i > 3 ? 1.0f : -1.0f))
                                     + FaceNormal(1) * (VecFloat(mDimensions[1]) * gafCornerParams[i & 3][0])
                                     + FaceNormal(2) * (VecFloat(mDimensions[2]) * gafCornerParams[i & 3][1]);
                const f32 dot = Dot(corner, arDir);
                if (best < 0 || dot > maxDot)
                {
                    point = corner;
                    maxDot = dot;
                    best = i;
                }
            }

            arFeature.numedges = 0;
            arFeature.pt = point;
        }
    }
    arFeature.region = 0;
}

// ===========================================================================
// rw::collision::GPBox::GetInterval @ 0x82BA8650
//
// Projection interval of an oriented box onto a direction:
//   centre = dot3(mPos, dir)
//   radius = (|dims.x * dot3(fn0, dir)| + |dims.y * dot3(fn1, dir)|)
//          + |dims.z * dot3(fn2, dir)|              (vandc fabs; this fold order)
//   interval.min = centre - radius, interval.max = centre + radius
// ===========================================================================
void GPBox::GetInterval(math::vpu::Vector3 arDir, Interval& arInterval) const
{
    using namespace math::vpu;
    arInterval.min = arInterval.max = Dot(Pos(), arDir);
    const f32 extent = Abs(VecFloat(mDimensions[0]) * Dot(FaceNormal(0), arDir).GetFloat())
        + Abs(VecFloat(mDimensions[1]) * Dot(FaceNormal(1), arDir).GetFloat()) + Abs(VecFloat(mDimensions[2]) * Dot(FaceNormal(2), arDir).GetFloat());
    arInterval.min -= extent;
    arInterval.max += extent;
}

// ===========================================================================
// rw::collision::GPBox::GetIntervals @ 0x82BA9238
// Called by the committed FindBestSeparatingDirection through
// mMethods.mGetIntervals.
//
// Batched form of GetInterval: one projection interval per direction, with
// the three half-extent projection rows (face normal i * dimensions lane i)
// hoisted out of the loop (vspltw + vmulfp128 before the count test).
// ===========================================================================
void GPBox::GetIntervals(const math::vpu::Vector3* lapDirs, u32 auNumDirs, Interval* lapIntervals) const
{
    using namespace math::vpu;
    // ARTIST 0x82BA9254-0x82BA927C scales the three face axes by their dimension lanes.
    // DecFIGS has no body for this overload. The dots and sign clears at 0x82BA9294-0x82BA92C4
    // identify the projection and extent and match the SDK Dot and VecFloat Abs operations.
    // The aligned load at 0x82BA924C feeds all three lane reads.
    const Vector3 dimensions = mDimensions;
    const Vector3 x = Mult(mFaceNormals[0], dimensions.GetX());
    const Vector3 y = Mult(mFaceNormals[1], dimensions.GetY());
    const Vector3 z = Mult(mFaceNormals[2], dimensions.GetZ());
    for (u32 i = 0; i < auNumDirs; ++i)
    {
        const VecFloat extent = Abs(Dot(x, lapDirs[i])) + Abs(Dot(y, lapDirs[i])) + Abs(Dot(z, lapDirs[i]));
        const VecFloat projection = Dot(lapDirs[i], mPos);
        lapIntervals[i].min = projection - extent;
        lapIntervals[i].max = projection + extent;
    }
}

void GPBox::GetBBox(AABBox&) const {} // ARTIST ICF 0x82AD5078

} // namespace collision
} // namespace rw
