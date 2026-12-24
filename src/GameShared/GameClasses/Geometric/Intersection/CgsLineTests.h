#ifndef CGS_LINE_TESTS_H
#define CGS_LINE_TESTS_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector4 alias (rw::math::vpu::Vector4)
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"   // Sphere (TestLineSphere4)
#include "GameShared/GameClasses/Geometric/Primitives/CgsEllipsoid.h"   // TestInfiniteLineEllipsoid's argument; ARTIST: 0x82CD2D1C
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"   // ARTIST: 0x82CD2D20
#include "rw/math/vpu/vector3_operation.h"                               // GetVector3_Zero / GetVector3_One
#include "SDKs/EATech/include/rw/math/vpu/mask3_operation.h"           // CompLessEqual / CompGreaterEqual / And
#include "SDKs/EATech/include/cmn/rw/collision/trianglequery.h"   // ARTIST: 0x82CD2D24

// ============================================================================
// GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h
//
// CgsGeometric line/box intersection free functions. This X360 TU is
// d:\p4\b5_main\burnout\main\code\gameshared\gameclasses\geometric\intersection\
// CgsLineTests.cpp -- proven by the FireAssert file-path rodata inside
// TestLineStartEndAxisAlignedBox. Free functions in the CgsGeometric namespace
// (no class shape / no members).
// ============================================================================

namespace CgsGeometric
{
    // TestAxisAlignedBoxAxisAlignedBox @ 0x82812460 -- separating-axis
    // AABB/AABB overlap test (non-strict edges; touching counts as overlap).
    rw::math::vpu::MaskScalar TestAxisAlignedBoxAxisAlignedBox(const AxisAlignedBox& lrBoxA,
                                          const AxisAlignedBox& lrBoxB);

    // TestLineStartEndAxisAlignedBox @ 0x82812498 -- segment(start,end)-vs-AABB
    // intersection via the reciprocal-direction slab method (6 faces + either
    // endpoint inside). Asserts each direction reciprocal is non-zero. Inlined on
    // the console into PolygonSoupListSpatialMap::RunQuery(const Line&) and the
    // long arm of BaseCollisionGenerator::CollideLineAgainstPolySoupList.
    // DWARF CgsLineTests.cpp:567 `const MaskScalar (AxisAlignedBoxArg, Vector3, Vector3)`.
    const rw::math::vpu::MaskScalar TestLineStartEndAxisAlignedBox(const AxisAlignedBox& lBox,
                                                                   Vector3 lLineStart, Vector3 lLineEnd);

    // TestLineBoundingBoxAgainstAxisAlignedBox (DWARF CgsLineTests.cpp:688; locals lInf :688, lSup :689, lSourceParam1 :692,
    // lSourceParam2 :693, lParamMin / lParamMax :694, Mask3 lLE :701, lGE :702, lResult :705): the segment's bounding box against
    // one box, each axis on its own. ARTIST has no out-of-line copy: LooseOctree::TestLineAgainstNodeBoundingBox 0x828B0FC8
    // is its only X360 user and inlines it (the vsubfp / vmulfp128 / vmaxfp / vminfp / vcmpgtfp / vcmpgefp chain, 0x828B1020..
    // 0x828B1064), so the body is visible to that unit.
    // The middle vector (the segment's end) is not read.
    inline const rw::math::vpu::MaskScalar TestLineBoundingBoxAgainstAxisAlignedBox(const AxisAlignedBox& lBox, Vector3 lLineStart,
                                                                             Vector3 lLineEnd, Vector3 lLineReciprocal)
    {
        Vector3 lInf = lBox.GetMin();                                                // :688
        Vector3 lSup = lBox.GetMax();                                                // :689

        Vector3 lSourceParam1 = lLineReciprocal * (lSup - lLineStart);               // :692
        Vector3 lSourceParam2 = lLineReciprocal * (lInf - lLineStart);               // :693
        Vector3 lParamMin = Min(lSourceParam1, lSourceParam2);                       // :694
        Vector3 lParamMax = Max(lSourceParam1, lSourceParam2);

        rw::math::vpu::Mask3 lLE = CompLessEqual(rw::math::vpu::GetVector3_Zero(), lParamMax);     // :701
        rw::math::vpu::Mask3 lGE = CompGreaterEqual(rw::math::vpu::GetVector3_One(), lParamMin);   // :702

        rw::math::vpu::Mask3 lResult = And(lLE, lGE);                                // :705
        return And(And(lResult.GetX(), lResult.GetY()), lResult.GetZ());
    }

