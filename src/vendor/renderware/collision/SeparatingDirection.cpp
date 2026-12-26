// Native ARTIST separating-axis family. Geometry values use the genuine
// Vector3/VecFloat ABI. VMX expressions retain their emitted rounding order;
// raw-estimate normalizations intentionally remain raw estimates.
// The rim tests have their names and signatures from the PS3 build: AddLineToEdgeCandidate
// 0xDE8988, RimToRim 0xDE8E60, AddRimToRimCandidates 0xDE9BE4, ChooseBestCandidate 0xDEA02C,
// RimToEdge 0xDEA248 and FindBestSepDirWithCylinder 0xDEA5EC.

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

extern VecFloat ChooseBestCandidate(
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

    return ChooseBestCandidate(arBestSepDir, laCandidates,
                                               liCandidateResult, arGPCylinder, arGPOther);
}

// 0x8327EFB0 (.bss, filled by 0x82C73DA8 from 0x82180894 = FLT_MIN): the square of a length that counts as none; the rim tests read it at
// 0x82BB5424, 0x82BB5864 and 0x82BB5B88. The PS3 RimToEdge (0xDEA248) names it.
static const VecFloat VEC_MIN_FLOAT(rw::math::fpu::MIN_FLOAT);

// The two-step form. ARTIST copies the square for each step at 0x82BB6248 / 0x82BB6250, 0x82BB5960 / 0x82BB5964 and 0x82BB59C0 / 0x82BB59C4,
// which the SDK's Normalize does not: the square comes in as a parameter. Our name: no build has one, and ARTIST keeps no copy.
static __forceinline VecFloat ReciprocalLength(VecFloat::InParam aSquare)
{
    using rw::math::vpu::VectorIntrinsic;
    const VectorIntrinsic lOne = __vcfsx(__vspltisw(1), 0);
    const VectorIntrinsic lHalf = __vcfsx(__vspltisw(1), 1);
    VectorIntrinsic lEstimate = __vrsqrtefp(aSquare.mV);
    lEstimate = __vmaddfp(__vmulfp(lEstimate, lHalf), __vnmsubfp(aSquare.mV, __vmulfp(lEstimate, lEstimate), lOne), lEstimate);
    return VecFloat(__vmaddfp(__vmulfp(lEstimate, lHalf), __vnmsubfp(aSquare.mV, __vmulfp(lEstimate, lEstimate), lOne), lEstimate));
}

// The point of the rim nearest to a point: the point's offset in the plane of the rim, scaled to the radius. ARTIST expands it three times in
// RimToEdge (0x82BB5428..0x82BB5480, 0x82BB542C..0x82BB54DC, 0x82BB5580..0x82BB55D8) and keeps no copy, hence the forced inlining. The offset is
// multiplied by the reciprocal length twice unless its square is below VEC_MIN_FLOAT. No build at hand has the names of this helper and the next.
static __forceinline VecFloat ReciprocalLengthFast(VecFloat::InParam aSquare)
{
    using rw::math::vpu::VectorIntrinsic;
    const VectorIntrinsic lEstimate = __vrsqrtefp(aSquare.mV);
    const VectorIntrinsic lOne = __vcfsx(__vspltisw(1), 0);
    const VectorIntrinsic lHalf = __vcfsx(__vspltisw(1), 1);
    return VecFloat(__vmaddfp(__vmulfp(lEstimate, lHalf), __vnmsubfp(aSquare.mV, __vmulfp(lEstimate, lEstimate), lOne), lEstimate));
}

// Expanded at 0x82BB5428, 0x82BB542C and 0x82BB5580 (see above).
static __forceinline Vector3 NearestRimPoint(Vector3::InParam aRimCentre, Vector3::InParam aRimAxis, VecFloat::InParam aRimRadius, Vector3::InParam aOffset)
{
    using namespace rw::math::vpu;
    const Vector3 lOffset = aOffset - aRimAxis * Dot(aOffset, aRimAxis);
    const VecFloat lSquare = MagnitudeSquared(lOffset);
    const Vector3 lDirection = lOffset * ReciprocalLengthFast(lSquare);
    return aRimCentre + Select(CompLessThan(lSquare, VEC_MIN_FLOAT), lDirection, lDirection * ReciprocalLengthFast(lSquare)) * aRimRadius;
}

