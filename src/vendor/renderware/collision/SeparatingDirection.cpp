// Native ARTIST separating-axis family. Geometry values use the genuine
// Vector3/VecFloat ABI. VMX expressions retain their emitted rounding order;
// raw-estimate normalizations intentionally remain raw estimates.
// The tests against a cylinder are in SeparatingDirectionCylinder.cpp.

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

    const Vector3 lEdge1X = arGP1.EdgeDirection(0);
    const Vector3 lEdge1Y = arGP1.EdgeDirection(1);
    const Vector3 lEdge1Z = arGP1.EdgeDirection(2);
    const Vector3 lEdge2X = arGP2.EdgeDirection(0);
    const Vector3 lEdge2Y = arGP2.EdgeDirection(1);
    const Vector3 lEdge2Z = arGP2.EdgeDirection(2);
    Vector3 laDirections[16];
    laDirections[0] = arGP1.FaceNormal(2);
    laDirections[1] = arGP1.FaceNormal(1);
    laDirections[2] = arGP1.FaceNormal(0);
    laDirections[3] = arGP2.FaceNormal(2);
    laDirections[4] = arGP2.FaceNormal(1);
    laDirections[5] = arGP2.FaceNormal(0);
    const Vector3 lCross00 = Cross(lEdge1X, lEdge2X);
    const Vector3 lCross01 = Cross(lEdge1X, lEdge2Y);
    const Vector3 lCross02 = Cross(lEdge1X, lEdge2Z);
    const Vector3 lCross10 = Cross(lEdge1Y, lEdge2X);
    const Vector3 lCross11 = Cross(lEdge1Y, lEdge2Y);
    const Vector3 lCross12 = Cross(lEdge1Y, lEdge2Z);
    const Vector3 lCross20 = Cross(lEdge1Z, lEdge2X);
    const Vector3 lCross21 = Cross(lEdge1Z, lEdge2Y);
    const Vector3 lCross22 = Cross(lEdge1Z, lEdge2Z);
    laDirections[6] = NormalizeEstimate(lCross00);
    laDirections[7] = NormalizeEstimate(lCross01);
    laDirections[8] = NormalizeEstimate(lCross02);
    laDirections[9] = NormalizeEstimate(lCross10);
    laDirections[10] = NormalizeEstimate(lCross11);
    laDirections[11] = NormalizeEstimate(lCross12);
    laDirections[12] = NormalizeEstimate(lCross20);
    laDirections[13] = NormalizeEstimate(lCross21);
    laDirections[14] = NormalizeEstimate(lCross22);
    laDirections[15] = laDirections[14];

    const Vector3 lDimensions1 = arGP1.mDimensions;
    const Vector3 lDimensions2 = arGP2.mDimensions;
    const Vector3 lCentre1 = arGP1.Pos();
    const Vector3 lCentre2 = arGP2.Pos();
    const Vector3 lExtent1X = arGP1.FaceNormal(0) * lDimensions1.GetX();
    const Vector3 lExtent1Y = arGP1.FaceNormal(1) * lDimensions1.GetY();
    const Vector3 lExtent1Z = arGP1.FaceNormal(2) * lDimensions1.GetZ();
    const Vector3 lExtent2X = arGP2.FaceNormal(0) * lDimensions2.GetX();
    const Vector3 lExtent2Y = arGP2.FaceNormal(1) * lDimensions2.GetY();
    const Vector3 lExtent2Z = arGP2.FaceNormal(2) * lDimensions2.GetZ();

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
        const Vector3& lDirection0 = laDirections[luFirst];
        const Vector3& lDirection1 = laDirections[luFirst + 1];
        const Vector3& lDirection2 = laDirections[luFirst + 2];
        const Vector3& lDirection3 = laDirections[luFirst + 3];
        const Vector4 lProjection1 = Vector4(Dot(lDirection0, lCentre1), Dot(lDirection1, lCentre1), Dot(lDirection2, lCentre1), Dot(lDirection3, lCentre1));
        const Vector4 lRadius1 = Abs(Vector4(Dot(lExtent1X, lDirection0), Dot(lExtent1X, lDirection1), Dot(lExtent1X, lDirection2), Dot(lExtent1X, lDirection3))) + Abs(Vector4(Dot(lExtent1Y, lDirection0), Dot(lExtent1Y, lDirection1), Dot(lExtent1Y, lDirection2), Dot(lExtent1Y, lDirection3))) + Abs(Vector4(Dot(lExtent1Z, lDirection0), Dot(lExtent1Z, lDirection1), Dot(lExtent1Z, lDirection2), Dot(lExtent1Z, lDirection3)));
        const Vector4 lProjection2 = Vector4(Dot(lDirection0, lCentre2), Dot(lDirection1, lCentre2), Dot(lDirection2, lCentre2), Dot(lDirection3, lCentre2));
        const Vector4 lRadius2 = Abs(Vector4(Dot(lExtent2X, lDirection0), Dot(lExtent2X, lDirection1), Dot(lExtent2X, lDirection2), Dot(lExtent2X, lDirection3))) + Abs(Vector4(Dot(lExtent2Y, lDirection0), Dot(lExtent2Y, lDirection1), Dot(lExtent2Y, lDirection2), Dot(lExtent2Y, lDirection3))) + Abs(Vector4(Dot(lExtent2Z, lDirection0), Dot(lExtent2Z, lDirection1), Dot(lExtent2Z, lDirection2), Dot(lExtent2Z, lDirection3)));
        const Vector4 lMin1 = lProjection1 - lRadius1;
        const Vector4 lMax1 = lProjection1 + lRadius1;
        const Vector4 lMin2 = lProjection2 - lRadius2;
        const Vector4 lMax2 = lProjection2 + lRadius2;
        const Vector4 lSeparation1 = lMin1 - lMax2;
        const Vector4 lSeparation2 = lMin2 - lMax1;
        const Mask4 lReversed = CompGreaterThan(lSeparation1, lSeparation2);
        const Vector4 lSeparation = Select(lReversed, lSeparation1, lSeparation2);
        const Vector4 lSign = Select(lReversed, -lOnes, lOnes);

        const VecFloat lSeparationX = lSeparation.X();
        const VecFloat lSeparationY = lSeparation.Y();
        const VecFloat lSeparationZ = lSeparation.Z();
        const VecFloat lSeparationW = lSeparation.W();
        const VecFloat lSignX = lSign.X();
        const MaskScalar lBetterX = CompGreaterThan(lSeparationX, lBestSeparation);
        lBestSeparation = Select(lBetterX, lSeparationX, lBestSeparation);
        lBestDirection = Select(lBetterX, laDirections[luFirst], lBestDirection);
        lBestSign = Select(lBetterX, lSignX, lBestSign);
        const VecFloat lSignY = lSign.Y();
        const MaskScalar lBetterY = CompGreaterThan(lSeparationY, lBestSeparation);
        lBestSeparation = Select(lBetterY, lSeparationY, lBestSeparation);
        lBestDirection = Select(lBetterY, laDirections[luFirst + 1], lBestDirection);
        lBestSign = Select(lBetterY, lSignY, lBestSign);
        const VecFloat lSignZ = lSign.Z();
        const MaskScalar lBetterZ = CompGreaterThan(lSeparationZ, lBestSeparation);
        lBestSeparation = Select(lBetterZ, lSeparationZ, lBestSeparation);
        lBestDirection = Select(lBetterZ, laDirections[luFirst + 2], lBestDirection);
        lBestSign = Select(lBetterZ, lSignZ, lBestSign);
        const VecFloat lSignW = lSign.W();
        const MaskScalar lBetterW = CompGreaterThan(lSeparationW, lBestSeparation);
        lBestSeparation = Select(lBetterW, lSeparationW, lBestSeparation);
        lBestDirection = Select(lBetterW, laDirections[luFirst + 3], lBestDirection);
        lBestSign = Select(lBetterW, lSignW, lBestSign);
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