    // TestLineSphere (DWARF CgsLineTests.cpp:93, its locals :96-:122; emitted in the traffic unit's own compile unit): does the
    // segment lLineStart + t * lLineDirection, t in [0, lfLineLength], touch the sphere? ARTIST has no out-of-line copy: Traffic
    // DebugComponent::DrawPickedVehicle 0x8275551C..0x82755588 inlines it.
    inline const rw::math::vpu::MaskScalar TestLineSphere(const Sphere& lSphere, Vector3 lLineStart,
                                                          Vector3 lLineDirection, VecFloat lfLineLength)
    {
        const Vector3 lP0ToSphere = lSphere.GetPosition() - lLineStart;
        const Vector3 lP1ToSphere = lSphere.GetPosition() - (lLineStart + lLineDirection * lfLineLength);

        const VecFloat lfLineParam = rw::math::vpu::Dot(lLineDirection, lP0ToSphere);

        const rw::math::vpu::MaskScalar lParamGT0 = rw::math::vpu::CompGreaterEqual(lfLineParam, rw::math::vpu::GetVecFloat_Zero());
        const rw::math::vpu::MaskScalar lParamLT1 = rw::math::vpu::CompLessEqual(lfLineParam, lfLineLength);

        const Vector3 lParallel = lLineDirection * lfLineParam;
        const Vector3 lOrth = lP0ToSphere - lParallel;
        const VecFloat lfDistSq = rw::math::vpu::MagnitudeSquared(lOrth);

        const VecFloat lfRadSq = lSphere.GetRadius() * lSphere.GetRadius();

        const rw::math::vpu::MaskScalar lDistLT = rw::math::vpu::CompLessEqual(lfDistSq, lfRadSq);

        const rw::math::vpu::MaskScalar lLineInSphere = rw::math::vpu::And(rw::math::vpu::And(lParamGT0, lParamLT1), lDistLT);

        const rw::math::vpu::MaskScalar lP0InSphere = rw::math::vpu::CompLessEqual(rw::math::vpu::MagnitudeSquared(lP0ToSphere), lfRadSq);
        const rw::math::vpu::MaskScalar lP1InSphere = rw::math::vpu::CompLessEqual(rw::math::vpu::MagnitudeSquared(lP1ToSphere), lfRadSq);

        return rw::math::vpu::Or(rw::math::vpu::Or(lLineInSphere, lP0InSphere), lP1InSphere);
    }

    // ---- the loose octree's four-lane line tests (2026-09-25, crash parity FX-FOLLOWUPS) ----------------
    // All three are INLINED on the X360 into LooseOctree::LineTestRecursive @0x828BCF50 (the ARTIST image
    // has no out-of-line copy). The PS3 keeps them out of line (DecFIGS CgsGeometric::TestLineSphere4
    // @0xCA6DDC, TestLineBoundingBoxAgainstAxisAlignedBox4 @0xCAE954), which fixes the names and the
    // argument lists; the DWARF places them at CgsLineTests.cpp:172 / :305 / :766. A DWARF `Mask4` is the
    // VMX compare result -- one 32-bit mask per lane, all ones where the lane passed -- carried by
    // the genuine Mask4 value type (CgsTriangle4.h).

    // TestLineSphere4 (CgsLineTests.cpp:172). Lane k: does the segment start + t * direction, t in
    // [0, length] (direction a unit vector, length lane k of lLineLength), touch sphere k?
    const rw::math::vpu::Mask4 TestLineSphere4(const Sphere& lrSphere0, const Sphere& lrSphere1,
                                  const Sphere& lrSphere2, const Sphere& lrSphere3,
                                  Vector3 lLineStart, Vector3 lLineDirection, VecFloat lLineLength);

    // TestLineSphere4 (CgsLineTests.cpp:305). The same four lanes, stored as four s32 masks into
    // lpiResults, which must be 16-byte aligned (:308).
    void TestLineSphere4(const Sphere& lrSphere0, const Sphere& lrSphere1,
                         const Sphere& lrSphere2, const Sphere& lrSphere3,
                         Vector3 lLineStart, Vector3 lLineDirection, VecFloat lLineLength,
                         s32* lpiResults);

    // TestLineBoundingBoxAgainstAxisAlignedBox4 (CgsLineTests.cpp:766). Lane k: on EVERY axis, does the
    // segment from lLineStart (per-axis reciprocal direction lLineReciprocal, t in [0, 1]) reach box k's
    // slab? The three axes are tested independently -- their t ranges need not overlap -- so this is the
    // segment's bounding box against box k. The middle vector is not read by the inlined body.
    const rw::math::vpu::Mask4 TestLineBoundingBoxAgainstAxisAlignedBox4(const AxisAlignedBox& lrBox0,
                                                            const AxisAlignedBox& lrBox1,
                                                            const AxisAlignedBox& lrBox2,
                                                            const AxisAlignedBox& lrBox3,
                                                            Vector3 lLineStart, Vector3 lLineEnd,
                                                            Vector3 lLineReciprocal);
}

#endif // CGS_LINE_TESTS_H