// ARTIST 0x82BB53F8. Still different: ARTIST does not copy the second distance in the loop (0x82BB5524).
Vector3 RimToEdge(Vector3 aRimCentre, Vector3 aRimAxis, VecFloat aRimRadius,
                  Vector3 aEdgeP1, Vector3 aEdgeP2)
{
    using namespace rw::math::vpu;

    const Vector3 lEdge = aEdgeP2 - aEdgeP1;
    Vector3 lEdgePoint1 = aEdgeP1;
    Vector3 lEdgePoint2 = aEdgeP2;
    Vector3 lRimPoint1 = NearestRimPoint(aRimCentre, aRimAxis, aRimRadius, aEdgeP1 - aRimCentre);
    Vector3 lRimPoint2 = NearestRimPoint(aRimCentre, aRimAxis, aRimRadius, aEdgeP2 - aRimCentre);
    VecFloat lDistance1 = Dot(lRimPoint1 - aEdgeP1, lEdge);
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
        const VecFloat lTime = (lDistance1 / (lDistance1 - lDistance2) + lHalf) / lTotal;
        const Vector3 lEdgePoint = lEdgePoint2 * lTime + lEdgePoint1 * (GetVecFloat_One() - lTime);
        const Vector3 lRimPoint = NearestRimPoint(aRimCentre, aRimAxis, aRimRadius, lEdgePoint - aRimCentre);
        const VecFloat lDistance = Dot(lRimPoint - lEdgePoint, lEdge);
        const MaskScalar lBelow = CompLessThan(lDistance, GetVecFloat_Zero());
        lEdgePoint2 = Select(lBelow, lEdgePoint, lEdgePoint2);
        lRimPoint2 = Select(lBelow, lRimPoint, lRimPoint2);
        lDistance2 = Select(lBelow, lDistance, lDistance2);
        lEdgePoint1 = Select(lBelow, lEdgePoint1, lEdgePoint);
        lRimPoint1 = Select(lBelow, lRimPoint1, lRimPoint);
        lDistance1 = Select(lBelow, lDistance1, lDistance);
        lWeight = lHalf;
    }

    if (lDistance1 > -lDistance2)
    {
        const Vector3 lDirection = lEdgePoint2 - lRimPoint2;
        const VecFloat lSquare = MagnitudeSquared(lDirection);
        const Vector3 lUnit = lDirection * ReciprocalLengthFast(lSquare);
        const Vector3 lTangent = Cross(lRimPoint2 - aRimCentre, aRimAxis);
        const Vector3 lNormal = NormalizeFast(Cross(lTangent, lEdge));
        return Select(CompLessThan(lSquare, VEC_MIN_FLOAT), lNormal, lUnit);
    }
    else
    {
        const Vector3 lDirection = lEdgePoint1 - lRimPoint1;
        const VecFloat lSquare = MagnitudeSquared(lDirection);
        const Vector3 lUnit = lDirection * ReciprocalLengthFast(lSquare);
        const Vector3 lTangent = Cross(lRimPoint1 - aRimCentre, aRimAxis);
        const Vector3 lNormal = NormalizeFast(Cross(lTangent, lEdge));
        return Select(CompLessThan(lSquare, VEC_MIN_FLOAT), lNormal, lUnit);
    }
}

