#ifndef CGS_LINE_TESTS_H
#define CGS_LINE_TESTS_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed assert messages
#include "BrnCommonTypes.h"   // Vector4 alias (rw::math::vpu::Vector4)
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"   // Sphere (TestLineSphere4)
#include "GameShared/GameClasses/Geometric/Primitives/CgsEllipsoid.h"   // TestInfiniteLineEllipsoid's argument; ARTIST: 0x82CD2D1C
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"   // ARTIST: 0x82CD2D20
#include "rw/math/vpu/vector3_operation.h"                               // GetVector3_Zero / GetVector3_One
#include "SDKs/EATech/include/rw/math/vpu/mask3_operation.h"           // CompLessEqual / CompGreaterEqual / And
#include "SDKs/EATech/include/cmn/rw/collision/trianglequery.h"   // ARTIST: 0x82CD2D24
#include "SDKs/EATech/include/rw/math/vpu/matrix44.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/matrix44_operation_platform_inline.h"   // Transpose(Matrix44)
#include "SDKs/EATech/include/rw/math/vpu/mask4_operation.h"
#include "SDKs/EATech/include/rw/math/vpl/detail/xenon/vec_operation_inline.h"         // VecAnd / VecCompGreaterEqual

// ============================================================================
// GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h
//
// CgsGeometric line/box intersection free functions. This X360 TU is
// d:\p4\b5_main\burnout\main\code\gameshared\gameclasses\geometric\intersection\
// CgsLineTests.cpp -- proven by the FireAssert file-path rodata inside
// TestLineStartEndAxisAlignedBox. Free functions in the CgsGeometric namespace
// (no class shape / no members).
// ============================================================================

#define CGS_ARTIST_CGSLINETESTS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\geometric\\intersection\\CgsLineTests.cpp"

namespace CgsGeometric
{
    // TestAxisAlignedBoxAxisAlignedBox @ 0x82812460 -- separating-axis
    // AABB/AABB overlap test (non-strict edges; touching counts as overlap).
    // DWARF CgsAxisAlignedBoxTests.cpp:39 (locals :44..:58). The scene manager's debug tests expand it (0x828B3948..0x828B397C,
    // 0x828C069C..0x828C06D0), so the body is visible to every unit.
    inline const rw::math::vpu::MaskScalar TestAxisAlignedBoxAxisAlignedBox(const AxisAlignedBox& lBox0, const AxisAlignedBox& lBox1)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lLE = VecCompGreaterEqual(lBox1.mMax.mV, lBox0.mMin.mV);
        VectorIntrinsic lGE = VecCompGreaterEqual(lBox0.mMax.mV, lBox1.mMin.mV);

        VectorIntrinsic lBothX = VecAnd(lLE, lGE);
        VectorIntrinsic lBothY = __vpermwi(lBothX, 0x4B);
        VectorIntrinsic lBothZ = __vpermwi(lBothX, 0x87);

        VectorIntrinsic lIntersects = VecAnd(VecAnd(lBothX, lBothY), lBothZ);

