#pragma once

#include "BrnCommonTypes.h"   // Vector2 / Vector3 (= rw::math::vpu::Vector2/3)
#include "types.hpp"          // f32 / s32
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/vpu/vector2_operation.h"
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/fpu/scalar_operation.h"

#define CGS_ARTIST_BRNMATHUTILS_H_FILE "..\\..\\..\\GameSource\\Math/BrnMathUtils.h"

// The 2D helpers work on the X / Z ground plane (lanes 0 and 2).

// DWARF BrnMathUtils.h:218 / :239: branchless minimum and maximum. Inlined in BrnTraffic::Vehicle::UpdateEffects
// (ARTIST 0x82756FD4..0x82756FE8 / 0x82756FC0..0x82756FC8).
namespace BrnMath
{
    inline s32 IntMin(s32 liA, s32 liB)
    {
        const s32 liSign = liA - liB;
        const s32 liMask = liSign >> 31;
        return (liA & liMask) | (liB & ~liMask);
    }

    inline s32 IntMax(s32 liA, s32 liB)
    {
        const s32 liSign = liB - liA;
        const s32 liMask = liSign >> 31;
        return (liA & liMask) | (liB & ~liMask);
    }
}

namespace BrnMath
{
    // DWARF BrnMathUtils.cpp:48 (ARTIST 0x825405A0): a transform at lPosition facing lAt, with lUp as its Y axis.
    Matrix44Affine BuildTransform(Vector3 lPosition, Vector3 lAt, Vector3 lUp);

    // DWARF BrnMathUtils.cpp:83 (ARTIST 0x82540AB8): whether lPoint is inside the oriented box; lBoxDimensions are its
    // half extents.
    bool IsPointInsideBox(Vector3 lPoint, Matrix44Affine lBoxTransform, Vector3 lBoxDimensions);

    // DWARF BrnMathUtils.cpp:114: the distance from lPoint to the line through the other two points. Called by
    // BrnWorld::CheckVehicleForPowerPark 0x822B1FA0 (v1 = point, v2 = first point, v3 = second point).
    f32 GetPointToInfiniteLineDistance(Vector3 lPoint, Vector3 lPointOnLine1, Vector3 lPointOnLine2);

    // DWARF BrnMathUtils.h:115 / :122 (PS3 h:124): the length is within 0.01 (0x82002138) of one. ARTIST keeps the
    // Vector2 copy at 0x8276AC48 and the Vector3 copy at 0x822B1CF8. A NaN length reads as normal.
    inline bool IsNormal(Vector2 lVector)
    {
        return rw::math::vpu::IsSimilar(rw::math::vpu::Magnitude(lVector), 1.0f, 0.01f);
    }

    inline bool IsNormal(Vector3 lVector)
    {
        return rw::math::vpu::IsSimilar(rw::math::vpu::Magnitude(lVector), 1.0f, 0.01f);
    }

    // DWARF BrnMathUtils.h:138 (ARTIST 0x822CB8E8): the X / Z ground plane, h:140 the assert.
    inline Vector2 Flatten(Vector3 lVector)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lVector), "RwMath::IsValid( lVector )", CGS_ARTIST_BRNMATHUTILS_H_FILE, 140);
        return Vector2(lVector.X(), lVector.Z());
    }

    // DWARF BrnMathUtils.h:155 (ARTIST 0x822B1DD8): the length on the X / Z ground plane.
    inline f32 Magnitude2D(Vector3 lVector)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lVector), "RwMath::IsValid( lVector )", CGS_ARTIST_BRNMATHUTILS_H_FILE, 157);
        return rw::math::vpu::Sqrt(lVector.X() * lVector.X() + lVector.Z() * lVector.Z());
    }

    // DWARF BrnMathUtils.h:174 (ARTIST 0x8276AD30): the squared length on the X / Z ground plane.
    inline f32 MagnitudeSquared2D(Vector3 lVector)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lVector), "RwMath::IsValid( lVector )", CGS_ARTIST_BRNMATHUTILS_H_FILE, 176);
        return lVector.X() * lVector.X() + lVector.Z() * lVector.Z();
    }

    // DWARF BrnMathUtils.h:191 (ARTIST 0x82361600), locals h:193 / :194 / :196. The magnitude is scaled under
    // 10^figures, floored (the fsel pair at 0x82361680..0x823616A0, no half added) and scaled back with its sign.
    inline s32 RoundWithNumSignificantFigures(f32 lfRoundNo, f32 lfNoSignificantFigures)
    {
        f32 lfABSRoundNo = rw::math::fpu::Abs(lfRoundNo);
        f32 lfCutOffValue = rw::math::fpu::Pow(10.0f, lfNoSignificantFigures);
        f32 lfScaler = 1.0f;
        while (lfABSRoundNo >= lfCutOffValue)
        {
            lfABSRoundNo *= 0.1f;    // 0x82004014
            lfScaler *= 10.0f;       // 0x8202AC38
        }

        lfScaler *= rw::math::fpu::Floor(lfABSRoundNo);
        return static_cast<s32>(lfScaler * rw::math::fpu::Sgn(lfRoundNo));
    }
}