// ARTIST 0x82BB4CA8
VecFloat FindBestSeparatingDirectionTriBox(Vector3& arBestSepDir,
                                      const GPInstance& arGP1, const GPInstance& arGP2)
{
    using namespace rw::math::vpu;

    const Vector3 lEdge1X = arGP1.EdgeDirection(0);
    const Vector3 lEdge1Y = arGP1.EdgeDirection(1);
    const Vector3 lEdge1Z = arGP1.EdgeDirection(2);
    const Vector3 lEdge2X = arGP2.EdgeDirection(0);
    const Vector3 lEdge2Y = arGP2.EdgeDirection(1);
    const Vector3 lEdge2Z = arGP2.EdgeDirection(2);
    Vector3 laDirections[13];
    laDirections[0] = arGP1.FaceNormal(0);
    laDirections[1] = arGP2.FaceNormal(2);
    laDirections[2] = arGP2.FaceNormal(1);
    laDirections[3] = arGP2.FaceNormal(0);
    const Vector3 lCross00 = Cross(lEdge1X, lEdge2X);
    const Vector3 lCross01 = Cross(lEdge1X, lEdge2Y);
    const Vector3 lCross02 = Cross(lEdge1X, lEdge2Z);
    const Vector3 lCross10 = Cross(lEdge1Y, lEdge2X);
    const Vector3 lCross11 = Cross(lEdge1Y, lEdge2Y);
    const Vector3 lCross12 = Cross(lEdge1Y, lEdge2Z);
    const Vector3 lCross20 = Cross(lEdge1Z, lEdge2X);
    const Vector3 lCross21 = Cross(lEdge1Z, lEdge2Y);
    const Vector3 lCross22 = Cross(lEdge1Z, lEdge2Z);
    laDirections[4] = NormalizeEstimate(lCross00);
    laDirections[5] = NormalizeEstimate(lCross01);
    laDirections[6] = NormalizeEstimate(lCross02);
    laDirections[7] = NormalizeEstimate(lCross10);
    laDirections[8] = NormalizeEstimate(lCross11);
    laDirections[9] = NormalizeEstimate(lCross12);
    laDirections[10] = NormalizeEstimate(lCross20);
    laDirections[11] = NormalizeEstimate(lCross21);
    laDirections[12] = NormalizeEstimate(lCross22);

    const Vector3 lDimensions2 = arGP2.mDimensions;
    const Vector3 lCentre2 = arGP2.Pos();
    // A triangle keeps its second and third vertex in the places of the other face normals.
    const Vector3 lVertex0 = arGP1.Pos();
    const Vector3 lVertex1 = arGP1.FaceNormal(1);
    const Vector3 lVertex2 = arGP1.FaceNormal(2);
    const Vector3 lExtent2X = arGP2.FaceNormal(0) * lDimensions2.GetX();
    const Vector3 lExtent2Y = arGP2.FaceNormal(1) * lDimensions2.GetY();
    const Vector3 lExtent2Z = arGP2.FaceNormal(2) * lDimensions2.GetZ();

    // The first direction seeds the search.
    const VecFloat lFirst0 = Dot(laDirections[0], lVertex0);
    const VecFloat lFirstA = Dot(laDirections[0], lVertex1);
    const VecFloat lFirstB = Dot(laDirections[0], lVertex2);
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
        const Vector3& lDirection0 = laDirections[luFirst];
        const Vector3& lDirection1 = laDirections[luFirst + 1];
        const Vector3& lDirection2 = laDirections[luFirst + 2];
        const Vector3& lDirection3 = laDirections[luFirst + 3];
        const Vector4 lProjection0 = Vector4(Dot(lVertex0, lDirection0), Dot(lVertex0, lDirection1), Dot(lVertex0, lDirection2), Dot(lVertex0, lDirection3));
        const Vector4 lProjection1 = Vector4(Dot(lVertex1, lDirection0), Dot(lVertex1, lDirection1), Dot(lVertex1, lDirection2), Dot(lVertex1, lDirection3));
        const Vector4 lProjection2 = Vector4(Dot(lVertex2, lDirection0), Dot(lVertex2, lDirection1), Dot(lVertex2, lDirection2), Dot(lVertex2, lDirection3));
        const Vector4 lMin1 = Min(lProjection0, Min(lProjection1, lProjection2));
        const Vector4 lMax1 = Max(lProjection0, Max(lProjection1, lProjection2));
        const Vector4 lCentre = Vector4(Dot(lDirection0, lCentre2), Dot(lDirection1, lCentre2), Dot(lDirection2, lCentre2), Dot(lDirection3, lCentre2));
        const Vector4 lRadius2 = Abs(Vector4(Dot(lExtent2X, lDirection0), Dot(lExtent2X, lDirection1), Dot(lExtent2X, lDirection2), Dot(lExtent2X, lDirection3))) + Abs(Vector4(Dot(lExtent2Y, lDirection0), Dot(lExtent2Y, lDirection1), Dot(lExtent2Y, lDirection2), Dot(lExtent2Y, lDirection3))) + Abs(Vector4(Dot(lExtent2Z, lDirection0), Dot(lExtent2Z, lDirection1), Dot(lExtent2Z, lDirection2), Dot(lExtent2Z, lDirection3)));
        const Vector4 lMin2 = lCentre - lRadius2;
        const Vector4 lMax2 = lCentre + lRadius2;
        const Vector4 lSeparation1 = lMin1 - lMax2;
        const Vector4 lSeparation2 = lMin2 - lMax1;
        const Mask4 lReversed = CompGreaterThan(lSeparation1, lSeparation2);
        const Vector4 lSeparation = Select(lReversed, lSeparation1, lSeparation2);
        const Vector4 lSign = Select(lReversed, -lOnes, lOnes);

        const MaskScalar lBetterX = CompGreaterThan(lSeparation.X(), lBestSeparation);
        lBestSeparation = Select(lBetterX, lSeparation.X(), lBestSeparation);
        lBestDirection = Select(lBetterX, laDirections[luFirst], lBestDirection);
        lBestSign = Select(lBetterX, lSign.X(), lBestSign);
        const MaskScalar lBetterY = CompGreaterThan(lSeparation.Y(), lBestSeparation);
        lBestSeparation = Select(lBetterY, lSeparation.Y(), lBestSeparation);
        lBestDirection = Select(lBetterY, laDirections[luFirst + 1], lBestDirection);
        lBestSign = Select(lBetterY, lSign.Y(), lBestSign);
        const MaskScalar lBetterZ = CompGreaterThan(lSeparation.Z(), lBestSeparation);
        lBestSeparation = Select(lBetterZ, lSeparation.Z(), lBestSeparation);
        lBestDirection = Select(lBetterZ, laDirections[luFirst + 2], lBestDirection);
        lBestSign = Select(lBetterZ, lSign.Z(), lBestSign);
        const MaskScalar lBetterW = CompGreaterThan(lSeparation.W(), lBestSeparation);
        lBestSeparation = Select(lBetterW, lSeparation.W(), lBestSeparation);
        lBestDirection = Select(lBetterW, laDirections[luFirst + 3], lBestDirection);
        lBestSign = Select(lBetterW, lSign.W(), lBestSign);
    }

    arBestSepDir = lBestDirection * lBestSign;
    return lBestSeparation;
}

}
}
