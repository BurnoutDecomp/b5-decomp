// Native ARTIST separating-axis family. Geometry values use the genuine
// Vector3/VecFloat ABI. VMX expressions retain their emitted rounding order;
// raw-estimate normalizations intentionally remain raw estimates.
// RimToRim's seven inputs are references (r3-r9), with output in r10.
// The radius class spelling is a machine-ABI-compatible reconstruction from
// native scalar-splat uses; no original DecFIGS rim declaration is available.
// The shared rim guard row is FLT_MIN after the attested CRT initializer.

#include "vendor/renderware/collision/GPInstance.hpp"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (DWARF volume.h:37), filled by 0x82C73D40 (slot 0x82CD3C68)
#include "rw/math/fpu/constants.h"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/vector3_operation_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/vector4_operation_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/constants_operation_inline.h"

namespace rw
{
namespace collision
{

using rw::math::vpu::Vector3;
using rw::math::vpu::VecFloat;

namespace
{
    inline __vector4 Broadcast(f32 value)
    {
        const __vector4 row = {value, value, value, value};
        return row;
    }
    inline __vector4 ReciprocalRefined(__vector4 x)
    {
        const __vector4 one = __vcfsx(__vspltisw(1), 0);
        __vector4 e = __vrefp(x);
        e = __vmaddfp(e, __vnmsubfp(e, x, one), e);
        return __vmaddfp(e, __vnmsubfp(e, x, one), e);
    }
}

namespace
{
    inline __vector4 SATInvLength(__vector4 x)
    {
        const __vector4 one=__vcfsx(__vspltisw(1),0), half=__vcfsx(__vspltisw(1),1);
        __vector4 e=__vrsqrtefp(x);
        __vector4 c=__vnmsubfp(x,__vmulfp(e,e),one);
        e=__vmaddfp(__vmulfp(e,half),c,e);
        c=__vnmsubfp(x,__vmulfp(e,e),one);
        return __vmaddfp(__vmulfp(e,half),c,e);
    }
}

// ARTIST 0x82BB4038
Vector3* FindBestSepDir_FindCandidates(Vector3* lapCandidates,
                                    const GPInstance& arGP1, const GPInstance& arGP2)
{
    Vector3* lpOut = lapCandidates;

    switch (arGP1.mNumFaceNormals)
    {
        case 3: *lpOut++ = arGP1.mFaceNormals[2];
        case 2: *lpOut++ = arGP1.mFaceNormals[1];
        case 1: *lpOut++ = arGP1.mFaceNormals[0];
        default: break;
    }
    switch (arGP2.mNumFaceNormals)
    {
        case 3: *lpOut++ = arGP2.mFaceNormals[2];
        case 2: *lpOut++ = arGP2.mFaceNormals[1];
        case 1: *lpOut++ = arGP2.mFaceNormals[0];
        default: break;
    }

    for (s32 li1 = 0; li1 < static_cast<s32>(arGP1.mNumEdgeDirections); ++li1)
    {
        for (s32 li2 = 0; li2 < static_cast<s32>(arGP2.mNumEdgeDirections); ++li2)
        {

            const Vector3 lvCross = Cross(arGP1.mEdgeDirections[li1],
                                       arGP2.mEdgeDirections[li2]);

            *lpOut = lvCross;
            const f32 lfLenSq = Dot(lvCross, lvCross);
            if (lfLenSq > rw::math::fpu::EPSILON)
            {

                *lpOut = Vector3(__vmulfp(lvCross.mV, SATInvLength(VecFloat(lfLenSq).mV)));
                ++lpOut;
            }
        }
    }

    if (arGP1.mNumEdgeDirections == 1 && arGP2.mNumEdgeDirections == 1)
    {

        const Vector3 lvCross = Cross(arGP1.mEdgeDirections[0], arGP2.mEdgeDirections[0]);

        const f32 lfCrossLen = Magnitude(lvCross);
        if (lfCrossLen > rw::math::fpu::EPSILON)
        {
            const Vector3 lvPerp1 = Cross(arGP1.mEdgeDirections[0], lvCross);
            const Vector3 lvPerp2 = Cross(arGP2.mEdgeDirections[0], lvCross);

            *lpOut = lvPerp1;
            if (static_cast<f32>(Magnitude(*lpOut)) > rw::math::fpu::EPSILON)
            {

                *lpOut = Normalize(*lpOut);
                ++lpOut;
            }

            *lpOut = lvPerp2;
            if (static_cast<f32>(Magnitude(*lpOut)) > rw::math::fpu::EPSILON)
            {
                *lpOut = Normalize(*lpOut);
                ++lpOut;
            }
        }
    }

    if (lpOut == lapCandidates)
    {
        if (arGP1.mNumEdgeDirections == 1 && arGP2.mNumEdgeDirections == 1)
        {
            const Vector3  lvDelta = Subtract(arGP1.mPos, arGP2.mPos);
            const Vector3  lvPerp  = Cross(Cross(lvDelta, arGP1.mEdgeDirections[0]), arGP1.mEdgeDirections[0]);

            *lpOut = lvPerp;
            if (static_cast<f32>(Magnitude(*lpOut)) > rw::math::fpu::EPSILON)
            {
                *lpOut = Normalize(*lpOut);
                ++lpOut;
            }
        }

        if (arGP1.mNumEdgeDirections + arGP2.mNumEdgeDirections == 1)
        {
            // Exactly one of the two has an edge, so one of the tests assigns it (0x82BB4498..0x82BB44B8).
            Vector3 lvEdge;
            if (arGP1.mNumEdgeDirections)
            {
                lvEdge = arGP1.mEdgeDirections[0];
            }
            if (arGP2.mNumEdgeDirections)
            {
                lvEdge = arGP2.mEdgeDirections[0];
            }
            const Vector3 lvDelta = Subtract(arGP1.mPos, arGP2.mPos);
            const Vector3 lvPerp  = Cross(Cross(lvDelta, lvEdge), lvEdge);

            *lpOut = lvPerp;
            if (static_cast<f32>(Magnitude(*lpOut)) > rw::math::fpu::EPSILON)
            {
                *lpOut = Normalize(*lpOut);
                ++lpOut;
            }
        }

        if (lpOut == lapCandidates)
        {
            {
                const Vector3 lvDelta = Subtract(arGP1.mPos, arGP2.mPos);

                *lpOut = lvDelta;
                if (static_cast<f32>(Magnitude(*lpOut)) > rw::math::fpu::EPSILON)
                {
                    *lpOut = Normalize(*lpOut);
                    ++lpOut;
                }
            }

            if (lpOut == lapCandidates)
            {
                return 0;
            }
        }
    }

    return lpOut;
}

// ARTIST 0x82BB4660
VecFloat FindBestSeparatingDirection(Vector3& arBestSepDir,
                                const GPInstance& arGP1, const GPInstance& arGP2)
{
    Vector3 candidates[15];
    Interval intervals1[15], intervals2[15];
    Vector3* end = FindBestSepDir_FindCandidates(candidates, arGP1, arGP2);
    if (!end)
    {
        candidates[0] = Vector3(0.0f, 0.0f, 1.0f);
        end = &candidates[1];
    }
    const u32 count = end - candidates;
    f32 bestDistance = 0.0f;
    const Vector3* best = 0;
    u32 bestFlip = 0;

    (arGP1.*(arGP1.mMethods.mGetIntervals))(candidates, count, intervals1);
    (arGP2.*(arGP2.mMethods.mGetIntervals))(candidates, count, intervals2);
    for (u32 i = 0; i < count; ++i)
    {
        const f32 flipped = intervals1[i].min - intervals2[i].max;
        const f32 forward = intervals2[i].min - intervals1[i].max;
        u32 flip;
        f32 distance;
        if (flipped > forward)
        {
            distance = flipped;
            flip = 1;
        }
        else
        {
            distance = forward;
            flip = 0;
        }
        if (!best || distance > bestDistance)
        {
            best = &candidates[i];
            bestDistance = distance;
            bestFlip = flip;
        }
    }
    if (bestFlip)
    {
        arBestSepDir = -*best;
    }
    else
    {
        arBestSepDir = *best;
    }
    return VecFloat(bestDistance);
}

// ARTIST 0x82BB47F0
VecFloat FindBestSeparatingDirectionBoxBox(Vector3& arBestSepDir,
                                      const GPInstance& arGP1, const GPInstance& arGP2)
{
    using namespace rw::math::vpu;

    const Vector3 lFace1X = arGP1.FaceNormal(0);
    const Vector3 lFace1Y = arGP1.FaceNormal(1);
    const Vector3 lFace1Z = arGP1.FaceNormal(2);
    const Vector3 lFace2X = arGP2.FaceNormal(0);
    const Vector3 lFace2Y = arGP2.FaceNormal(1);
    const Vector3 lFace2Z = arGP2.FaceNormal(2);
    const Vector3 lEdge1X = arGP1.EdgeDirection(0);
    const Vector3 lEdge1Y = arGP1.EdgeDirection(1);
    const Vector3 lEdge1Z = arGP1.EdgeDirection(2);
    const Vector3 lEdge2X = arGP2.EdgeDirection(0);
    const Vector3 lEdge2Y = arGP2.EdgeDirection(1);
    const Vector3 lEdge2Z = arGP2.EdgeDirection(2);

    Vector3 laDirections[16];
    laDirections[0] = lFace1Z;
    laDirections[1] = lFace1Y;
    laDirections[2] = lFace1X;
    laDirections[3] = lFace2Z;
    laDirections[4] = lFace2Y;
    laDirections[5] = lFace2X;
    laDirections[6] = NormalizeEstimate(Cross(lEdge1X, lEdge2X));
    laDirections[7] = NormalizeEstimate(Cross(lEdge1X, lEdge2Y));
    laDirections[8] = NormalizeEstimate(Cross(lEdge1X, lEdge2Z));
    laDirections[9] = NormalizeEstimate(Cross(lEdge1Y, lEdge2X));
    laDirections[10] = NormalizeEstimate(Cross(lEdge1Y, lEdge2Y));
    laDirections[11] = NormalizeEstimate(Cross(lEdge1Y, lEdge2Z));
    laDirections[12] = NormalizeEstimate(Cross(lEdge1Z, lEdge2X));
    laDirections[13] = NormalizeEstimate(Cross(lEdge1Z, lEdge2Y));
    laDirections[14] = NormalizeEstimate(Cross(lEdge1Z, lEdge2Z));
    laDirections[15] = laDirections[14];

    const Vector3 lCentre1 = arGP1.Pos();
    const Vector3 lCentre2 = arGP2.Pos();
    const Vector3 lExtent1X = lFace1X * arGP1.mDimensions.X();
    const Vector3 lExtent1Y = lFace1Y * arGP1.mDimensions.Y();
    const Vector3 lExtent1Z = lFace1Z * arGP1.mDimensions.Z();
    const Vector3 lExtent2X = lFace2X * arGP2.mDimensions.X();
    const Vector3 lExtent2Y = lFace2Y * arGP2.mDimensions.Y();
    const Vector3 lExtent2Z = lFace2Z * arGP2.mDimensions.Z();

    // The first direction seeds the search.
    const VecFloat lFirstCentre1 = Dot(laDirections[0], lCentre1);
    const VecFloat lFirstCentre2 = Dot(laDirections[0], lCentre2);
    const VecFloat lFirstRadius1 = Abs(Dot(lExtent1X, laDirections[0])) + Abs(Dot(lExtent1Y, laDirections[0])) + Abs(Dot(lExtent1Z, laDirections[0]));
    const VecFloat lFirstRadius2 = Abs(Dot(lExtent2X, laDirections[0])) + Abs(Dot(lExtent2Y, laDirections[0])) + Abs(Dot(lExtent2Z, laDirections[0]));
    const VecFloat lFirstMin1 = lFirstCentre1 - lFirstRadius1;
    const VecFloat lFirstMax1 = lFirstCentre1 + lFirstRadius1;
    const VecFloat lFirstMin2 = lFirstCentre2 - lFirstRadius2;
    const VecFloat lFirstMax2 = lFirstCentre2 + lFirstRadius2;
    const VecFloat lFirst1 = lFirstMin1 - lFirstMax2;
    const VecFloat lFirst2 = lFirstMin2 - lFirstMax1;
    const MaskScalar lFirstReversed = CompGreaterThan(lFirst1, lFirst2);
    const VecFloat lOne = GetVecFloat_One();
    const Vector4 lOnes(lOne.mV);
    VecFloat lBestSeparation = Select(lFirstReversed, lFirst1, lFirst2);
    VecFloat lBestSign = Select(lFirstReversed, GetVecFloat_NegativeOne(), lOne);
    Vector3 lBestDirection = laDirections[0];

    for (u32 luFirst = 0; luFirst < 16; luFirst += 4)
    {
        const Vector4 lProjection1 = Vector4(Dot(laDirections[luFirst], lCentre1), Dot(laDirections[luFirst + 1], lCentre1), Dot(laDirections[luFirst + 2], lCentre1), Dot(laDirections[luFirst + 3], lCentre1));
        const Vector4 lRadius1 = Abs(Vector4(Dot(lExtent1X, laDirections[luFirst]), Dot(lExtent1X, laDirections[luFirst + 1]), Dot(lExtent1X, laDirections[luFirst + 2]), Dot(lExtent1X, laDirections[luFirst + 3]))) + Abs(Vector4(Dot(lExtent1Y, laDirections[luFirst]), Dot(lExtent1Y, laDirections[luFirst + 1]), Dot(lExtent1Y, laDirections[luFirst + 2]), Dot(lExtent1Y, laDirections[luFirst + 3]))) + Abs(Vector4(Dot(lExtent1Z, laDirections[luFirst]), Dot(lExtent1Z, laDirections[luFirst + 1]), Dot(lExtent1Z, laDirections[luFirst + 2]), Dot(lExtent1Z, laDirections[luFirst + 3])));
        const Vector4 lProjection2 = Vector4(Dot(laDirections[luFirst], lCentre2), Dot(laDirections[luFirst + 1], lCentre2), Dot(laDirections[luFirst + 2], lCentre2), Dot(laDirections[luFirst + 3], lCentre2));
        const Vector4 lRadius2 = Abs(Vector4(Dot(lExtent2X, laDirections[luFirst]), Dot(lExtent2X, laDirections[luFirst + 1]), Dot(lExtent2X, laDirections[luFirst + 2]), Dot(lExtent2X, laDirections[luFirst + 3]))) + Abs(Vector4(Dot(lExtent2Y, laDirections[luFirst]), Dot(lExtent2Y, laDirections[luFirst + 1]), Dot(lExtent2Y, laDirections[luFirst + 2]), Dot(lExtent2Y, laDirections[luFirst + 3]))) + Abs(Vector4(Dot(lExtent2Z, laDirections[luFirst]), Dot(lExtent2Z, laDirections[luFirst + 1]), Dot(lExtent2Z, laDirections[luFirst + 2]), Dot(lExtent2Z, laDirections[luFirst + 3])));
        const Vector4 lMin1 = lProjection1 - lRadius1;
        const Vector4 lMax1 = lProjection1 + lRadius1;
        const Vector4 lMin2 = lProjection2 - lRadius2;
        const Vector4 lMax2 = lProjection2 + lRadius2;
        const Vector4 lSeparation1 = lMin1 - lMax2;
        const Vector4 lSeparation2 = lMin2 - lMax1;
        const Mask4 lReversed = CompGreaterThan(lSeparation1, lSeparation2);
        const Vector4 lSeparation = Select(lReversed, lSeparation1, lSeparation2);
        const Vector4 lSign = Select(lReversed, -lOnes, lOnes);

        MaskScalar lBetter;
        lBetter = CompGreaterThan(lSeparation.X(), lBestSeparation);
        lBestSeparation = Select(lBetter, lSeparation.X(), lBestSeparation);
        lBestDirection = Select(lBetter, laDirections[luFirst], lBestDirection);
        lBestSign = Select(lBetter, lSign.X(), lBestSign);
        lBetter = CompGreaterThan(lSeparation.Y(), lBestSeparation);
        lBestSeparation = Select(lBetter, lSeparation.Y(), lBestSeparation);
        lBestDirection = Select(lBetter, laDirections[luFirst + 1], lBestDirection);
        lBestSign = Select(lBetter, lSign.Y(), lBestSign);
        lBetter = CompGreaterThan(lSeparation.Z(), lBestSeparation);
        lBestSeparation = Select(lBetter, lSeparation.Z(), lBestSeparation);
        lBestDirection = Select(lBetter, laDirections[luFirst + 2], lBestDirection);
        lBestSign = Select(lBetter, lSign.Z(), lBestSign);
        lBetter = CompGreaterThan(lSeparation.W(), lBestSeparation);
        lBestSeparation = Select(lBetter, lSeparation.W(), lBestSeparation);
        lBestDirection = Select(lBetter, laDirections[luFirst + 3], lBestDirection);
        lBestSign = Select(lBetter, lSign.W(), lBestSign);
    }

    arBestSepDir = lBestDirection * lBestSign;
    return lBestSeparation;
}

// ARTIST 0x82BAA1F0
VecFloat FindBestSeparatingDirectionSphSph(Vector3& arBestSepDir,
                                      const GPInstance& arGP1, const GPInstance& arGP2)
{
    const __vector4 delta = __vsubfp(arGP2.mPos.mV, arGP1.mPos.mV);
    const __vector4 square = __vmsum3fp(delta, delta);
    const __vector4 zero = __vspltisw(0);
    const __vector4 one = __vcfsx(__vspltisw(1), 0);
    const __vector4 half = __vcfsx(__vspltisw(1), 1);
    __vector4 estimate = __vrsqrtefp(square);
    __vector4 correction = __vnmsubfp(square, __vmulfp(estimate, estimate), one);
    estimate = __vmaddfp(__vmulfp(estimate, half), correction, estimate);
    correction = __vnmsubfp(square, __vmulfp(estimate, estimate), one);
    estimate = __vmaddfp(__vmulfp(estimate, half), correction, estimate);
    const __vector4 magnitude = __vsel(__vmulfp(square, estimate), zero, __vcmpeqfp(square, zero));
    arBestSepDir.mV = __vmulfp(delta, estimate);
    return VecFloat(magnitude);
}

static const u32 KU_CYLINDER_SAT_MAX_CANDIDATES = 16u;

extern u32 FindBestSepDirWithCylinder_FindCandidates(
    Vector3* lapCandidates, const GPCylinder& arGPCylinder, const GPInstance& arGPOther);

extern VecFloat FindBestSepDirWithCylinder_Evaluate(
    Vector3& arBestSepDir, Vector3* lapCandidates, u32 aiCandidateResult,
    const GPCylinder& arGPCylinder, const GPInstance& arGPOther);

// ARTIST 0x82BB76E8
VecFloat FindBestSepDirWithCylinder(Vector3& arBestSepDir,
                               const GPCylinder& arGPCylinder, const GPInstance& arGPOther)
{

    // ARTIST 0x82BB76F0..0x82BB76F8 reserves sixteen vectors before the saved GPRs.
    Vector3 laCandidates[KU_CYLINDER_SAT_MAX_CANDIDATES];

    const u32 liCandidateResult =
        FindBestSepDirWithCylinder_FindCandidates(laCandidates, arGPCylinder, arGPOther);

    return FindBestSepDirWithCylinder_Evaluate(arBestSepDir, laCandidates,
                                               liCandidateResult, arGPCylinder, arGPOther);
}

static const f32 KF_RIM_FLT_MIN = 1.1754944e-38f;

static const f32 KF_RIM_DEGENERATE_EPSILON = KF_RIM_FLT_MIN;

static const f32 KF_RIM_RADIUS_TOLERANCE_SCALE = 1.0e-7f;

// ARTIST 0x82BB53F8
// 0x8327EFB0 (.bss, filled by 0x82C73DA8 from 0x82180894 = FLT_MIN): the square of a length that counts as none; the rim tests read it at
// 0x82BB5424, 0x82BB5864 and 0x82BB5B88. Our name: no build at hand has one.
static const VecFloat VEC_RIM_MINIMUM(rw::math::fpu::MIN_FLOAT);

// The point of the rim nearest to a point: the point's offset in the plane of the rim, scaled to the radius. ARTIST expands it three times in
// RimToEdge (0x82BB5428..0x82BB5480, 0x82BB542C..0x82BB54DC, 0x82BB5580..0x82BB55D8) and keeps no copy, hence the forced inlining. The offset is
// multiplied by the reciprocal length twice unless its square is below VEC_RIM_MINIMUM. No build at hand has the names of this helper and the next.
static __forceinline VecFloat ReciprocalLengthFast(VecFloat::InParam aSquare)
{
    using rw::math::vpu::VectorIntrinsic;
    const VectorIntrinsic lEstimate = __vrsqrtefp(aSquare.mV);
    const VectorIntrinsic lOne = __vcfsx(__vspltisw(1), 0);
    const VectorIntrinsic lHalf = __vcfsx(__vspltisw(1), 1);
    return VecFloat(__vmaddfp(__vmulfp(lEstimate, lHalf), __vnmsubfp(aSquare.mV, __vmulfp(lEstimate, lEstimate), lOne), lEstimate));
}

// Expanded at 0x82BB5428, 0x82BB542C and 0x82BB5580 (see above).
static __forceinline Vector3 NearestRimPoint(Vector3::InParam aRimCentre, Vector3::InParam aRimAxis, VecFloat::InParam aRimRadius, Vector3::InParam aOffset, VecFloat::InParam aHeight)
{
    using namespace rw::math::vpu;
    const Vector3 lOffset = aOffset - aRimAxis * aHeight;
    const VecFloat lSquare = MagnitudeSquared(lOffset);
    const Vector3 lDirection = lOffset * ReciprocalLengthFast(lSquare);
    return aRimCentre + Select(CompLessThan(lSquare, VEC_RIM_MINIMUM), lDirection, lDirection * ReciprocalLengthFast(lSquare)) * aRimRadius;
}

Vector3 RimToEdge(Vector3 aRimCentre, Vector3 aRimAxis, VecFloat aRimRadius,
                  Vector3 aEdgeP1, Vector3 aEdgeP2)
{
    using namespace rw::math::vpu;

    const Vector3 lOffset1 = aEdgeP1 - aRimCentre;
    const Vector3 lOffset2 = aEdgeP2 - aRimCentre;
    const Vector3 lEdge = aEdgeP2 - aEdgeP1;
    const VecFloat lHeight1 = Dot(lOffset1, aRimAxis);
    const VecFloat lHeight2 = Dot(lOffset2, aRimAxis);
    Vector3 lEdgePoint1 = aEdgeP1;
    Vector3 lEdgePoint2 = aEdgeP2;
    Vector3 lRimPoint1 = NearestRimPoint(aRimCentre, aRimAxis, aRimRadius, lOffset1, lHeight1);
    VecFloat lDistance1 = Dot(lRimPoint1 - aEdgeP1, lEdge);
    Vector3 lRimPoint2 = NearestRimPoint(aRimCentre, aRimAxis, aRimRadius, lOffset2, lHeight2);
    VecFloat lDistance2 = Dot(lRimPoint2 - aEdgeP2, lEdge);

    // End 1 is the one with the larger distance along the edge.
    if (lDistance2 > lDistance1)
    {
        const Vector3 lRimPoint = lRimPoint1;
        const VecFloat lDistance = lDistance1;
        lRimPoint1 = lRimPoint2;
        lDistance1 = lDistance2;
        lEdgePoint1 = aEdgeP2;
        lEdgePoint2 = aEdgeP1;
        lRimPoint2 = lRimPoint;
        lDistance2 = lDistance;
    }

    // Ten steps between bisection and false position; the share of the bisection halves each time.
    VecFloat lWeight = GetVecFloat_One();
    for (s32 liStep = 0; liStep < 10; ++liStep)
    {
        const VecFloat lTotal = lWeight + GetVecFloat_One();
        const VecFloat lHalf = lWeight * GetVecFloat_Half();
        const VecFloat lTime = (Reciprocal(lDistance1 - lDistance2) * lDistance1 + lHalf) * Reciprocal(lTotal);
        const Vector3 lEdgePoint = lEdgePoint2 * lTime + lEdgePoint1 * (GetVecFloat_One() - lTime);
        const Vector3 lRimPoint = NearestRimPoint(aRimCentre, aRimAxis, aRimRadius, lEdgePoint - aRimCentre, Dot(lEdgePoint - aRimCentre, aRimAxis));
        const VecFloat lDistance = Dot(lRimPoint - lEdgePoint, lEdge);
        const MaskScalar lBelow = CompLessThan(lDistance, GetVecFloat_Zero());
        lRimPoint2 = Select(lBelow, lRimPoint, lRimPoint2);
        lRimPoint1 = Select(lBelow, lRimPoint1, lRimPoint);
        lEdgePoint2 = Select(lBelow, lEdgePoint, lEdgePoint2);
        lDistance2 = Select(lBelow, lDistance, lDistance2);
        lEdgePoint1 = Select(lBelow, lEdgePoint1, lEdgePoint);
        lWeight = lHalf;
        lDistance1 = Select(lBelow, lDistance1, lDistance);
    }

    Vector3 lDirection;
    Vector3 lTangent;
    if (lDistance1 > -lDistance2)
    {
        lDirection = lEdgePoint2 - lRimPoint2;
        lTangent = Cross(lRimPoint2 - aRimCentre, aRimAxis);
    }
    else
    {
        lDirection = lEdgePoint1 - lRimPoint1;
        lTangent = Cross(lRimPoint1 - aRimCentre, aRimAxis);
    }

    // Rim and edge touch: the direction square to both.
    return Select(CompLessThan(MagnitudeSquared(lDirection), VEC_RIM_MINIMUM), NormalizeFast(Cross(lTangent, lEdge)), NormalizeFast(lDirection));
}

// ARTIST 0x82BB56C8
bool RimToRim(const Vector3& aRimCentre1, const Vector3& aRimAxis1, const VecFloat& aRimRadius1,
                const Vector3& aRimCentre2, const Vector3& aRimAxis2, const VecFloat& aRimRadius2,
                const Vector3& aSepDir, Vector3* lpCandidate)
{

    __vector4 v0, v1, v2, v3, v4, v5, v6, v7;
    __vector4 v8, v9, v10, v11, v12, v13, v19, v20;
    __vector4 v21, v22, v23, v24, v25, v26, v27, v28;
    __vector4 v29, v30, v31;
    unsigned int cr;
    bool allGreater = false;
    u32 iteration = 0;
    f32 scalarFraction = 0.0f;
    v7 = aRimRadius1.mV;
    v27 = aRimRadius2.mV;
    v13 = __vminfp(v7, v27);
    v0 = Broadcast(KF_RIM_RADIUS_TOLERANCE_SCALE);
    v0 = __vspltw(v0, 0);
    v23 = __vmulfp(v13, v0);
    v12 = Broadcast(KF_RIM_FLT_MIN);
    v12 = __vspltw(v12, 0);
    v0 = __vcmpgtfpR(v12, v23, &cr);
    allGreater = (cr & 0x80) != 0;
    if (!allGreater) goto L82BB5748;
L82BB5740:
    return false;
L82BB5748:
    v10 = aRimAxis1.mV;
    v9 = __vmulfp(v27, v27);
    v6 = __vpermwi(v10, 0x63);
    v0 = aSepDir.mV;
    v4 = __vpermwi(v0, 0x63);
    v11 = aRimAxis2.mV;
    v31 = __vpermwi(v11, 0x63);
    v8 = aRimCentre1.mV;
    v30 = __vpermwi(v0, 0x63);
    v13 = aRimCentre2.mV;
    v6 = __vmulfp(v0, v6);
    v3 = __vpermwi(v11, 0x63);
    v2 = __vpermwi(v11, 0x63);
    v31 = __vmulfp(v0, v31);
    v12 = __vnmsubfp(v4, v10, v6);
    v6 = __vnmsubfp(v30, v11, v31);
    v12 = __vpermwi(v12, 0x63);
    v6 = __vpermwi(v6, 0x63);
    v12 = __vmulfp(v12, v7);
    v4 = __vmaddfp(v6, v27, v13);
    v30 = __vsubfp(v8, v12);
    v12 = __vsubfp(v30, v13);
    v6 = __vmulfp(v12, v3);
    v12 = __vpermwi(v12, 0x63);
    v12 = __vnmsubfp(v12, v11, v6);
    v12 = __vpermwi(v12, 0x63);
    v6 = v12;
    v12 = __vpermwi(v12, 0x63);
    v12 = __vmulfp(v11, v12);
    v12 = __vnmsubfp(v2, v6, v12);
    v12 = __vpermwi(v12, 0x63);
    v12 = __vmsum3fp(v12, v12);
    v12 = __vcmpgtfpR(v9, v12, &cr);
    allGreater = (cr & 0x80) != 0;
    if (allGreater) goto L82BB5740;
    v2 = __vsubfp(v4, v8);
    v6 = __vpermwi(v10, 0x63);
    v5 = __vpermwi(v10, 0x63);
    v9 = __vmulfp(v7, v7);
    v6 = __vmulfp(v2, v6);
    v3 = __vpermwi(v2, 0x63);
    v12 = __vnmsubfp(v3, v10, v6);
    v12 = __vpermwi(v12, 0x63);
    v6 = v12;
    v12 = __vpermwi(v12, 0x63);
    v12 = __vmulfp(v10, v12);
    v12 = __vnmsubfp(v5, v6, v12);
    v12 = __vpermwi(v12, 0x63);
    v12 = __vmsum3fp(v12, v12);
    v12 = __vcmpgtfpR(v9, v12, &cr);
    allGreater = (cr & 0x80) != 0;
    if (allGreater) goto L82BB5740;
    v12 = __vsubfp(v8, v13);
    v24 = __vspltisw(-1);
    v9 = __vslw(v24, v24);
    v0 = __vmsum3fp(v12, v0);
    v0 = __vandc(v0, v9);
    v0 = __vcmpgtfpR(v23, v0, &cr);
    allGreater = (cr & 0x80) != 0;
    if (!allGreater) goto L82BB59F0;
    v6 = __vmsum3fp(v2, v10);
    v0 = __vspltisw(1);
    v12 = __vcfsx(v0, 0);
    v9 = __vcfsx(v0, 1);
    v5 = Broadcast(KF_RIM_DEGENERATE_EPSILON);
    v0 = __vmulfp(v10, v6);
    v6 = __vsubfp(v2, v0);
    v10 = __vmsum3fp(v6, v6);
    v0 = __vrsqrtefp(v10);
    v4 = v10;
    v3 = v10;
    v10 = __vcmpgefp(v10, v5);
    v2 = __vmulfp(v0, v0);
    v31 = __vmulfp(v0, v0);
    v10 = __vnor(v10, v10);
    v1 = __vmulfp(v0, v9);
    v30 = __vmulfp(v0, v9);
    v4 = __vnmsubfp(v4, v2, v12);
    v3 = __vnmsubfp(v3, v31, v12);
    v4 = __vmaddfp(v1, v4, v0);
    v3 = __vmaddfp(v30, v3, v0);
    v0 = __vmulfp(v6, v4);
    v6 = v0;
    v0 = __vmulfp(v0, v3);
    v0 = __vsel(v0, v6, v10);
    v8 = __vmaddfp(v0, v7, v8);
    v0 = __vsubfp(v8, v13);
    v10 = __vmsum3fp(v0, v11);
    v11 = __vmulfp(v11, v10);
    v10 = __vsubfp(v0, v11);
    v0 = Broadcast(KF_RIM_FLT_MIN);
    v7 = __vspltw(v0, 0);
    v11 = __vmsum3fp(v10, v10);
    v0 = __vrsqrtefp(v11);
    v6 = v11;
    v4 = v11;
    v11 = __vcmpgefp(v11, v5);
    v5 = __vmulfp(v0, v0);
    v2 = __vmulfp(v0, v0);
    v11 = __vnor(v11, v11);
    v3 = __vmulfp(v0, v9);
    v1 = __vmulfp(v0, v9);
    v6 = __vnmsubfp(v6, v5, v12);
    v5 = __vnmsubfp(v4, v2, v12);
    v6 = __vmaddfp(v3, v6, v0);
    v5 = __vmaddfp(v1, v5, v0);
    v0 = __vmulfp(v10, v6);
    v10 = v0;
    v0 = __vmulfp(v0, v5);
    v0 = __vsel(v0, v10, v11);
    v0 = __vmaddfp(v0, v27, v13);
    v0 = __vsubfp(v0, v8);
    v13 = __vmsum3fp(v0, v0);
    lpCandidate->mV = v0;
    v11 = __vcmpgtfpR(v13, v7, &cr);
    allGreater = (cr & 0x80) != 0;
    if (!allGreater) goto L82BB5990;
    v11 = __vrsqrtefp(v13);
    v10 = v13;
    v8 = v13;
    v13 = __vmulfp(v11, v11);
    v7 = __vmulfp(v11, v9);
    v13 = __vnmsubfp(v10, v13, v12);
    v13 = __vmaddfp(v7, v13, v11);
    v11 = __vmulfp(v13, v13);
    v10 = __vmulfp(v13, v9);
    v12 = __vnmsubfp(v8, v11, v12);
    v13 = __vmaddfp(v10, v12, v13);
    v0 = __vmulfp(v0, v13);
    goto L82BB610C;
L82BB5990:
    v0 = aRimAxis2.mV;
    v13 = aRimAxis1.mV;
    v13 = __vaddfp(v13, v0);
    v0 = aSepDir.mV;
    v11 = v0;
    v0 = __vpermwi(v0, 0x63);
    v0 = __vmulfp(v13, v0);
    v13 = __vpermwi(v13, 0x63);
    v0 = __vnmsubfp(v13, v11, v0);
    v13 = __vpermwi(v0, 0x63);
    v0 = __vmsum3fp(v13, v13);
    v11 = v0;
    v10 = v0;
    v0 = __vrsqrtefp(v0);
    v8 = __vmulfp(v0, v0);
    v7 = __vmulfp(v0, v9);
    v11 = __vnmsubfp(v11, v8, v12);
    v0 = __vmaddfp(v7, v11, v0);
    v11 = __vmulfp(v0, v0);
    v9 = __vmulfp(v0, v9);
    v12 = __vnmsubfp(v10, v11, v12);
    v0 = __vmaddfp(v9, v12, v0);
    v0 = __vmulfp(v13, v0);
    goto L82BB610C;
L82BB59F0:
    v3 = __vaddfp(v7, v27);
    v12 = __vmsum3fp(v12, v12);
    v31 = v8;
    v0 = __vmulfp(v3, v3);
    v0 = __vcmpgtfpR(v0, v12, &cr);
    allGreater = (cr & 0x80) != 0;
    if (!allGreater) goto L82BB5B70;
    v0 = Broadcast(KF_RIM_FLT_MIN);
    v0 = __vspltw(v0, 0);
    v0 = __vcmpgtfpR(v12, v0, &cr);
    allGreater = (cr & 0x80) != 0;
    if (!allGreater) goto L82BB5B70;
    v9 = __vrsqrtefp(v12);
    v5 = __vspltisw(1);
    v6 = __vspltisw(0);
    v0 = __vcfsx(v5, 0);
    v5 = __vcfsx(v5, 1);
    v22 = __vcmpeqfp(v6, v12);
    v26 = __vmulfp(v9, v9);
    v28 = Broadcast(0.5f);
    v28 = __vspltw(v28, 0);
    v1 = __vnmsubfp(v12, v26, v0);
    v26 = __vmulfp(v9, v5);
    v9 = __vmaddfp(v26, v1, v9);
    v1 = __vmulfp(v9, v9);
    v26 = __vmulfp(v9, v5);
    v1 = __vnmsubfp(v12, v1, v0);
    v9 = __vmaddfp(v26, v1, v9);
    v12 = __vmulfp(v12, v9);
    v12 = __vsel(v12, v6, v22);
    v9 = __vaddfp(v12, v3);
    v26 = v12;
    v20 = v12;
    v9 = __vmulfp(v9, v28);
    v3 = __vsubfp(v9, v12);
    v1 = __vsubfp(v9, v7);
    v29 = __vsubfp(v9, v27);
    v9 = __vmulfp(v9, v3);
    v9 = __vmulfp(v9, v1);
    v1 = __vrefp(v12);
    v9 = __vmulfp(v9, v29);
    v29 = v6;
    v3 = __vrsqrtefp(v9);
    v21 = __vcmpeqfp(v6, v9);
    v6 = __vrefp(v7);
    v28 = __vmulfp(v3, v3);
    v25 = __vmulfp(v3, v5);
    v12 = __vnmsubfp(v9, v28, v0);
    v28 = __vnmsubfp(v6, v7, v0);
    v12 = __vmaddfp(v25, v12, v3);
    v3 = Broadcast(2.0f);
    v19 = __vspltw(v3, 0);
    v3 = __vnmsubfp(v1, v26, v0);
    v5 = __vmulfp(v12, v5);
    v3 = __vmaddfp(v1, v3, v1);
    v1 = __vmulfp(v12, v12);
    v1 = __vnmsubfp(v9, v1, v0);
    v5 = __vmaddfp(v5, v1, v12);
    v12 = __vmaddfp(v6, v28, v6);
    v6 = __vnmsubfp(v3, v20, v0);
    v9 = __vmulfp(v9, v5);
    v0 = __vnmsubfp(v12, v7, v0);
    v6 = __vmaddfp(v3, v6, v3);
    v9 = __vsel(v9, v29, v21);
    v0 = __vmaddfp(v12, v0, v12);
    v9 = __vmulfp(v9, v19);
    v9 = __vmulfp(v6, v9);
    v6 = __vsubfp(v30, v8);
    v0 = __vmulfp(v0, v9);
    v31 = __vmaddfp(v6, v0, v31);
L82BB5B70:
    v9 = __vsubfp(v31, v13);
    v5 = __vmsum3fp(v2, v10);
    v12 = __vspltisw(1);
    v21 = __vpermwi(v11, 0x63);
    v0 = __vcfsx(v12, 0);
    v12 = __vcfsx(v12, 1);
    v6 = Broadcast(KF_RIM_DEGENERATE_EPSILON);
    v3 = __vmsum3fp(v9, v11);
    v5 = __vmulfp(v10, v5);
    v1 = __vmulfp(v11, v3);
    v3 = __vsubfp(v2, v5);
    v2 = __vsubfp(v9, v1);
    v5 = __vmsum3fp(v2, v2);
    v9 = __vrsqrtefp(v5);
    v1 = v5;
    v31 = v5;
    v5 = __vcmpgefp(v5, v6);
    v30 = __vmulfp(v9, v9);
    v28 = __vmulfp(v9, v9);
    v5 = __vnor(v5, v5);
    v29 = __vmulfp(v9, v12);
    v26 = __vmulfp(v9, v12);
    v1 = __vnmsubfp(v1, v30, v0);
    v31 = __vnmsubfp(v31, v28, v0);
    v1 = __vmaddfp(v29, v1, v9);
    v31 = __vmaddfp(v26, v31, v9);
    v9 = __vmulfp(v2, v1);
    v2 = v9;
    v9 = __vmulfp(v9, v31);
    v9 = __vsel(v9, v2, v5);
    v5 = __vmsum3fp(v3, v3);
    v2 = __vmaddfp(v9, v27, v13);
    v1 = __vsubfp(v2, v8);
    v31 = v5;
    v9 = __vrsqrtefp(v5);
    v29 = v5;
    v5 = __vcmpgefp(v5, v6);
    v20 = __vsubfp(v2, v13);
    v30 = __vmsum3fp(v1, v10);
    v28 = __vmulfp(v9, v9);
    v26 = __vmulfp(v9, v12);
    v25 = __vmulfp(v9, v9);
    v22 = __vmulfp(v9, v12);
    v31 = __vnmsubfp(v31, v28, v0);
    v29 = __vnmsubfp(v29, v25, v0);
    v30 = __vmulfp(v10, v30);
    v25 = __vsubfp(v4, v13);
    v31 = __vmaddfp(v26, v31, v9);
    v29 = __vmaddfp(v22, v29, v9);
    v22 = __vpermwi(v11, 0x63);
    v1 = __vsubfp(v1, v30);
    v30 = __vnor(v5, v5);
    v3 = __vmulfp(v3, v31);
    v5 = __vmsum3fp(v1, v1);
    v28 = v3;
    v3 = __vmulfp(v3, v29);
    v9 = __vrsqrtefp(v5);
    v31 = v5;
    v3 = __vsel(v3, v28, v30);
    v30 = __vmaddfp(v3, v7, v8);
    v3 = __vmulfp(v9, v9);
    v29 = __vmulfp(v9, v12);
    v28 = __vmulfp(v9, v12);
    v3 = __vnmsubfp(v5, v3, v0);
    v5 = __vcmpgefp(v5, v6);
    v3 = __vmaddfp(v29, v3, v9);
    v29 = __vmulfp(v9, v9);
    v5 = __vnor(v5, v5);
    v3 = __vmulfp(v1, v3);
    v31 = __vnmsubfp(v31, v29, v0);
    v1 = __vsubfp(v30, v13);
    v9 = __vmaddfp(v28, v31, v9);
    v9 = __vmulfp(v3, v9);
    v9 = __vsel(v9, v3, v5);
    v5 = __vpermwi(v1, 0x63);
    v5 = __vmulfp(v11, v5);
    v26 = __vmaddfp(v9, v7, v8);
    v9 = __vnmsubfp(v22, v1, v5);
    v9 = __vpermwi(v9, 0x63);
    v1 = __vmsum3fp(v25, v9);
    v9 = __vsubfp(v26, v13);
    v5 = v9;
    v9 = __vpermwi(v9, 0x63);
    v9 = __vmulfp(v11, v9);
    v9 = __vnmsubfp(v21, v5, v9);
    v9 = __vpermwi(v9, 0x63);
    v5 = __vmsum3fp(v20, v9);
    v9 = Broadcast(0.0f);
    v9 = __vspltw(v9, 0);
    v3 = __vmulfp(v1, v5);
    v9 = __vcmpgtfpR(v3, v9, &cr);
    allGreater = (cr & 0x80) != 0;
    if (!allGreater) goto L82BB5DD0;
    v9 = __vaddfp(v13, v13);
    v4 = __vsubfp(v9, v4);
    v9 = __vsubfp(v4, v8);
    v3 = __vmsum3fp(v9, v10);
    v3 = __vmulfp(v10, v3);
    v1 = __vsubfp(v9, v3);
    v3 = __vmsum3fp(v1, v1);
    v9 = __vrsqrtefp(v3);
    v31 = v3;
    v30 = v3;
    v3 = __vcmpgefp(v3, v6);
    v29 = __vmulfp(v9, v9);
    v25 = __vmulfp(v9, v9);
    v3 = __vnor(v3, v3);
    v28 = __vmulfp(v9, v12);
    v22 = __vmulfp(v9, v12);
    v31 = __vnmsubfp(v31, v29, v0);
    v30 = __vnmsubfp(v30, v25, v0);
    v31 = __vmaddfp(v28, v31, v9);
    v30 = __vmaddfp(v22, v30, v9);
    v9 = __vmulfp(v1, v31);
    v31 = __vsubfp(v4, v13);
    v1 = v9;
    v9 = __vmulfp(v9, v30);
    v9 = __vsel(v9, v1, v3);
    v1 = __vpermwi(v11, 0x63);
    v30 = __vmaddfp(v9, v7, v8);
    v9 = __vsubfp(v30, v13);
    v3 = __vpermwi(v9, 0x63);
    v3 = __vmulfp(v11, v3);
    v9 = __vnmsubfp(v1, v9, v3);
    v9 = __vpermwi(v9, 0x63);
    v1 = __vmsum3fp(v31, v9);
    v9 = Broadcast(0.0f);
    v9 = __vspltw(v9, 0);
    v3 = __vmulfp(v1, v5);
    v9 = __vcmpgtfpR(v3, v9, &cr);
    allGreater = (cr & 0x80) != 0;
    if (allGreater) goto L82BB5740;
L82BB5DD0:
    v9 = __vcmpgtfpR(v1, v5, &cr);
    allGreater = (cr & 0x80) != 0;
    if (!allGreater) goto L82BB5E08;
    v9 = v26;
    v3 = v2;
    v31 = v5;
    v26 = v30;
    v2 = v4;
    v5 = v1;
    v30 = v9;
    v4 = v3;
    v1 = v31;
L82BB5E08:
    iteration = 0;
    v9 = Broadcast(1.0f);
    v25 = __vspltw(v9, 0);
L82BB5E24:
    v9 = __vslw(v24, v24);
    v9 = __vxor(v1, v9);
    v9 = __vcmpgtfpR(v5, v9, &cr);
    allGreater = (cr & 0x80) != 0;
    if (!allGreater) goto L82BB5E74;
    v9 = __vslw(v24, v24);
    v9 = __vxor(v23, v9);
    v9 = __vcmpgtfpR(v1, v9, &cr);
    allGreater = (cr & 0x80) != 0;
    if (allGreater) goto L82BB5E64;
    if (iteration != 10) goto L82BB5E8C;
L82BB5E64:
    v13 = __vsubfp(v4, v13);
    v8 = __vsubfp(v30, v8);
    v9 = __vsubfp(v4, v30);
    goto L82BB607C;
L82BB5E74:
    v9 = __vcmpgtfpR(v23, v5, &cr);
    allGreater = (cr & 0x80) != 0;
    if (allGreater) goto L82BB6070;
    if (iteration == 10) goto L82BB6070;
L82BB5E8C:
    v9 = __vsubfp(v5, v1);
    v3 = Broadcast(1.0f);
    v28 = v9;
    v3 = __vspltw(v3, 0);
    v29 = v9;
    v9 = __vrefp(v9);
    v3 = __vaddfp(v25, v3);
    v31 = Broadcast(0.5f);
    v31 = __vspltw(v31, 0);
    v31 = __vmulfp(v25, v31);
    v29 = __vnmsubfp(v9, v29, v0);
    v22 = v3;
    v21 = v3;
    v3 = __vrefp(v3);
    v9 = __vmaddfp(v9, v29, v9);
    v29 = __vnmsubfp(v3, v22, v0);
    v3 = __vmaddfp(v3, v29, v3);
    v29 = __vnmsubfp(v9, v28, v0);
    v9 = __vmaddfp(v9, v29, v9);
    v9 = __vmaddfp(v9, v5, v31);
    v31 = __vnmsubfp(v3, v21, v0);
    v3 = __vmaddfp(v3, v31, v3);
    v9 = __vmulfp(v3, v9);
    scalarFraction = v9.x;
    scalarFraction = 1.0f - scalarFraction;
    v3 = Broadcast(scalarFraction);
    v3 = __vspltw(v3, 0);
    v3 = __vmulfp(v2, v3);
    v9 = __vmaddfp(v4, v9, v3);
    v3 = __vsubfp(v9, v13);
    v9 = __vmsum3fp(v3, v3);
    v29 = v9;
    v31 = v9;
    v9 = __vrsqrtefp(v9);
    v28 = __vmulfp(v9, v9);
    v22 = __vmulfp(v9, v12);
    v31 = __vnmsubfp(v31, v28, v0);
    v9 = __vmaddfp(v22, v31, v9);
    v31 = __vmulfp(v9, v9);
    v28 = __vmulfp(v9, v12);
    v31 = __vnmsubfp(v29, v31, v0);
    v9 = __vmaddfp(v28, v31, v9);
    v9 = __vmulfp(v3, v9);
    v29 = __vmaddfp(v9, v27, v13);
    v9 = __vsubfp(v29, v8);
    v3 = __vmsum3fp(v9, v10);
    v3 = __vmulfp(v10, v3);
    v31 = __vsubfp(v9, v3);
    v3 = __vmsum3fp(v31, v31);
    v9 = __vrsqrtefp(v3);
    v22 = __vmulfp(v9, v9);
    v21 = __vmulfp(v9, v12);
    v20 = __vmulfp(v9, v12);
    v28 = __vnmsubfp(v3, v22, v0);
    v22 = __vmulfp(v9, v9);
    v28 = __vmaddfp(v21, v28, v9);
    v31 = __vmulfp(v31, v28);
    v28 = __vcmpgefp(v3, v6);
    v3 = __vnmsubfp(v3, v22, v0);
    v21 = v31;
    v9 = __vmaddfp(v20, v3, v9);
    v22 = __vpermwi(v11, 0x63);
    v20 = __vsubfp(v29, v13);
    v3 = Broadcast(0.0f);
    v9 = __vmulfp(v31, v9);
    v31 = __vspltw(v3, 0);
    v3 = __vnor(v28, v28);
    v9 = __vsel(v9, v21, v3);
    v3 = __vmaddfp(v9, v7, v8);
    v9 = __vsubfp(v3, v13);
    v28 = v9;
    v9 = __vpermwi(v9, 0x63);
    v9 = __vmulfp(v11, v9);
    v9 = __vnmsubfp(v22, v28, v9);
    v9 = __vpermwi(v9, 0x63);
    v9 = __vmsum3fp(v20, v9);
    v31 = __vcmpgtfpR(v31, v9, &cr);
    allGreater = (cr & 0x80) != 0;
    if (!allGreater) goto L82BB6038;
    v4 = v29;
    v30 = v3;
    v1 = v9;
    goto L82BB6044;
L82BB6038:
    v2 = v29;
    v26 = v3;
    v5 = v9;
L82BB6044:
    ++iteration;
    v9 = Broadcast(0.5f);
    v9 = __vspltw(v9, 0);
    v25 = __vmulfp(v25, v9);
    goto L82BB5E24;
L82BB6070:
    v13 = __vsubfp(v2, v13);
    v8 = __vsubfp(v26, v8);
    v9 = __vsubfp(v2, v26);
L82BB607C:
    v7 = v11;
    v11 = __vpermwi(v11, 0x63);
    v5 = v10;
    v10 = __vpermwi(v10, 0x63);
    v11 = __vmulfp(v13, v11);
    v13 = __vpermwi(v13, 0x63);
    v4 = __vmulfp(v8, v10);
    v10 = __vmsum3fp(v9, v9);
    v8 = __vpermwi(v8, 0x63);
    v13 = __vnmsubfp(v13, v7, v11);
    v8 = __vnmsubfp(v8, v5, v4);
    v7 = __vcmpgefp(v10, v6);
    v11 = __vpermwi(v13, 0x63);
    v13 = __vrsqrtefp(v10);
    v8 = __vpermwi(v8, 0x63);
    v6 = v11;
    v11 = __vpermwi(v11, 0x63);
    v5 = __vpermwi(v8, 0x63);
    v7 = __vnor(v7, v7);
    v11 = __vmulfp(v8, v11);
    v11 = __vnmsubfp(v5, v6, v11);
    v8 = __vpermwi(v11, 0x63);
    v11 = __vmsum3fp(v8, v8);
    v6 = v11;
    v11 = __vrsqrtefp(v11);
    v5 = __vmulfp(v11, v11);
    v4 = __vmulfp(v11, v12);
    v12 = __vmulfp(v13, v12);
    v6 = __vnmsubfp(v6, v5, v0);
    v11 = __vmaddfp(v4, v6, v11);
    v11 = __vmulfp(v8, v11);
    v8 = __vmulfp(v13, v13);
    v0 = __vnmsubfp(v10, v8, v0);
    v0 = __vmaddfp(v12, v0, v13);
    v0 = __vmulfp(v9, v0);
    v0 = __vsel(v0, v11, v7);
L82BB610C:
    lpCandidate->mV = v0;
    return true;
}

// ARTIST 0x82BB6118
void AddRimToEdgeCandidate(const Vector3& arRimCentre, const Vector3& arRimAxis,
                           const VecFloat& arRimRadius, const Vector3& arEdgePoint,
                           const Vector3& arEdgeDirection,
                           f32 afEdgeOffset, f32 afEdgeHalfLength,
                           Vector3* lapCandidateDirs, u32* lpuNumCandidateDirs)
{

    const f32 lfOffsetPlusHalf  = afEdgeOffset + afEdgeHalfLength;
    const f32 lfOffsetMinusHalf = afEdgeOffset - afEdgeHalfLength;

    const Vector3 lvEdgePointA = Add(Mult(arEdgeDirection, lfOffsetPlusHalf), arEdgePoint);
    const Vector3 lvEdgePointB = Add(Mult(arEdgeDirection, lfOffsetMinusHalf), arEdgePoint);

    const Vector3 lvCandidateDir =
        RimToEdge(arRimCentre, arRimAxis, arRimRadius, lvEdgePointA, lvEdgePointB);

    lapCandidateDirs[*lpuNumCandidateDirs] = lvCandidateDir;
    ++(*lpuNumCandidateDirs);
}

// ARTIST 0x82BB61C0
void AddRimToRimCandidates(const GPInstance* lpGP1, const GPInstance* lpGP2,
                           Vector3* lapCandidateDirs, u32* lpuNumCandidateDirs)
{

    const Vector3 lvCrossDir = Cross(lpGP1->mEdgeDirections[0], lpGP2->mEdgeDirections[0]);

    if (MagnitudeSquared(lvCrossDir) > rw::math::fpu::MIN_FLOAT)
    {
        const Vector3 lvSepDir = Normalize(lvCrossDir);
        const Vector3 lvAxis1 = lpGP1->mEdgeDirections[0];
        const Vector3 lvAxis2 = lpGP2->mEdgeDirections[0];

        const VecFloat lvRadius1 = lpGP1->mDimensions.GetY();
        const VecFloat lvRadius2 = lpGP2->mDimensions.GetY();

        const Vector3 lvAxisOffset1 = lvAxis1 * lpGP1->mDimensions.GetX();
        const Vector3 lvAxisOffset2 = lvAxis2 * lpGP2->mDimensions.GetX();

        if (RimToRim(lpGP1->mPos + lvAxisOffset1, lvAxis1, lvRadius1,
                     lpGP2->mPos + lvAxisOffset2, lvAxis2, lvRadius2,
                     lvSepDir, &lapCandidateDirs[*lpuNumCandidateDirs]))
        {
            ++(*lpuNumCandidateDirs);
        }

        if (RimToRim(lpGP1->mPos - lvAxisOffset1, -lvAxis1, lvRadius1,
                     lpGP2->mPos + lvAxisOffset2, lvAxis2, lvRadius2,
                     -lvSepDir, &lapCandidateDirs[*lpuNumCandidateDirs]))
        {
            ++(*lpuNumCandidateDirs);
        }

        if (RimToRim(lpGP1->mPos + lvAxisOffset1, lvAxis1, lvRadius1,
                     lpGP2->mPos - lvAxisOffset2, -lvAxis2, lvRadius2,
                     -lvSepDir, &lapCandidateDirs[*lpuNumCandidateDirs]))
        {
            ++(*lpuNumCandidateDirs);
        }

        if (RimToRim(lpGP1->mPos - lvAxisOffset1, -lvAxis1, lvRadius1,
                     lpGP2->mPos - lvAxisOffset2, -lvAxis2, lvRadius2,
                     lvSepDir, &lapCandidateDirs[*lpuNumCandidateDirs]))
        {
            ++(*lpuNumCandidateDirs);
        }
    }
}

// ARTIST 0x82BB4CA8
VecFloat FindBestSeparatingDirectionTriBox(Vector3& arBestSepDir,
                                      const GPInstance& arGP1, const GPInstance& arGP2)
{
    using namespace rw::math::vpu;

    const Vector3 lNormal = arGP1.FaceNormal(0);
    const Vector3 lFace2X = arGP2.FaceNormal(0);
    const Vector3 lFace2Y = arGP2.FaceNormal(1);
    const Vector3 lFace2Z = arGP2.FaceNormal(2);
    const Vector3 lEdge1X = arGP1.EdgeDirection(0);
    const Vector3 lEdge1Y = arGP1.EdgeDirection(1);
    const Vector3 lEdge1Z = arGP1.EdgeDirection(2);
    const Vector3 lEdge2X = arGP2.EdgeDirection(0);
    const Vector3 lEdge2Y = arGP2.EdgeDirection(1);
    const Vector3 lEdge2Z = arGP2.EdgeDirection(2);

    Vector3 laDirections[13];
    laDirections[0] = lNormal;
    laDirections[1] = lFace2Z;
    laDirections[2] = lFace2Y;
    laDirections[3] = lFace2X;
    laDirections[4] = NormalizeEstimate(Cross(lEdge1X, lEdge2X));
    laDirections[5] = NormalizeEstimate(Cross(lEdge1X, lEdge2Y));
    laDirections[6] = NormalizeEstimate(Cross(lEdge1X, lEdge2Z));
    laDirections[7] = NormalizeEstimate(Cross(lEdge1Y, lEdge2X));
    laDirections[8] = NormalizeEstimate(Cross(lEdge1Y, lEdge2Y));
    laDirections[9] = NormalizeEstimate(Cross(lEdge1Y, lEdge2Z));
    laDirections[10] = NormalizeEstimate(Cross(lEdge1Z, lEdge2X));
    laDirections[11] = NormalizeEstimate(Cross(lEdge1Z, lEdge2Y));
    laDirections[12] = NormalizeEstimate(Cross(lEdge1Z, lEdge2Z));

    // A triangle keeps its second and third vertex in the places of the other face normals.
    const Vector3 lVertex0 = arGP1.Pos();
    const Vector3 lVertex1 = arGP1.FaceNormal(1);
    const Vector3 lVertex2 = arGP1.FaceNormal(2);
    const Vector3 lCentre2 = arGP2.Pos();
    const Vector3 lExtent2X = lFace2X * arGP2.mDimensions.X();
    const Vector3 lExtent2Y = lFace2Y * arGP2.mDimensions.Y();
    const Vector3 lExtent2Z = lFace2Z * arGP2.mDimensions.Z();

    // The first direction seeds the search.
    const VecFloat lFirst0 = Dot(lVertex0, laDirections[0]);
    const VecFloat lFirstA = Dot(lVertex1, laDirections[0]);
    const VecFloat lFirstB = Dot(lVertex2, laDirections[0]);
    const VecFloat lFirstMin1 = Min(lFirst0, Min(lFirstA, lFirstB));
    const VecFloat lFirstMax1 = Max(lFirst0, Max(lFirstA, lFirstB));
    const VecFloat lFirstCentre2 = Dot(laDirections[0], lCentre2);
    const VecFloat lFirstRadius2 = Abs(Dot(lExtent2X, laDirections[0])) + Abs(Dot(lExtent2Y, laDirections[0])) + Abs(Dot(lExtent2Z, laDirections[0]));
    const VecFloat lFirstMin2 = lFirstCentre2 - lFirstRadius2;
    const VecFloat lFirstMax2 = lFirstCentre2 + lFirstRadius2;
    const VecFloat lFirst1 = lFirstMin1 - lFirstMax2;
    const VecFloat lFirst2 = lFirstMin2 - lFirstMax1;
    const MaskScalar lFirstReversed = CompGreaterThan(lFirst1, lFirst2);
    const VecFloat lOne = GetVecFloat_One();
    const Vector4 lOnes(lOne.mV);
    VecFloat lBestSeparation = Select(lFirstReversed, lFirst1, lFirst2);
    VecFloat lBestSign = Select(lFirstReversed, GetVecFloat_NegativeOne(), lOne);
    Vector3 lBestDirection = laDirections[0];

    for (u32 luFirst = 1; luFirst < 13; luFirst += 4)
    {
        const Vector4 lProjection0 = Vector4(Dot(lVertex0, laDirections[luFirst]), Dot(lVertex0, laDirections[luFirst + 1]), Dot(lVertex0, laDirections[luFirst + 2]), Dot(lVertex0, laDirections[luFirst + 3]));
        const Vector4 lProjection1 = Vector4(Dot(lVertex1, laDirections[luFirst]), Dot(lVertex1, laDirections[luFirst + 1]), Dot(lVertex1, laDirections[luFirst + 2]), Dot(lVertex1, laDirections[luFirst + 3]));
        const Vector4 lProjection2 = Vector4(Dot(lVertex2, laDirections[luFirst]), Dot(lVertex2, laDirections[luFirst + 1]), Dot(lVertex2, laDirections[luFirst + 2]), Dot(lVertex2, laDirections[luFirst + 3]));
        const Vector4 lMin1 = Min(lProjection0, Min(lProjection1, lProjection2));
        const Vector4 lMax1 = Max(lProjection0, Max(lProjection1, lProjection2));
        const Vector4 lCentre = Vector4(Dot(laDirections[luFirst], lCentre2), Dot(laDirections[luFirst + 1], lCentre2), Dot(laDirections[luFirst + 2], lCentre2), Dot(laDirections[luFirst + 3], lCentre2));
        const Vector4 lRadius2 = Abs(Vector4(Dot(lExtent2X, laDirections[luFirst]), Dot(lExtent2X, laDirections[luFirst + 1]), Dot(lExtent2X, laDirections[luFirst + 2]), Dot(lExtent2X, laDirections[luFirst + 3]))) + Abs(Vector4(Dot(lExtent2Y, laDirections[luFirst]), Dot(lExtent2Y, laDirections[luFirst + 1]), Dot(lExtent2Y, laDirections[luFirst + 2]), Dot(lExtent2Y, laDirections[luFirst + 3]))) + Abs(Vector4(Dot(lExtent2Z, laDirections[luFirst]), Dot(lExtent2Z, laDirections[luFirst + 1]), Dot(lExtent2Z, laDirections[luFirst + 2]), Dot(lExtent2Z, laDirections[luFirst + 3])));
        const Vector4 lMin2 = lCentre - lRadius2;
        const Vector4 lMax2 = lCentre + lRadius2;
        const Vector4 lSeparation1 = lMin1 - lMax2;
        const Vector4 lSeparation2 = lMin2 - lMax1;
        const Mask4 lReversed = CompGreaterThan(lSeparation1, lSeparation2);
        const Vector4 lSeparation = Select(lReversed, lSeparation1, lSeparation2);
        const Vector4 lSign = Select(lReversed, -lOnes, lOnes);

        MaskScalar lBetter;
        lBetter = CompGreaterThan(lSeparation.X(), lBestSeparation);
        lBestSeparation = Select(lBetter, lSeparation.X(), lBestSeparation);
        lBestDirection = Select(lBetter, laDirections[luFirst], lBestDirection);
        lBestSign = Select(lBetter, lSign.X(), lBestSign);
        lBetter = CompGreaterThan(lSeparation.Y(), lBestSeparation);
        lBestSeparation = Select(lBetter, lSeparation.Y(), lBestSeparation);
        lBestDirection = Select(lBetter, laDirections[luFirst + 1], lBestDirection);
        lBestSign = Select(lBetter, lSign.Y(), lBestSign);
        lBetter = CompGreaterThan(lSeparation.Z(), lBestSeparation);
        lBestSeparation = Select(lBetter, lSeparation.Z(), lBestSeparation);
        lBestDirection = Select(lBetter, laDirections[luFirst + 2], lBestDirection);
        lBestSign = Select(lBetter, lSign.Z(), lBestSign);
        lBetter = CompGreaterThan(lSeparation.W(), lBestSeparation);
        lBestSeparation = Select(lBetter, lSeparation.W(), lBestSeparation);
        lBestDirection = Select(lBetter, laDirections[luFirst + 3], lBestDirection);
        lBestSign = Select(lBetter, lSign.W(), lBestSign);
    }

    arBestSepDir = lBestDirection * lBestSign;
    return lBestSeparation;
}

}
}