// ARTIST 0x82BB56C8: the separating direction between two rims that face each other across aSepDir. Returns false when they do not touch rim to rim.
// No build at hand has the locals; their names are ours. Still different: registers, and four copies in the set-up of the two starting pairs (0x82BB5B70).
bool RimToRim(const Vector3& aRimCentre1, const Vector3& aRimAxis1, const VecFloat& aRimRadius1,
                const Vector3& aRimCentre2, const Vector3& aRimAxis2, const VecFloat& aRimRadius2,
                const Vector3& aSepDir, Vector3& arCandidate)
{
    using namespace rw::math::vpu;

    // Discs without a radius have no rim.
    const VecFloat lTolerance = Min(aRimRadius1, aRimRadius2) * 1.0e-7f;   // 0x820F5E68
    if (lTolerance < rw::math::fpu::MIN_FLOAT)   // 0x82180894
    {
        return false;
    }

    // The points where the separating plane meets the rims. One that lies over the other disc: no rim contact.
    const Vector3 lStart1 = aRimCentre1 - Cross(aSepDir, aRimAxis1) * aRimRadius1;
    Vector3 lLow2 = aRimCentre2 + Cross(aSepDir, aRimAxis2) * aRimRadius2;
    if (MagnitudeSquared(Cross(aRimAxis2, Cross(lStart1 - aRimCentre2, aRimAxis2))) < aRimRadius2 * aRimRadius2)
    {
        return false;
    }
    const Vector3 lLowOffset = lLow2 - aRimCentre1;
    if (MagnitudeSquared(Cross(aRimAxis1, Cross(lLowOffset, aRimAxis1))) < aRimRadius1 * aRimRadius1)
    {
        return false;
    }

    const Vector3 lCentres = aRimCentre1 - aRimCentre2;
    if (Abs(Dot(lCentres, aSepDir)) < lTolerance)
    {
        // The centres lie in the separating plane: the nearest points follow at once.
        const Vector3 lRimPoint1 = NearestRimPoint(aRimCentre1, aRimAxis1, aRimRadius1, lLowOffset);
        const Vector3 lRimPoint2 = NearestRimPoint(aRimCentre2, aRimAxis2, aRimRadius2, lRimPoint1 - aRimCentre2);
        const Vector3 lDirection = lRimPoint2 - lRimPoint1;
        arCandidate = lDirection;
        const VecFloat lSquare = MagnitudeSquared(lDirection);
        if (lSquare > rw::math::fpu::MIN_FLOAT)
        {
            arCandidate = lDirection * ReciprocalLength(lSquare);
        }
        else
        {
            const Vector3 lNormal = Cross(aRimAxis1 + aRimAxis2, aSepDir);
            arCandidate = lNormal * ReciprocalLength(MagnitudeSquared(lNormal));
        }
        return true;
    }

    // Overlapping circles: start at the height of the triangle between the centres and the crossing.
    const VecFloat lRadii = aRimRadius1 + aRimRadius2;
    const VecFloat lCentresSquare = MagnitudeSquared(lCentres);
    Vector3 lStart = aRimCentre1;
    if (lCentresSquare < lRadii * lRadii && lCentresSquare > rw::math::fpu::MIN_FLOAT)
    {
        const VecFloat lDistance = Sqrt(lCentresSquare);
        const VecFloat lHalfSum = (lDistance + lRadii) * 0.5f;
        const VecFloat lArea = Sqrt(lHalfSum * (lHalfSum - lDistance) * (lHalfSum - aRimRadius1) * (lHalfSum - aRimRadius2));
        lStart += (lStart1 - aRimCentre1) * (lArea * 2.0f / lDistance / aRimRadius1);
    }

    // Two pairs of points, one on either side of the zero of the distance along the second rim's tangent.
    Vector3 lLow1 = NearestRimPoint(aRimCentre1, aRimAxis1, aRimRadius1, lLowOffset);
    Vector3 lHigh2 = NearestRimPoint(aRimCentre2, aRimAxis2, aRimRadius2, lStart - aRimCentre2);
    Vector3 lHigh1 = NearestRimPoint(aRimCentre1, aRimAxis1, aRimRadius1, lHigh2 - aRimCentre1);
    VecFloat lLow = Dot(lLow2 - aRimCentre2, Cross(aRimAxis2, lLow1 - aRimCentre2));
    VecFloat lHigh = Dot(lHigh2 - aRimCentre2, Cross(aRimAxis2, lHigh1 - aRimCentre2));
    if (lLow * lHigh > 0.0f)
    {
        // Both on one side: take the opposite point of the second rim.
        lLow2 = aRimCentre2 + aRimCentre2 - lLow2;
        lLow1 = NearestRimPoint(aRimCentre1, aRimAxis1, aRimRadius1, lLow2 - aRimCentre1);
        lLow = Dot(lLow2 - aRimCentre2, Cross(aRimAxis2, lLow1 - aRimCentre2));
        if (lLow * lHigh > 0.0f)
        {
            return false;
        }
    }
    if (lLow > lHigh)
    {
        const Vector3 lPoint1 = lHigh1;
        const Vector3 lPoint2 = lHigh2;
        const VecFloat lValue = lHigh;
        lHigh1 = lLow1;
        lHigh2 = lLow2;
        lHigh = lLow;
        lLow1 = lPoint1;
        lLow2 = lPoint2;
        lLow = lValue;
    }

    // Up to ten steps between bisection and false position; the share of the bisection halves each time.
    VecFloat lWeight(1.0f);
    Vector3 lOffset1;
    Vector3 lOffset2;
    Vector3 lDirection;
    for (u32 luStep = 0; ; ++luStep)
    {
        if (lHigh > -lLow)
        {
            if (lLow > -lTolerance || luStep == 10)
            {
                lOffset2 = lLow2 - aRimCentre2;
                lOffset1 = lLow1 - aRimCentre1;
                lDirection = lLow2 - lLow1;
                break;
            }
        }
        else if (lHigh < lTolerance || luStep == 10)
        {
            lOffset2 = lHigh2 - aRimCentre2;
            lOffset1 = lHigh1 - aRimCentre1;
            lDirection = lHigh2 - lHigh1;
            break;
        }

        const VecFloat lTime = (lHigh / (lHigh - lLow) + lWeight * 0.5f) / (lWeight + 1.0f);
        const Vector3 lPoint = lHigh2 * VecFloat(1.0f - lTime) + lLow2 * lTime;
        const Vector3 lPoint2 = aRimCentre2 + Normalize(lPoint - aRimCentre2) * aRimRadius2;
        const Vector3 lPoint1 = NearestRimPoint(aRimCentre1, aRimAxis1, aRimRadius1, lPoint2 - aRimCentre1);
        const VecFloat lValue = Dot(lPoint2 - aRimCentre2, Cross(aRimAxis2, lPoint1 - aRimCentre2));
        if (lValue < 0.0f)
        {
            lLow2 = lPoint2;
            lLow1 = lPoint1;
            lLow = lValue;
        }
        else
        {
            lHigh2 = lPoint2;
            lHigh1 = lPoint1;
            lHigh = lValue;
        }
        lWeight *= 0.5f;
    }

    // The rims touch: the direction square to both.
    const Vector3 lTangent2 = Cross(lOffset2, aRimAxis2);
    const Vector3 lTangent1 = Cross(lOffset1, aRimAxis1);
    const VecFloat lSquare = MagnitudeSquared(lDirection);
    const Vector3 lUnit = lDirection * ReciprocalLengthFast(lSquare);
    arCandidate = Select(CompLessThan(lSquare, VEC_MIN_FLOAT), NormalizeFast(Cross(lTangent1, lTangent2)), lUnit);
    return true;
}

