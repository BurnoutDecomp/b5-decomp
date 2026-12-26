#ifndef BRN_TRAFFIC_MATHS_UTILS_H
#define BRN_TRAFFIC_MATHS_UTILS_H

// ============================================================================
// BrnTrafficMathsUtils.h -- OWNING HEADER.
//
// The traffic module's small geometry helpers: free functions in namespace BrnTraffic. DWARF names the two at
// lines :80 and :191; GetLineLineIntersectionParamXZ is ARTIST's (0x8291AC60), its asserts at lines 44..67.
// ============================================================================

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "rw/math/vpu/vector2_operation.h"   // Dot, Normalize, IsValid (Vector2)
#include "rw/math/vpu/vector3_operation.h"   // Dot, operator-, operator*
#include "GameShared/GameClasses/Core/CgsAssert.h"
#define CGS_ARTIST_BRNTRAFFICMATHSUTILS_FILE "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/BrnTrafficMathsUtils.h"

#include <cmath>   // std::sqrt

namespace BrnTraffic
{
    // ARTIST 0x8291AC60: how far along line A (from its point, on the XZ plane) it meets line B; MAX_FLOAT for parallel lines.
    inline f32 GetLineLineIntersectionParamXZ(Vector3 lLineADir,
                                              Vector3 lLineAPos,
                                              Vector3 lLineBDir,
                                              Vector3 lLineBPos)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lLineADir), "RwMath::IsValid( lLineADir )", CGS_ARTIST_BRNTRAFFICMATHSUTILS_FILE, 44);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lLineBDir), "RwMath::IsValid( lLineBDir )", CGS_ARTIST_BRNTRAFFICMATHSUTILS_FILE, 45);

        Vector2 lLineADirXZ(lLineADir.GetX(), lLineADir.GetZ());
        Vector2 lLineBDirXZPerp(-lLineBDir.GetZ(), lLineBDir.GetX());
        const Vector2 lLineAPosXZ(lLineAPos.GetX(), lLineAPos.GetZ());
        const Vector2 lLineBPosXZ(lLineBPos.GetX(), lLineBPos.GetZ());

        if (rw::math::vpu::IsSimilar(rw::math::vpu::Dot(lLineADirXZ, lLineBDirXZPerp), 0.0f))
        {
            return rw::math::fpu::MAX_FLOAT;
        }

        lLineADirXZ = rw::math::vpu::Normalize(lLineADirXZ);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lLineADirXZ), "RwMath::IsValid( lLineADirXZ )", CGS_ARTIST_BRNTRAFFICMATHSUTILS_FILE, 61);
        lLineBDirXZPerp = rw::math::vpu::Normalize(lLineBDirXZPerp);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lLineBDirXZPerp), "RwMath::IsValid( lLineBDirXZPerp )", CGS_ARTIST_BRNTRAFFICMATHSUTILS_FILE, 63);

        const VecFloat lfIntersection = rw::math::vpu::Dot(lLineBPosXZ - lLineAPosXZ, lLineBDirXZPerp)
                                        / rw::math::vpu::Dot(lLineADirXZ, lLineBDirXZPerp);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lfIntersection), "RwMath::IsValid( lfIntersection )", CGS_ARTIST_BRNTRAFFICMATHSUTILS_FILE, 67);
        return lfIntersection.GetFloat();
    }

    // DWARF BrnTrafficMathsUtils.h:80; out-of-line body @0x82714768 (called by
    // UpdateParam_CheckIfNeedToSlow @0x82738948 and by 0x82717110). PARAMETER ORDER is the
    // asm's v1..v6, which corrects this header's earlier guess.
    //
    // A cone from lConeOrigin along lConeDirection, half-angle acos(lfCosAngle), cut off at
    // lfLength, with the vertical axis scaled by lfRecipYScale before the test (the
    // "squish"). Inline here because the console declares it in this header and folds it at
    // most call sites; keeping it header-inline avoids a new unmounted TU.
    inline bool IsPointWithinSquishedCone(Vector3 lConeOrigin,
                                          Vector3 lConeDirection,
                                          VecFloat lfCosAngle,
                                          VecFloat lfLength,
                                          VecFloat lfRecipYScale,
                                          Vector3 lPoint)
    {
        // 0x82714768 vsubfp / vspltw(1) / vmulfp / vrlimi(mask 4 == lane y).
        Vector3 lDiff = lPoint - lConeOrigin;
        lDiff.SetY(lDiff.GetY().GetFloat() * lfRecipYScale.GetFloat());

        // 0x827147AC..0x827147D8 -- behind the apex, or past the cone's length.
        const f32 lfAlong = rw::math::vpu::Dot(lConeDirection, lDiff);
        if (0.0f > lfAlong)
        {
            return false;
        }
        if (lfAlong > lfLength.GetFloat())
        {
            return false;
        }

        // 0x827147DC..0x82714838 -- vrsqrtefp + two Newton steps, then dot with the axis.
        const f32 lfLenSq = rw::math::vpu::Dot(lDiff, lDiff);
        const Vector3 lUnit = lDiff * (1.0f / std::sqrt(lfLenSq));
        const f32     lfCos = rw::math::vpu::Dot(lUnit, lConeDirection);

        return !(lfCosAngle.GetFloat() > lfCos);
    }

    // DWARF BrnTrafficMathsUtils.h:191. DECLARED-ONLY, same reason.
    void Convert3DVectorTo2D(Vector3 lVector, Vector2& lrOut2D);
}

#endif // BRN_TRAFFIC_MATHS_UTILS_H