namespace rw
{
namespace collision
{

namespace
{
    inline VecFloat SplatLane(const Vector3& row, u32 lane)
    {
        if (lane == 0) return VecFloat(__vspltw(row.mV, 0));
        if (lane == 1) return VecFloat(__vspltw(row.mV, 1));
        return VecFloat(__vspltw(row.mV, 2));
    }
    inline Vector3 NormalizeRefined(const Vector3& row, f32 square)
    { return Vector3(__vmulfp(row.mV, SATInvLength(Broadcast(square)))); }
    inline VecFloat SignedHalfExtent(const Vector3& dimensions, u32 lane, f32 dot)
    {
        const VecFloat half = SplatLane(dimensions, lane);
        const __vector4 all = __vspltisw(-1);
        return VecFloat(__vsel(half.mV, __vxor(half.mV, __vslw(all, all)),
            __vcmpgtfp(__vspltisw(0), Broadcast(dot))));
    }
}

// ARTIST 0x82BB75B0
VecFloat FindBestSepDirWithCylinder_Evaluate(
    Vector3& bestDirection, Vector3* candidates, u32 count,
    const GPCylinder& cylinder, const GPInstance& other)
{
    Interval cylinderIntervals[KU_CYLINDER_SAT_MAX_CANDIDATES];
    Interval otherIntervals[KU_CYLINDER_SAT_MAX_CANDIDATES];
    cylinder.GetIntervals(candidates, count, cylinderIntervals);
    (other.*(other.mMethods.mGetIntervals))(candidates, count, otherIntervals);
    __vector4 bestDistance = __vspltisw(0);
    const Vector3* best = 0;
    bool bestFlip = false;
    for (u32 i = 0; i != count; ++i)
    {
        __vector4 distance = __vsubfp(otherIntervals[i].min.mV, cylinderIntervals[i].max.mV);
        const __vector4 reverse = __vsubfp(cylinderIntervals[i].min.mV, otherIntervals[i].max.mV);
        unsigned int cr;
        __vcmpgtfpR(reverse, distance, &cr);
        const bool flip = (cr & 0x80) != 0;
        if (flip) distance = reverse;
        __vcmpgtfpR(distance, bestDistance, &cr);
        if (!best || (cr & 0x80) != 0)
        { best = &candidates[i]; bestDistance = distance; bestFlip = flip; }
    }
    bestDirection = bestFlip ? (-*best) : *best;
    return VecFloat(bestDistance);
}

static const f32 KF_AXIS_EDGE_PARALLEL_EPSILON = 1.1754944e-38f;

// ARTIST 0x82BB50E8
static void AddAxisToEdgeCandidate(const Vector3& arAxisPoint, const Vector3& arAxisDirection,
                                   const Vector3& arEdgePoint, const Vector3& arEdgeDirection,
                                   f32 afEdgeOffset, f32 afEdgeHalfLength,
                                   Vector3* lapCandidateDirs, u32* lpuNumCandidateDirs)
{

    Vector3& lrSlot = lapCandidateDirs[*lpuNumCandidateDirs];
    ++(*lpuNumCandidateDirs);

    const Vector3 lvCross      = Cross(arAxisDirection, arEdgeDirection);
    const f32  lfCrossLenSq = Dot(lvCross, lvCross);

    if (KF_AXIS_EDGE_PARALLEL_EPSILON > lfCrossLenSq)
    {

        const Vector3 lvGap       = Subtract(arAxisPoint, arEdgePoint);
        const Vector3 lvPerp      = Cross(Cross(arAxisDirection, lvGap), arAxisDirection);
        const f32  lfPerpLenSq = Dot(lvPerp, lvPerp);

        lrSlot = (KF_AXIS_EDGE_PARALLEL_EPSILON > lfPerpLenSq)
                     ? arAxisDirection
                     : NormalizeRefined(lvPerp, lfPerpLenSq);
        return;
    }

    const Vector3 lvPlaneNormal = Cross(arAxisDirection, lvCross);
    const f32  lfParameter   = __vmulfp(__vmsum3fp(lvPlaneNormal.mV, Subtract(arAxisPoint, arEdgePoint).mV),
                                ReciprocalRefined(__vmsum3fp(lvPlaneNormal.mV, arEdgeDirection.mV))).x;
    const f32  lfOffsetFromMid = lfParameter - afEdgeOffset;

    f32 lfClamped;
    if (lfOffsetFromMid > afEdgeHalfLength)
    {
        lfClamped = afEdgeOffset + afEdgeHalfLength;
    }
    else if (-afEdgeHalfLength > lfOffsetFromMid)
    {
        lfClamped = afEdgeOffset - afEdgeHalfLength;
    }
    else
    {

        lrSlot = NormalizeRefined(lvCross, lfCrossLenSq);
        return;
    }

    const Vector3 lvEndPoint = Add(Mult(arEdgeDirection, lfClamped), arEdgePoint);
    const Vector3 lvRadial   = Cross(arAxisDirection, Cross(lvEndPoint, arAxisDirection));
    lrSlot = NormalizeRefined(lvRadial, Dot(lvRadial, lvRadial));
}

static const f32 KF_CYLINDER_SAT_HALF = 0.5f;

// ARTIST 0x82BB64C0
u32 FindBestSepDirWithCylinder_FindCandidates(
    Vector3* lapCandidates, const GPCylinder& arGPCylinder, const GPInstance& arGPOther)
{
    const GPInstance& lrCylinder = arGPCylinder;
    const GPInstance& lrOther    = arGPOther;

    lapCandidates[0] = lrCylinder.mEdgeDirections[0];
    u32 luNumDirs    = 1u;

    for (u32 luI = 0u; luI < static_cast<u32>(lrOther.mNumFaceNormals); ++luI)
    {
        lapCandidates[1u + luI] = lrOther.mFaceNormals[luI];
        ++luNumDirs;
    }

    if (lrOther.mVolumeType == GPInstance::SPHERE)
    {
        const Vector3 lvAxis  = lrCylinder.mEdgeDirections[0];
        const Vector3 lvDelta = Subtract(lrOther.mPos, lrCylinder.mPos);

        Vector3 lvCross      = Cross(lvAxis, lvDelta);
        f32  lfCrossLenSq = Dot(lvCross, lvCross);

        if (KF_AXIS_EDGE_PARALLEL_EPSILON > lfCrossLenSq)
        {

            const __vector4 basisI = {1.0f, 0.0f, 0.0f, 0.0f};
            const __vector4 basisJ = {0.0f, 1.0f, 0.0f, 0.0f};
            const Vector3 lvSeed((lvAxis.mV.x > KF_CYLINDER_SAT_HALF) ? basisJ : basisI);
            lvCross      = Cross(lvAxis, lvSeed);
            lfCrossLenSq = Dot(lvCross, lvCross);
        }

        lapCandidates[luNumDirs] =
            Cross(lvAxis, NormalizeRefined(lvCross, lfCrossLenSq));
        ++luNumDirs;
    }

    if (lrOther.mVolumeType == GPInstance::CYLINDER)
    {
        const Vector3 lvOtherAxis   = lrOther.mEdgeDirections[0];
        const VecFloat lvOtherRadius = SplatLane(lrOther.mDimensions, 1u);
        const Vector3 lvOtherOffset = Mult(lvOtherAxis, lrOther.mDimensions.mV.x);

        AddRimToEdgeCandidate(Add(Mult(lvOtherAxis, lrOther.mDimensions.mV.x), lrOther.mPos), lvOtherAxis, lvOtherRadius,
                              lrCylinder.mPos, lrCylinder.mEdgeDirections[0],
                              0.0f, lrCylinder.mDimensions.mV.x,
                              lapCandidates, &luNumDirs);

        AddRimToEdgeCandidate(Subtract(lrOther.mPos, lvOtherOffset), lvOtherAxis, lvOtherRadius,
                              lrCylinder.mPos, lrCylinder.mEdgeDirections[0],
                              0.0f, lrCylinder.mDimensions.mV.x,
                              lapCandidates, &luNumDirs);

        AddRimToRimCandidates(&lrCylinder, &lrOther, lapCandidates, &luNumDirs);
    }

    const Vector3 lvCylAxis    = lrCylinder.mEdgeDirections[0];
    const VecFloat lvRimRadius  = SplatLane(lrCylinder.mDimensions, 1u);
    const Vector3 lvAxisOffset = Mult(lvCylAxis, lrCylinder.mDimensions.mV.x);
    const Vector3 lvRimPlus    = Add(Mult(lvCylAxis, lrCylinder.mDimensions.mV.x), lrCylinder.mPos);
    const Vector3 lvRimMinus   = Subtract(lrCylinder.mPos, lvAxisOffset);

    if (lrOther.mNumEdgeDirections == 1)
    {
        const Vector3 lvOtherAxis = lrOther.mEdgeDirections[0];
        const f32  lfOtherHalf = lrOther.mDimensions.mV.x;

        AddRimToEdgeCandidate(lvRimPlus, lvCylAxis, lvRimRadius,
                              lrOther.mPos, lvOtherAxis, 0.0f, lfOtherHalf,
                              lapCandidates, &luNumDirs);

        AddRimToEdgeCandidate(lvRimMinus, (-lvCylAxis), lvRimRadius,
                              lrOther.mPos, lvOtherAxis, 0.0f, lfOtherHalf,
                              lapCandidates, &luNumDirs);

        AddAxisToEdgeCandidate(lrCylinder.mPos, lvCylAxis,
                               lrOther.mPos, lvOtherAxis, 0.0f, lfOtherHalf,
                               lapCandidates, &luNumDirs);
        return luNumDirs;
    }

    if (lrOther.mVolumeType == GPInstance::BOX)
    {
        const Vector3& lrAxis0 = lrOther.mEdgeDirections[0];
        const Vector3& lrAxis1 = lrOther.mEdgeDirections[1];
        const Vector3& lrAxis2 = lrOther.mEdgeDirections[2];
        const Vector3& lrDims  = lrOther.mDimensions;

        for (u32 luEnd = 0u; luEnd < 2u; ++luEnd)
        {
            const Vector3 lvRimCentre = (luEnd == 0u) ? lvRimPlus : lvRimMinus;
            const Vector3 lvDelta     = Subtract(lvRimCentre, lrOther.mPos);

            const VecFloat lvSH0 = SignedHalfExtent(lrDims, 0u, Dot(lvDelta, lrAxis0));
            const VecFloat lvSH1 = SignedHalfExtent(lrDims, 1u, Dot(lvDelta, lrAxis1));
            const VecFloat lvSH2 = SignedHalfExtent(lrDims, 2u, Dot(lvDelta, lrAxis2));

            Vector3 lvVertex = Add(Mult(lrAxis0, lvSH0.mV.x), Mult(lrAxis1, lvSH1.mV.x));
            lvVertex = Add(Mult(lrAxis2, lvSH2.mV.x), lvVertex);
            lvVertex = Add(lvVertex, lrOther.mPos);

            AddRimToEdgeCandidate(lvRimCentre, lvCylAxis, lvRimRadius,
                                  lvVertex, lrAxis0, -lvSH0.mV.x, lrDims.mV.x,
                                  lapCandidates, &luNumDirs);
            AddRimToEdgeCandidate(lvRimCentre, lvCylAxis, lvRimRadius,
                                  lvVertex, lrAxis1, -lvSH1.mV.x, lrDims.mV.y,
                                  lapCandidates, &luNumDirs);
            AddRimToEdgeCandidate(lvRimCentre, lvCylAxis, lvRimRadius,
                                  lvVertex, lrAxis2, -lvSH2.mV.x, lrDims.mV.z,
                                  lapCandidates, &luNumDirs);
        }

        const VecFloat lvSA0 = SignedHalfExtent(lrDims, 0u, Dot(lvCylAxis, lrAxis0));
        const VecFloat lvSA1 = SignedHalfExtent(lrDims, 1u, Dot(lvCylAxis, lrAxis1));
        const VecFloat lvSA2 = SignedHalfExtent(lrDims, 2u, Dot(lvCylAxis, lrAxis2));

        Vector3 lvCorner = Add(Mult(lrAxis0, -lvSA0.mV.x), Mult(lrAxis1, lvSA1.mV.x));
        lvCorner = Add(Mult(lrAxis2, lvSA2.mV.x), lvCorner);
        lvCorner = Add(lvCorner, lrOther.mPos);

        AddAxisToEdgeCandidate(lrCylinder.mPos, lvCylAxis, lvCorner, lrAxis1,
                               -lvSA1.mV.x, lrDims.mV.y, lapCandidates, &luNumDirs);
        AddAxisToEdgeCandidate(lrCylinder.mPos, lvCylAxis, lvCorner, lrAxis2,
                               -lvSA2.mV.x, lrDims.mV.z, lapCandidates, &luNumDirs);

        lvCorner = Subtract(Mult(lrAxis0, lvSA0.mV.x), Mult(lrAxis1, lvSA1.mV.x));
        lvCorner = Add(Mult(lrAxis2, lvSA2.mV.x), lvCorner);
        lvCorner = Add(lvCorner, lrOther.mPos);

        AddAxisToEdgeCandidate(lrCylinder.mPos, lvCylAxis, lvCorner, lrAxis2,
                               -lvSA2.mV.x, lrDims.mV.z, lapCandidates, &luNumDirs);
        AddAxisToEdgeCandidate(lrCylinder.mPos, lvCylAxis, lvCorner, lrAxis0,
                               -lvSA0.mV.x, lrDims.mV.x, lapCandidates, &luNumDirs);

        lvCorner = Add(Mult(lrAxis0, lvSA0.mV.x), Mult(lrAxis1, lvSA1.mV.x));
        lvCorner = Subtract(lvCorner, Mult(lrAxis2, lvSA2.mV.x));
        lvCorner = Add(lvCorner, lrOther.mPos);

        AddAxisToEdgeCandidate(lrCylinder.mPos, lvCylAxis, lvCorner, lrAxis0,
                               -lvSA0.mV.x, lrDims.mV.x, lapCandidates, &luNumDirs);

        AddAxisToEdgeCandidate(lrCylinder.mPos, lvCylAxis, lvCorner, lrAxis1,
                               -lvSA1.mV.x, lrDims.mV.y, lapCandidates, &luNumDirs);
        return luNumDirs;
    }

    if (lrOther.mVolumeType == GPInstance::TRIANGLE)
    {

        const Vector3& lrVert0 = lrOther.mPos;
        const Vector3& lrVert1 = lrOther.mFaceNormals[1];
        const Vector3& lrVert2 = lrOther.mFaceNormals[2];

        lapCandidates[luNumDirs++] = RimToEdge(lvRimPlus, lvCylAxis, lvRimRadius, lrVert0, lrVert1);
        lapCandidates[luNumDirs++] = RimToEdge(lvRimPlus, lvCylAxis, lvRimRadius, lrVert1, lrVert2);
        lapCandidates[luNumDirs++] = RimToEdge(lvRimPlus, lvCylAxis, lvRimRadius, lrVert2, lrVert0);

        lapCandidates[luNumDirs++] = RimToEdge(lvRimMinus, lvCylAxis, lvRimRadius, lrVert0, lrVert1);
        lapCandidates[luNumDirs++] = RimToEdge(lvRimMinus, lvCylAxis, lvRimRadius, lrVert1, lrVert2);
        lapCandidates[luNumDirs++] = RimToEdge(lvRimMinus, lvCylAxis, lvRimRadius, lrVert2, lrVert0);

        const f32 lfHalfEdge0 = lrOther.mDimensions.mV.x * KF_CYLINDER_SAT_HALF;
        const f32 lfHalfEdge1 = lrOther.mDimensions.mV.y * KF_CYLINDER_SAT_HALF;
        const f32 lfHalfEdge2 = lrOther.mDimensions.mV.z * KF_CYLINDER_SAT_HALF;

        AddAxisToEdgeCandidate(lrCylinder.mPos, lvCylAxis, lrVert0,
                               lrOther.mEdgeDirections[0], lfHalfEdge0, lfHalfEdge0,
                               lapCandidates, &luNumDirs);
        AddAxisToEdgeCandidate(lrCylinder.mPos, lvCylAxis, lrVert1,
                               lrOther.mEdgeDirections[1], lfHalfEdge1, lfHalfEdge1,
                               lapCandidates, &luNumDirs);

        AddAxisToEdgeCandidate(lrCylinder.mPos, lvCylAxis, lrVert2,
                               lrOther.mEdgeDirections[2], lfHalfEdge2, lfHalfEdge2,
                               lapCandidates, &luNumDirs);
        return luNumDirs;
    }

    return luNumDirs;
}

}
}