// ARTIST 0x82BB6118. An inline function that ARTIST emits: its callers keep nothing in volatile registers over the call (0x82BB675C, 0x82BB6B38),
// as they do over RimToEdge (0x82BB728C) and AddLineToEdgeCandidate (0x82BB7074).
inline void AddRimToEdgeCandidate(const Vector3& arRimCentre, const Vector3& arRimAxis,
                                  const VecFloat& arRimRadius, const Vector3& arEdgePoint,
                                  const Vector3& arEdgeDirection,
                                  f32 afEdgeOffset, f32 afEdgeHalfLength,
                                  Vector3* lapCandidateDirs, u32& aruNumCandidateDirs)
{
    const Vector3 lEdgeP1 = arEdgePoint + arEdgeDirection * (afEdgeOffset + afEdgeHalfLength);
    const Vector3 lEdgeP2 = arEdgePoint + arEdgeDirection * (afEdgeOffset - afEdgeHalfLength);
    lapCandidateDirs[aruNumCandidateDirs++] = RimToEdge(arRimCentre, arRimAxis, arRimRadius, lEdgeP1, lEdgeP2);
}

// ARTIST 0x82BB61C0
void AddRimToRimCandidates(const GPCylinder& arGP1, const GPCylinder& arGP2,
                           Vector3* lapCandidateDirs, u32& aruNumCandidateDirs)
{

    const Vector3 lvCrossDir = Cross(arGP1.mEdgeDirections[0], arGP2.mEdgeDirections[0]);

    const VecFloat lvSquare = MagnitudeSquared(lvCrossDir);
    if (lvSquare > rw::math::fpu::MIN_FLOAT)
    {
        const Vector3 lvSepDir = lvCrossDir * ReciprocalLength(lvSquare);
        const Vector3 lvAxis1 = arGP1.mEdgeDirections[0];
        const Vector3 lvAxis2 = arGP2.mEdgeDirections[0];
        const VecFloat lvRadius1 = arGP1.mDimensions.GetY();
        const VecFloat lvRadius2 = arGP2.mDimensions.GetY();
        const Vector3 lvAxisOffset1 = lvAxis1 * arGP1.mDimensions.GetX();
        const Vector3 lvAxisOffset2 = lvAxis2 * arGP2.mDimensions.GetX();

        if (RimToRim(arGP1.mPos + lvAxisOffset1, lvAxis1, lvRadius1,
                     arGP2.mPos + lvAxisOffset2, lvAxis2, lvRadius2,
                     lvSepDir, lapCandidateDirs[aruNumCandidateDirs]))
        {
            ++aruNumCandidateDirs;
        }

        if (RimToRim(arGP1.mPos - lvAxisOffset1, -lvAxis1, lvRadius1,
                     arGP2.mPos + lvAxisOffset2, lvAxis2, lvRadius2,
                     -lvSepDir, lapCandidateDirs[aruNumCandidateDirs]))
        {
            ++aruNumCandidateDirs;
        }

        if (RimToRim(arGP1.mPos + lvAxisOffset1, lvAxis1, lvRadius1,
                     arGP2.mPos - lvAxisOffset2, -lvAxis2, lvRadius2,
                     -lvSepDir, lapCandidateDirs[aruNumCandidateDirs]))
        {
            ++aruNumCandidateDirs;
        }

        if (RimToRim(arGP1.mPos - lvAxisOffset1, -lvAxis1, lvRadius1,
                     arGP2.mPos - lvAxisOffset2, -lvAxis2, lvRadius2,
                     lvSepDir, lapCandidateDirs[aruNumCandidateDirs]))
        {
            ++aruNumCandidateDirs;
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

// ===========================================================================
// rw::collision::ChooseBestCandidate, ARTIST 0x82BB75B0 (no name there; the PS3 build has the name and the signature at 0xDEA02C): the
// candidate along which the two volumes lie furthest apart, and that distance.
// ===========================================================================
VecFloat ChooseBestCandidate(Vector3& arBestSepDir, Vector3* lapCandidates, u32 auNumCandidates,
                             const GPCylinder& arGPCylinder, const GPInstance& arGPOther)
{
    Interval laCylinderIntervals[KU_CYLINDER_SAT_MAX_CANDIDATES];
    Interval laOtherIntervals[KU_CYLINDER_SAT_MAX_CANDIDATES];
    VecFloat lBestDistance(0.0f);
    const Vector3* lpBest = 0;
    RwBool lbBestFlip = 0;

    arGPCylinder.GetIntervals(lapCandidates, auNumCandidates, laCylinderIntervals);
    (arGPOther.*(arGPOther.mMethods.mGetIntervals))(lapCandidates, auNumCandidates, laOtherIntervals);
    for (u32 luCandidate = 0; luCandidate < auNumCandidates; ++luCandidate)
    {
        RwBool lbFlip = 0;
        VecFloat lDistance = laOtherIntervals[luCandidate].min - laCylinderIntervals[luCandidate].max;
        const VecFloat lReverse = laCylinderIntervals[luCandidate].min - laOtherIntervals[luCandidate].max;
        if (lReverse > lDistance)
        {
            lDistance = lReverse;
            lbFlip = 1;
        }
        if (!lpBest || lDistance > lBestDistance)
        {
            lpBest = &lapCandidates[luCandidate];
            lBestDistance = lDistance;
            lbBestFlip = lbFlip;
        }
    }
    if (lbBestFlip)
    {
        arBestSepDir = -*lpBest;
    }
    else
    {
        arBestSepDir = *lpBest;
    }
    return lBestDistance;
}

// ===========================================================================
// rw::collision::AddLineToEdgeCandidate, ARTIST 0x82BB50E8 (no name there; the PS3 build has the name and the signature at 0xDE8988): the
// direction between a line and an edge, or between the line and the end of the edge the nearest point lies beyond.
// ===========================================================================
void AddLineToEdgeCandidate(const Vector3& arLinePoint, const Vector3& arLineDirection,
                            const Vector3& arEdgePoint, const Vector3& arEdgeDirection,
                            f32 afEdgeOffset, f32 afEdgeHalfLength,
                            Vector3* lapCandidateDirs, u32& aruNumCandidateDirs)
{
    using namespace rw::math::vpu;

    Vector3& lrCandidate = lapCandidateDirs[aruNumCandidateDirs++];
    lrCandidate = Cross(arLineDirection, arEdgeDirection);
    const VecFloat lSquare = MagnitudeSquared(lrCandidate);
    if (lSquare < rw::math::fpu::MIN_FLOAT)
    {
        // Parallel: straight from the edge to the line.
        lrCandidate = Cross(Cross(arLineDirection, arLinePoint - arEdgePoint), arLineDirection);
        const VecFloat lOffsetSquare = MagnitudeSquared(lrCandidate);
        if (lOffsetSquare < rw::math::fpu::MIN_FLOAT)
        {
            lrCandidate = arLineDirection;
        }
        else
        {
            lrCandidate *= ReciprocalLength(lOffsetSquare);
        }
    }
    else
    {
        // The nearest point on the edge's line, measured from the middle of the edge.
        const Vector3 lNormal = Cross(arLineDirection, lrCandidate);
        const VecFloat lDistance = Dot(lNormal, arLinePoint - arEdgePoint) / Dot(lNormal, arEdgeDirection) - afEdgeOffset;
        if (lDistance > afEdgeHalfLength)
        {
            const Vector3 lEnd = arEdgePoint + arEdgeDirection * (afEdgeOffset + afEdgeHalfLength);
            lrCandidate = Cross(arLineDirection, Cross(lEnd, arLineDirection));
            lrCandidate *= ReciprocalLength(MagnitudeSquared(lrCandidate));
        }
        else if (lDistance < -afEdgeHalfLength)
        {
            const Vector3 lEnd = arEdgePoint + arEdgeDirection * (afEdgeOffset - afEdgeHalfLength);
            lrCandidate = Cross(arLineDirection, Cross(lEnd, arLineDirection));
            lrCandidate *= ReciprocalLength(MagnitudeSquared(lrCandidate));
        }
        else
        {
            lrCandidate *= ReciprocalLength(lSquare);
        }
    }
}

// ===========================================================================
// rw::collision::FindBestSepDirWithCylinder_FindCandidates, ARTIST 0x82BB64C0 (no name there, and the PS3 build has it inside
// FindBestSepDirWithCylinder 0xDEA5EC; the name is ours): the directions along which a cylinder and another volume may lie apart.
// Still different: the stack slots of the locals and temporaries, and the operand order of the last call (0x82BB74D0).
// ===========================================================================
u32 FindBestSepDirWithCylinder_FindCandidates(Vector3* lapCandidates, const GPCylinder& arGPCylinder, const GPInstance& arGPOther)
{
    using namespace rw::math::vpu;

    u32 luNumCandidates = 0;
    lapCandidates[luNumCandidates++] = arGPCylinder.EdgeDirection(0);
    for (s32 liNormal = 0; liNormal < arGPOther.mNumFaceNormals; ++liNormal)
    {
        lapCandidates[luNumCandidates++] = arGPOther.FaceNormal(liNormal);
    }

    if (arGPOther.mVolumeType == GPInstance::SPHERE)
    {
        // From the axis straight to the centre of the sphere, or any direction square to the axis when the centre lies on it.
        Vector3 lNormal = Cross(arGPCylinder.EdgeDirection(0), arGPOther.Pos() - arGPCylinder.Pos());
        VecFloat lSquare = MagnitudeSquared(lNormal);
        if (lSquare < rw::math::fpu::MIN_FLOAT)
        {
            const s32 liAxis = arGPCylinder.EdgeDirection(0).GetX() > 0.5f;
            const Vector3 laAxes[3] = {GetVector3_XAxis(), GetVector3_YAxis(), GetVector3_ZAxis()};   // 0x82181500, 0x82181510, 0x82181520
            lNormal = Cross(arGPCylinder.EdgeDirection(0), laAxes[liAxis]);
            lSquare = MagnitudeSquared(lNormal);
        }
        lapCandidates[luNumCandidates++] = Cross(arGPCylinder.EdgeDirection(0), lNormal * ReciprocalLength(lSquare));
    }

    if (arGPOther.mVolumeType == GPInstance::CYLINDER)
    {
        const Vector3 lOtherAxis = arGPOther.EdgeDirection(0);
        const VecFloat lOtherRadius = arGPOther.mDimensions.GetY();
        Vector3 lOtherCentre = arGPOther.Pos() + lOtherAxis * arGPOther.mDimensions.GetX();
        AddRimToEdgeCandidate(lOtherCentre, lOtherAxis, lOtherRadius,
                              arGPCylinder.Pos(), arGPCylinder.EdgeDirection(0), 0.0f, VecFloat(arGPCylinder.mDimensions.GetX()), lapCandidates, luNumCandidates);
        lOtherCentre = arGPOther.Pos() - lOtherAxis * arGPOther.mDimensions.GetX();
        AddRimToEdgeCandidate(lOtherCentre, lOtherAxis, lOtherRadius,
                              arGPCylinder.Pos(), arGPCylinder.EdgeDirection(0), 0.0f, VecFloat(arGPCylinder.mDimensions.GetX()), lapCandidates, luNumCandidates);
        AddRimToRimCandidates(arGPCylinder, static_cast<const GPCylinder&>(arGPOther), lapCandidates, luNumCandidates);
    }

    const Vector3 lAxis = arGPCylinder.EdgeDirection(0);
    const VecFloat lRadius = arGPCylinder.mDimensions.GetY();
    Vector3 lRimCentre = arGPCylinder.Pos() + lAxis * arGPCylinder.mDimensions.GetX();
    if (arGPOther.mNumEdgeDirections == 1)
    {
        const f32 lfHalfLength = VecFloat(arGPOther.mDimensions[0]);
        AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, arGPOther.Pos(), arGPOther.EdgeDirection(0), 0.0f, lfHalfLength,
                              lapCandidates, luNumCandidates);
        lRimCentre = arGPCylinder.Pos() - lAxis * arGPCylinder.mDimensions.GetX();
        AddRimToEdgeCandidate(lRimCentre, -lAxis, lRadius, arGPOther.Pos(), arGPOther.EdgeDirection(0), 0.0f, lfHalfLength,
                              lapCandidates, luNumCandidates);
        AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, arGPOther.Pos(), arGPOther.EdgeDirection(0), 0.0f, lfHalfLength,
                               lapCandidates, luNumCandidates);
    }
    else if (arGPOther.mVolumeType == GPInstance::BOX)
    {
        // Each rim against the three edges that meet in the corner nearest to it.
        {
            const Vector3 lOffset = lRimCentre - arGPOther.Pos();
            const VecFloat lHalf0 = Dot(lOffset, arGPOther.EdgeDirection(0)) < 0.0f ? -arGPOther.mDimensions[0] : arGPOther.mDimensions[0];
            const VecFloat lHalf1 = Dot(lOffset, arGPOther.EdgeDirection(1)) < 0.0f ? -arGPOther.mDimensions[1] : arGPOther.mDimensions[1];
            const VecFloat lHalf2 = Dot(lOffset, arGPOther.EdgeDirection(2)) < 0.0f ? -arGPOther.mDimensions[2] : arGPOther.mDimensions[2];
            const Vector3 lCorner = arGPOther.EdgeDirection(0) * lHalf0 + arGPOther.EdgeDirection(1) * lHalf1 + arGPOther.EdgeDirection(2) * lHalf2 + arGPOther.Pos();
            AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, lCorner, arGPOther.EdgeDirection(0), -lHalf0, arGPOther.mDimensions[0],
                                  lapCandidates, luNumCandidates);
            AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, lCorner, arGPOther.EdgeDirection(1), -lHalf1, arGPOther.mDimensions[1],
                                  lapCandidates, luNumCandidates);
            AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, lCorner, arGPOther.EdgeDirection(2), -lHalf2, arGPOther.mDimensions[2],
                                  lapCandidates, luNumCandidates);
        }
        lRimCentre = arGPCylinder.Pos() - lAxis * arGPCylinder.mDimensions.GetX();
        {
            const Vector3 lOffset = lRimCentre - arGPOther.Pos();
            const VecFloat lHalf0 = Dot(lOffset, arGPOther.EdgeDirection(0)) < 0.0f ? -arGPOther.mDimensions[0] : arGPOther.mDimensions[0];
            const VecFloat lHalf1 = Dot(lOffset, arGPOther.EdgeDirection(1)) < 0.0f ? -arGPOther.mDimensions[1] : arGPOther.mDimensions[1];
            const VecFloat lHalf2 = Dot(lOffset, arGPOther.EdgeDirection(2)) < 0.0f ? -arGPOther.mDimensions[2] : arGPOther.mDimensions[2];
            const Vector3 lCorner = arGPOther.EdgeDirection(0) * lHalf0 + arGPOther.EdgeDirection(1) * lHalf1 + arGPOther.EdgeDirection(2) * lHalf2 + arGPOther.Pos();
            AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, lCorner, arGPOther.EdgeDirection(0), -lHalf0, arGPOther.mDimensions[0],
                                  lapCandidates, luNumCandidates);
            AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, lCorner, arGPOther.EdgeDirection(1), -lHalf1, arGPOther.mDimensions[1],
                                  lapCandidates, luNumCandidates);
            AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, lCorner, arGPOther.EdgeDirection(2), -lHalf2, arGPOther.mDimensions[2],
                                  lapCandidates, luNumCandidates);
        }

        // The axis against the six edges it may pass on the outside.
        {
            const VecFloat lHalf0 = Dot(lAxis, arGPOther.EdgeDirection(0)) < 0.0f ? -arGPOther.mDimensions[0] : arGPOther.mDimensions[0];
            const VecFloat lHalf1 = Dot(lAxis, arGPOther.EdgeDirection(1)) < 0.0f ? -arGPOther.mDimensions[1] : arGPOther.mDimensions[1];
            const VecFloat lHalf2 = Dot(lAxis, arGPOther.EdgeDirection(2)) < 0.0f ? -arGPOther.mDimensions[2] : arGPOther.mDimensions[2];
            Vector3 lCorner = arGPOther.EdgeDirection(0) * -lHalf0 + arGPOther.EdgeDirection(1) * lHalf1 + arGPOther.EdgeDirection(2) * lHalf2 + arGPOther.Pos();
            AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, lCorner, arGPOther.EdgeDirection(1), -lHalf1, arGPOther.mDimensions[1],
                                   lapCandidates, luNumCandidates);
            AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, lCorner, arGPOther.EdgeDirection(2), -lHalf2, arGPOther.mDimensions[2],
                                   lapCandidates, luNumCandidates);
            lCorner = arGPOther.EdgeDirection(0) * lHalf0 - arGPOther.EdgeDirection(1) * lHalf1 + arGPOther.EdgeDirection(2) * lHalf2 + arGPOther.Pos();
            AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, lCorner, arGPOther.EdgeDirection(2), -lHalf2, arGPOther.mDimensions[2],
                                   lapCandidates, luNumCandidates);
            AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, lCorner, arGPOther.EdgeDirection(0), -lHalf0, arGPOther.mDimensions[0],
                                   lapCandidates, luNumCandidates);
            lCorner = arGPOther.EdgeDirection(0) * lHalf0 + arGPOther.EdgeDirection(1) * lHalf1 - arGPOther.EdgeDirection(2) * lHalf2 + arGPOther.Pos();
            AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, lCorner, arGPOther.EdgeDirection(0), -lHalf0, arGPOther.mDimensions[0],
                                   lapCandidates, luNumCandidates);
            AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, lCorner, arGPOther.EdgeDirection(1), -lHalf1, arGPOther.mDimensions[1],
                                   lapCandidates, luNumCandidates);
        }
    }
    else if (arGPOther.mVolumeType == GPInstance::TRIANGLE)
    {
        // A triangle keeps its second and third vertex in the places of the other face normals.
        lapCandidates[luNumCandidates++] = RimToEdge(lRimCentre, lAxis, lRadius, arGPOther.Pos(), arGPOther.FaceNormal(1));
        lapCandidates[luNumCandidates++] = RimToEdge(lRimCentre, lAxis, lRadius, arGPOther.FaceNormal(1), arGPOther.FaceNormal(2));
        lapCandidates[luNumCandidates++] = RimToEdge(lRimCentre, lAxis, lRadius, arGPOther.FaceNormal(2), arGPOther.Pos());
        lRimCentre = arGPCylinder.Pos() - lAxis * arGPCylinder.mDimensions.GetX();
        lapCandidates[luNumCandidates++] = RimToEdge(lRimCentre, lAxis, lRadius, arGPOther.Pos(), arGPOther.FaceNormal(1));
        lapCandidates[luNumCandidates++] = RimToEdge(lRimCentre, lAxis, lRadius, arGPOther.FaceNormal(1), arGPOther.FaceNormal(2));
        lapCandidates[luNumCandidates++] = RimToEdge(lRimCentre, lAxis, lRadius, arGPOther.FaceNormal(2), arGPOther.Pos());
        AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, arGPOther.Pos(), arGPOther.EdgeDirection(0), arGPOther.mDimensions[0] * 0.5f, arGPOther.mDimensions[0] * 0.5f,
                               lapCandidates, luNumCandidates);
        AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, arGPOther.FaceNormal(1), arGPOther.EdgeDirection(1), arGPOther.mDimensions[1] * 0.5f, arGPOther.mDimensions[1] * 0.5f,
                               lapCandidates, luNumCandidates);
        AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, arGPOther.FaceNormal(2), arGPOther.EdgeDirection(2), arGPOther.mDimensions[2] * 0.5f, arGPOther.mDimensions[2] * 0.5f,
                               lapCandidates, luNumCandidates);
    }
    return luNumCandidates;
}

}
}