        rw::math::vpu::MaskScalar lResult(__vspltw(lIntersects, 0));
        return lResult;
    }

    // TestLineStartEndAxisAlignedBox @ 0x82812498 (DWARF CgsLineTests.cpp:567): does the segment meet the box? Defined in CgsLineTests.cpp.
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

    // The loose octree's four-lane line tests. ARTIST has no copy of any of the three: LooseOctree::LineTestRecursive 0x828BCF50 expands each call,
    // so they are header inlines, forced where plain inline leaves the call.

    // TestLineSphere4 (DWARF CgsLineTests.cpp:172, locals :175..:249; ARTIST 0x828BD114..0x828BD238). Lane k: does the segment from
    // lLineStartIn along the unit vector lLineDirectionIn, lfLineLengthIn long, touch sphere k?
    __forceinline const rw::math::vpu::Mask4 TestLineSphere4(const Sphere& lSphere0, const Sphere& lSphere1, const Sphere& lSphere2, const Sphere& lSphere3,
                                                             Vector3 lLineStartIn, Vector3 lLineDirectionIn, VecFloat lfLineLengthIn)
    {
        rw::math::vpu::Matrix44 lAOSSpheres(rw::math::vpu::Vector4(lSphere0.mData.mV), rw::math::vpu::Vector4(lSphere1.mData.mV), rw::math::vpu::Vector4(lSphere2.mData.mV), rw::math::vpu::Vector4(lSphere3.mData.mV));
        rw::math::vpu::Matrix44 lSpheres = Transpose(lAOSSpheres);
        rw::math::vpu::Matrix44 lAOSLineStart(rw::math::vpu::Vector4(lLineStartIn.mV), rw::math::vpu::Vector4(lLineStartIn.mV), rw::math::vpu::Vector4(lLineStartIn.mV), rw::math::vpu::Vector4(lLineStartIn.mV));
        rw::math::vpu::Matrix44 lLineStart = Transpose(lAOSLineStart);
        rw::math::vpu::Matrix44 lAOSLineDir(rw::math::vpu::Vector4(lLineDirectionIn.mV), rw::math::vpu::Vector4(lLineDirectionIn.mV), rw::math::vpu::Vector4(lLineDirectionIn.mV), rw::math::vpu::Vector4(lLineDirectionIn.mV));
        rw::math::vpu::Matrix44 lLineDirection = Transpose(lAOSLineDir);
        rw::math::vpu::Vector4 lfLineLength(lfLineLengthIn, lfLineLengthIn, lfLineLengthIn, lfLineLengthIn);

        // From each end of the segment to the centres.
        rw::math::vpu::Matrix44 lP0ToSphere;
        lP0ToSphere.xAxis = lSpheres.xAxis - lLineStart.xAxis;
        lP0ToSphere.yAxis = lSpheres.yAxis - lLineStart.yAxis;
        lP0ToSphere.zAxis = lSpheres.zAxis - lLineStart.zAxis;

        rw::math::vpu::Matrix44 lP1ToSphere;
        lP1ToSphere.xAxis = lSpheres.xAxis - (lLineStart.xAxis + lfLineLength * lLineDirection.xAxis);
        lP1ToSphere.yAxis = lSpheres.yAxis - (lLineStart.yAxis + lfLineLength * lLineDirection.yAxis);
        lP1ToSphere.zAxis = lSpheres.zAxis - (lLineStart.zAxis + lfLineLength * lLineDirection.zAxis);

        // The nearest point of the line lies on the segment, within the radius.
        rw::math::vpu::Vector4 lfLineParam = lLineDirection.xAxis * lP0ToSphere.xAxis + lLineDirection.yAxis * lP0ToSphere.yAxis + lLineDirection.zAxis * lP0ToSphere.zAxis;

        rw::math::vpu::Mask4 lParamGT0 = CompGreaterEqual(lfLineParam, rw::math::vpu::GetVector4_Zero());
        rw::math::vpu::Mask4 lParamLT1 = CompLessEqual(lfLineParam, lfLineLength);

        rw::math::vpu::Matrix44 lParallel;
        lParallel.xAxis = lfLineParam * lLineDirection.xAxis;
        lParallel.yAxis = lfLineParam * lLineDirection.yAxis;
        lParallel.zAxis = lfLineParam * lLineDirection.zAxis;

        rw::math::vpu::Matrix44 lOrth;
        lOrth.xAxis = lP0ToSphere.xAxis - lParallel.xAxis;
        lOrth.yAxis = lP0ToSphere.yAxis - lParallel.yAxis;
        lOrth.zAxis = lP0ToSphere.zAxis - lParallel.zAxis;

        rw::math::vpu::Vector4 lfDistSq = lOrth.xAxis * lOrth.xAxis + lOrth.yAxis * lOrth.yAxis + lOrth.zAxis * lOrth.zAxis;
        rw::math::vpu::Vector4 lfRadSq = lSpheres.wAxis * lSpheres.wAxis;

        rw::math::vpu::Mask4 lDistLT = CompLessEqual(lfDistSq, lfRadSq);
        rw::math::vpu::Mask4 lLineInSphere = And(And(lParamGT0, lParamLT1), lDistLT);

        // Or one of the ends lies in the sphere.
        rw::math::vpu::Vector4 lfP0ToSphereLen = lP0ToSphere.xAxis * lP0ToSphere.xAxis + lP0ToSphere.yAxis * lP0ToSphere.yAxis + lP0ToSphere.zAxis * lP0ToSphere.zAxis;
        rw::math::vpu::Vector4 lfP1ToSphereLen = lP1ToSphere.xAxis * lP1ToSphere.xAxis + lP1ToSphere.yAxis * lP1ToSphere.yAxis + lP1ToSphere.zAxis * lP1ToSphere.zAxis;
        rw::math::vpu::Mask4 lP0InSphere = CompLessEqual(lfP0ToSphereLen, lfRadSq);
        rw::math::vpu::Mask4 lP1InSphere = CompLessEqual(lfP1ToSphereLen, lfRadSq);

        rw::math::vpu::Mask4 l4WayResult = Or(Or(lLineInSphere, lP0InSphere), lP1InSphere);
        return l4WayResult;
    }

    // TestLineSphere4 (DWARF CgsLineTests.cpp:305; ARTIST 0x828BD334..0x828BD4B8). The same test, its four masks stored into lpiResults.
    __forceinline void TestLineSphere4(const Sphere& lSphere0, const Sphere& lSphere1, const Sphere& lSphere2, const Sphere& lSphere3,
                                       Vector3 lLineStartIn, Vector3 lLineDirectionIn, VecFloat lfLineLengthIn, s32* lpiResults)
    {
        // reinterpret_cast: the address as a number, for its alignment.
        CGS_ASSERT_STREAM_AT((reinterpret_cast<s32>(lpiResults) % 16) == 0, "Results must be 16 byte aligned\n", CGS_ARTIST_CGSLINETESTS_FILE, 308);

        rw::math::vpu::Mask4 lResult = TestLineSphere4(lSphere0, lSphere1, lSphere2, lSphere3, lLineStartIn, lLineDirectionIn, lfLineLengthIn);
        __stvx(lResult.mV, lpiResults, 0);
    }

    // TestLineBoundingBoxAgainstAxisAlignedBox4 (DWARF CgsLineTests.cpp:766, locals :774..:820; ARTIST 0x828BD700..0x828BD9E8). Lane k: does the
    // segment's bounding box meet box k, each axis on its own? The segment's end is not read.
    __forceinline const rw::math::vpu::Mask4 TestLineBoundingBoxAgainstAxisAlignedBox4(const AxisAlignedBox& lBox0, const AxisAlignedBox& lBox1,
                                                                                       const AxisAlignedBox& lBox2, const AxisAlignedBox& lBox3,
                                                                                       Vector3 lLineStartIn, Vector3 lLineEndIn, Vector3 lLineReciprocalIn)
    {
        CGS_ASSERT_STREAM_AT(lLineReciprocalIn.X() != 0.0f, "Line reciprocal X is 0\n", CGS_ARTIST_CGSLINETESTS_FILE, 769);
        CGS_ASSERT_STREAM_AT(lLineReciprocalIn.Y() != 0.0f, "Line reciprocal Y is 0\n", CGS_ARTIST_CGSLINETESTS_FILE, 770);
        CGS_ASSERT_STREAM_AT(lLineReciprocalIn.Z() != 0.0f, "Line reciprocal Z is 0\n", CGS_ARTIST_CGSLINETESTS_FILE, 771);

        rw::math::vpu::Matrix44 lAOSLineStart(rw::math::vpu::Vector4(lLineStartIn.mV), rw::math::vpu::Vector4(lLineStartIn.mV), rw::math::vpu::Vector4(lLineStartIn.mV), rw::math::vpu::Vector4(lLineStartIn.mV));
        rw::math::vpu::Matrix44 lLineStart = Transpose(lAOSLineStart);
        rw::math::vpu::Matrix44 lAOSLineReciprocal(rw::math::vpu::Vector4(lLineReciprocalIn.mV), rw::math::vpu::Vector4(lLineReciprocalIn.mV), rw::math::vpu::Vector4(lLineReciprocalIn.mV), rw::math::vpu::Vector4(lLineReciprocalIn.mV));
        rw::math::vpu::Matrix44 lLineReciprocal = Transpose(lAOSLineReciprocal);

        rw::math::vpu::Matrix44 lAOSInf(rw::math::vpu::Vector4(lBox0.mMin.mV), rw::math::vpu::Vector4(lBox1.mMin.mV), rw::math::vpu::Vector4(lBox2.mMin.mV), rw::math::vpu::Vector4(lBox3.mMin.mV));
        rw::math::vpu::Matrix44 lAOSSup(rw::math::vpu::Vector4(lBox0.mMax.mV), rw::math::vpu::Vector4(lBox1.mMax.mV), rw::math::vpu::Vector4(lBox2.mMax.mV), rw::math::vpu::Vector4(lBox3.mMax.mV));
        rw::math::vpu::Matrix44 lSup = Transpose(lAOSSup);
        rw::math::vpu::Matrix44 lInf = Transpose(lAOSInf);

        rw::math::vpu::Vector4 lSourceParam1X = lLineReciprocal.xAxis * (lSup.xAxis - lLineStart.xAxis);
        rw::math::vpu::Vector4 lSourceParam2X = lLineReciprocal.xAxis * (lInf.xAxis - lLineStart.xAxis);
        rw::math::vpu::Vector4 lSourceParam1Y = lLineReciprocal.yAxis * (lSup.yAxis - lLineStart.yAxis);
        rw::math::vpu::Vector4 lSourceParam2Y = lLineReciprocal.yAxis * (lInf.yAxis - lLineStart.yAxis);
        rw::math::vpu::Vector4 lSourceParam1Z = lLineReciprocal.zAxis * (lSup.zAxis - lLineStart.zAxis);
        rw::math::vpu::Vector4 lSourceParam2Z = lLineReciprocal.zAxis * (lInf.zAxis - lLineStart.zAxis);

        rw::math::vpu::Vector4 lParamMinX = Min(lSourceParam1X, lSourceParam2X);
        rw::math::vpu::Vector4 lParamMaxX = Max(lSourceParam1X, lSourceParam2X);
        rw::math::vpu::Vector4 lParamMinY = Min(lSourceParam1Y, lSourceParam2Y);
        rw::math::vpu::Vector4 lParamMaxY = Max(lSourceParam1Y, lSourceParam2Y);
        rw::math::vpu::Vector4 lParamMinZ = Min(lSourceParam1Z, lSourceParam2Z);
        rw::math::vpu::Vector4 lParamMaxZ = Max(lSourceParam1Z, lSourceParam2Z);

        rw::math::vpu::Mask4 lXLE = CompLessEqual(rw::math::vpu::GetVector4_Zero(), lParamMaxX);
        rw::math::vpu::Mask4 lYLE = CompLessEqual(rw::math::vpu::GetVector4_Zero(), lParamMaxY);
        rw::math::vpu::Mask4 lZLE = CompLessEqual(rw::math::vpu::GetVector4_Zero(), lParamMaxZ);
        rw::math::vpu::Mask4 lXGE = CompGreaterEqual(rw::math::vpu::GetVector4_One(), lParamMinX);
        rw::math::vpu::Mask4 lYGE = CompGreaterEqual(rw::math::vpu::GetVector4_One(), lParamMinY);
        rw::math::vpu::Mask4 lZGE = CompGreaterEqual(rw::math::vpu::GetVector4_One(), lParamMinZ);

        rw::math::vpu::VectorIntrinsic lXTrue = rw::math::vpl::VecAnd(lXLE.mV, lXGE.mV);
        rw::math::vpu::VectorIntrinsic lYTrue = rw::math::vpl::VecAnd(lYLE.mV, lYGE.mV);
        rw::math::vpu::VectorIntrinsic lZTrue = rw::math::vpl::VecAnd(lZLE.mV, lZGE.mV);

        rw::math::vpu::Mask4 lResult(rw::math::vpl::VecAnd(rw::math::vpl::VecAnd(lXTrue, lYTrue), lZTrue));
        return lResult;
    }
}

#endif // CGS_LINE_TESTS_H
