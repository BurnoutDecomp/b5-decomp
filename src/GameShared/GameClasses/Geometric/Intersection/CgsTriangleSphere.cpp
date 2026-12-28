// Sphere and swept sphere against one or four triangles. Locals, helpers and statement order are DWARF's
// (CgsTriangleSphere.cpp:335-2966); the four-lane forms work on component registers through rw::math::vpl.

#include "GameShared/GameClasses/Geometric/Intersection/CgsTriangleSphere.h"

#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"
#include "GameShared/GameClasses/Numeric/CgsInverseSquareRoot.h"         // CgsNumeric::NewtonRaphsonInvSqrt
#include "GameShared/GameClasses/Numeric/CgsPolynomial.h"
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"
#include "GameShared/GameClasses/Numeric/CgsSOAMath.h"
#include "GameShared/GameClasses/Numeric/CgsVPUConstantInitializers.h"   // CgsNumeric::CreateFloatVector
#include "GameShared/GameClasses/Geometric/Primitives/CgsSweptSphere.h"  // the swept kernel below
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle.h"     // CgsGeometric::Triangle (IntersectTriangleSweptSphere)
#include "GameShared/GameClasses/Core/CgsAssert.h"                       // CGS_ASSERT (IntersectTriangleSweptSphere)
#include "SDKs/EATech/include/rw/math/vpu/maskscalar_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_inline.h"
#include "rw/math/vpu/vector2_operation.h"
#include "rw/math/vpu/vector3_operation.h"                               // rw::math::vpu::IsValid(Vector3)
#define CGS_ARTIST_CGSTRIANGLESPHERE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\geometric\\Intersection/CgsTriangleSphere.cpp"
namespace CgsGeometric
{
    // unk_83039220 -- ZERO in the image; written at static-init by sub_82C6DCF0
    // (CgsNumeric::CreateFloatVector(0.001f), the rodata float 0x82013F90 -> stvx128; _cinit slot 0x82CD2D2C). The PS3
    // initializer builds the identical splat. DWARF CgsTriangleSphere.cpp:694 declares it
    // `extern VectorIntrinsic`; the X360 kernel is its single reader.
    rw::math::vpu::VectorIntrinsic KF_MIN_PLANE_DIST = CgsNumeric::CreateFloatVector(0.001f);

    // The original writes its component-register vector maths through macros: DWARF gives each expansion a block of its own whose locals
    // (lDP0, lDP1; lCrossX0..lCrossZ; lMagSq, lInvSqrt) all carry the line of the use. No build keeps their names, so these are ours.
#define CGS_SOA_DOT2(lOut, lA_X, lA_Y, lB_X, lB_Y) \
    { \
        VectorIntrinsic lDP0 = VecMult(lA_X, lB_X); \
        lOut = VecMultAdd(lA_Y, lB_Y, lDP0); \
    }
#define CGS_SOA_DOT3(lOut, lA_X, lA_Y, lA_Z, lB_X, lB_Y, lB_Z) \
    { \
        VectorIntrinsic lDP0 = VecMult(lA_X, lB_X); \
        VectorIntrinsic lDP1 = VecMultAdd(lA_Y, lB_Y, lDP0); \
        lOut = VecMultAdd(lA_Z, lB_Z, lDP1); \
    }
#define CGS_SOA_DOT3_X3(lOut0, lA0_X, lA0_Y, lA0_Z, lB0_X, lB0_Y, lB0_Z, lOut1, lA1_X, lA1_Y, lA1_Z, lB1_X, lB1_Y, lB1_Z, lOut2, lA2_X, lA2_Y, lA2_Z, lB2_X, lB2_Y, lB2_Z) \
    { \
        VectorIntrinsic lDP0_0 = VecMult(lA0_X, lB0_X); \
        VectorIntrinsic lDP0_1 = VecMult(lA1_X, lB1_X); \
        VectorIntrinsic lDP0_2 = VecMult(lA2_X, lB2_X); \
        VectorIntrinsic lDP1_0 = VecMultAdd(lA0_Y, lB0_Y, lDP0_0); \
        VectorIntrinsic lDP1_1 = VecMultAdd(lA1_Y, lB1_Y, lDP0_1); \
        VectorIntrinsic lDP1_2 = VecMultAdd(lA2_Y, lB2_Y, lDP0_2); \
        lOut0 = VecMultAdd(lA0_Z, lB0_Z, lDP1_0); \
        lOut1 = VecMultAdd(lA1_Z, lB1_Z, lDP1_1); \
        lOut2 = VecMultAdd(lA2_Z, lB2_Z, lDP1_2); \
    }
#define CGS_SOA_NORMALIZED_CROSS(lOut_X, lOut_Y, lOut_Z, lA_X, lA_Y, lA_Z, lB_X, lB_Y, lB_Z) \
    { \
        VectorIntrinsic lCrossX0 = VecMult(lA_Y, lB_Z); \
        VectorIntrinsic lCrossY0 = VecMult(lA_Z, lB_X); \
        VectorIntrinsic lCrossZ0 = VecMult(lA_X, lB_Y); \
        VectorIntrinsic lCrossX = VecNegMultSub(lA_Z, lB_Y, lCrossX0); \
        VectorIntrinsic lCrossY = VecNegMultSub(lA_X, lB_Z, lCrossY0); \
        VectorIntrinsic lCrossZ = VecNegMultSub(lA_Y, lB_X, lCrossZ0); \
        VectorIntrinsic lMagSq, lInvSqrt; \
        CGS_SOA_DOT3(lMagSq, lCrossX, lCrossY, lCrossZ, lCrossX, lCrossY, lCrossZ) \
        lInvSqrt = CgsNumeric::NewtonRaphsonInvSqrt(lMagSq); \
        lOut_X = VecMult(lCrossX, lInvSqrt); \
        lOut_Y = VecMult(lCrossY, lInvSqrt); \
        lOut_Z = VecMult(lCrossZ, lInvSqrt); \
    }
#define CGS_SOA_NORMALIZED_CROSS_X3(lOut0_X, lOut0_Y, lOut0_Z, lA0_X, lA0_Y, lA0_Z, lB0_X, lB0_Y, lB0_Z, lOut1_X, lOut1_Y, lOut1_Z, lA1_X, lA1_Y, lA1_Z, lB1_X, lB1_Y, lB1_Z, lOut2_X, lOut2_Y, lOut2_Z, lA2_X, lA2_Y, lA2_Z, lB2_X, lB2_Y, lB2_Z) \
    { \
        VectorIntrinsic lCrossX0_0 = VecMult(lA0_Y, lB0_Z); \
        VectorIntrinsic lCrossY0_0 = VecMult(lA0_Z, lB0_X); \
        VectorIntrinsic lCrossZ0_0 = VecMult(lA0_X, lB0_Y); \
        VectorIntrinsic lCrossX0_1 = VecMult(lA1_Y, lB1_Z); \
        VectorIntrinsic lCrossY0_1 = VecMult(lA1_Z, lB1_X); \
        VectorIntrinsic lCrossZ0_1 = VecMult(lA1_X, lB1_Y); \
        VectorIntrinsic lCrossX0_2 = VecMult(lA2_Y, lB2_Z); \
        VectorIntrinsic lCrossY0_2 = VecMult(lA2_Z, lB2_X); \
        VectorIntrinsic lCrossZ0_2 = VecMult(lA2_X, lB2_Y); \
        VectorIntrinsic lCrossX_0 = VecNegMultSub(lA0_Z, lB0_Y, lCrossX0_0); \
        VectorIntrinsic lCrossY_0 = VecNegMultSub(lA0_X, lB0_Z, lCrossY0_0); \
        VectorIntrinsic lCrossZ_0 = VecNegMultSub(lA0_Y, lB0_X, lCrossZ0_0); \
        VectorIntrinsic lCrossX_1 = VecNegMultSub(lA1_Z, lB1_Y, lCrossX0_1); \
        VectorIntrinsic lCrossY_1 = VecNegMultSub(lA1_X, lB1_Z, lCrossY0_1); \
        VectorIntrinsic lCrossZ_1 = VecNegMultSub(lA1_Y, lB1_X, lCrossZ0_1); \
        VectorIntrinsic lCrossX_2 = VecNegMultSub(lA2_Z, lB2_Y, lCrossX0_2); \
        VectorIntrinsic lCrossY_2 = VecNegMultSub(lA2_X, lB2_Z, lCrossY0_2); \
        VectorIntrinsic lCrossZ_2 = VecNegMultSub(lA2_Y, lB2_X, lCrossZ0_2); \
        VectorIntrinsic lMagSq_0, lMagSq_1, lMagSq_2, lInvSqrt_0, lInvSqrt_1, lInvSqrt_2; \
        CGS_SOA_DOT3_X3(lMagSq_0, lCrossX_0, lCrossY_0, lCrossZ_0, lCrossX_0, lCrossY_0, lCrossZ_0, lMagSq_1, lCrossX_1, lCrossY_1, lCrossZ_1, lCrossX_1, lCrossY_1, lCrossZ_1, lMagSq_2, lCrossX_2, lCrossY_2, lCrossZ_2, lCrossX_2, lCrossY_2, lCrossZ_2) \
        CgsNumeric::NewtonRaphsonInvSqrt3(lMagSq_0, lInvSqrt_0, lMagSq_1, lInvSqrt_1, lMagSq_2, lInvSqrt_2); \
        lOut0_X = VecMult(lCrossX_0, lInvSqrt_0); \
        lOut0_Y = VecMult(lCrossY_0, lInvSqrt_0); \
        lOut0_Z = VecMult(lCrossZ_0, lInvSqrt_0); \
        lOut1_X = VecMult(lCrossX_1, lInvSqrt_1); \
        lOut1_Y = VecMult(lCrossY_1, lInvSqrt_1); \
        lOut1_Z = VecMult(lCrossZ_1, lInvSqrt_1); \
        lOut2_X = VecMult(lCrossX_2, lInvSqrt_2); \
        lOut2_Y = VecMult(lCrossY_2, lInvSqrt_2); \
        lOut2_Z = VecMult(lCrossZ_2, lInvSqrt_2); \
    }
#define CGS_SOA_NORMALIZE3_LENGTH(lOut_X, lOut_Y, lOut_Z, lOutLength, lIn_X, lIn_Y, lIn_Z) \
    { \
        VectorIntrinsic lMagSq, lInvSqrt; \
        CGS_SOA_DOT3(lMagSq, lIn_X, lIn_Y, lIn_Z, lIn_X, lIn_Y, lIn_Z) \
        lInvSqrt = CgsNumeric::NewtonRaphsonInvSqrt(lMagSq); \
        lOut_X = VecMult(lIn_X, lInvSqrt); \
        lOut_Y = VecMult(lIn_Y, lInvSqrt); \
        lOut_Z = VecMult(lIn_Z, lInvSqrt); \
        lOutLength = VecMult(lMagSq, lInvSqrt); \
    }
#define CGS_SOA_NORMALIZE3_LENGTH_X3(lOut0_X, lOut0_Y, lOut0_Z, lOutLength0, lIn0_X, lIn0_Y, lIn0_Z, lOut1_X, lOut1_Y, lOut1_Z, lOutLength1, lIn1_X, lIn1_Y, lIn1_Z, lOut2_X, lOut2_Y, lOut2_Z, lOutLength2, lIn2_X, lIn2_Y, lIn2_Z) \
    { \
        VectorIntrinsic lMagSq_0, lMagSq_1, lMagSq_2, lInvSqrt_0, lInvSqrt_1, lInvSqrt_2; \
        CGS_SOA_DOT3_X3(lMagSq_0, lIn0_X, lIn0_Y, lIn0_Z, lIn0_X, lIn0_Y, lIn0_Z, lMagSq_1, lIn1_X, lIn1_Y, lIn1_Z, lIn1_X, lIn1_Y, lIn1_Z, lMagSq_2, lIn2_X, lIn2_Y, lIn2_Z, lIn2_X, lIn2_Y, lIn2_Z) \
        CgsNumeric::NewtonRaphsonInvSqrt3(lMagSq_0, lInvSqrt_0, lMagSq_1, lInvSqrt_1, lMagSq_2, lInvSqrt_2); \
        lOut0_X = VecMult(lIn0_X, lInvSqrt_0); \
        lOut0_Y = VecMult(lIn0_Y, lInvSqrt_0); \
        lOut0_Z = VecMult(lIn0_Z, lInvSqrt_0); \
        lOut1_X = VecMult(lIn1_X, lInvSqrt_1); \
        lOut1_Y = VecMult(lIn1_Y, lInvSqrt_1); \
        lOut1_Z = VecMult(lIn1_Z, lInvSqrt_1); \
        lOut2_X = VecMult(lIn2_X, lInvSqrt_2); \
        lOut2_Y = VecMult(lIn2_Y, lInvSqrt_2); \
        lOut2_Z = VecMult(lIn2_Z, lInvSqrt_2); \
        lOutLength0 = VecMult(lMagSq_0, lInvSqrt_0); \
        lOutLength1 = VecMult(lMagSq_1, lInvSqrt_1); \
        lOutLength2 = VecMult(lMagSq_2, lInvSqrt_2); \
    }
#define CGS_SOA_NORMALIZE2_LENGTH(lOut_X, lOut_Y, lOutLength, lIn_X, lIn_Y) \
    { \
        VectorIntrinsic lMagSq, lInvSqrt; \
        CGS_SOA_DOT2(lMagSq, lIn_X, lIn_Y, lIn_X, lIn_Y) \
        lInvSqrt = CgsNumeric::NewtonRaphsonInvSqrt(lMagSq); \
        lOut_X = VecMult(lIn_X, lInvSqrt); \
        lOut_Y = VecMult(lIn_Y, lInvSqrt); \
        lOutLength = VecMult(lMagSq, lInvSqrt); \
    }
#define CGS_SOA_NORMALIZE3(lOut_X, lOut_Y, lOut_Z, lIn_X, lIn_Y, lIn_Z) \
    { \
        VectorIntrinsic lMagSq, lInvSqrt; \
        CGS_SOA_DOT3(lMagSq, lIn_X, lIn_Y, lIn_Z, lIn_X, lIn_Y, lIn_Z) \
        lInvSqrt = CgsNumeric::NewtonRaphsonInvSqrt(lMagSq); \
        lOut_X = VecMult(lIn_X, lInvSqrt); \
        lOut_Y = VecMult(lIn_Y, lInvSqrt); \
        lOut_Z = VecMult(lIn_Z, lInvSqrt); \
    }
#define CGS_SOA_TRANSPOSE4(lOut0, lOut1, lOut2, lOut3, lIn_X, lIn_Y, lIn_Z, lIn_W) \
    { \
        VectorIntrinsic temp0 = VecMergeHigh_Word(lIn_X, lIn_Z); \
        VectorIntrinsic temp1 = VecMergeHigh_Word(lIn_Y, lIn_W); \
        VectorIntrinsic temp2 = VecMergeLow_Word(lIn_X, lIn_Z); \
        VectorIntrinsic temp3 = VecMergeLow_Word(lIn_Y, lIn_W); \
        lOut0 = VecMergeHigh_Word(temp0, temp1); \
        lOut1 = VecMergeLow_Word(temp0, temp1); \
        lOut2 = VecMergeHigh_Word(temp2, temp3); \
        lOut3 = VecMergeLow_Word(temp2, temp3); \
    }

    // DWARF CgsTriangleSphere.cpp:335.
    inline rw::math::vpu::VectorIntrinsic ProjectPointOntoPlaneReturnDist4(
        rw::math::vpu::VectorIntrinsicInParam lPointX, rw::math::vpu::VectorIntrinsicInParam lPointY, rw::math::vpu::VectorIntrinsicInParam lPointZ,
        rw::math::vpu::VectorIntrinsicInParam lPlaneNormalX, rw::math::vpu::VectorIntrinsicInParam lPlaneNormalY, rw::math::vpu::VectorIntrinsicInParam lPlaneNormalZ, rw::math::vpu::VectorIntrinsicInParam lPlaneOffset,
        rw::math::vpu::VectorIntrinsic& lOutProjectedPointX, rw::math::vpu::VectorIntrinsic& lOutProjectedPointY, rw::math::vpu::VectorIntrinsic& lOutProjectedPointZ)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lfParallelLength;
        CGS_SOA_DOT3(lfParallelLength, lPointX, lPointY, lPointZ, lPlaneNormalX, lPlaneNormalY, lPlaneNormalZ)

        VectorIntrinsic lParallelX = VecMult(lfParallelLength, lPlaneNormalX);
        VectorIntrinsic lParallelY = VecMult(lfParallelLength, lPlaneNormalY);
        VectorIntrinsic lParallelZ = VecMult(lfParallelLength, lPlaneNormalZ);
        VectorIntrinsic lOrthogonalX = VecSub(lPointX, lParallelX);
        VectorIntrinsic lOrthogonalY = VecSub(lPointY, lParallelY);
        VectorIntrinsic lOrthogonalZ = VecSub(lPointZ, lParallelZ);

        lOutProjectedPointX = VecMultAdd(lPlaneNormalX, lPlaneOffset, lOrthogonalX);
        lOutProjectedPointY = VecMultAdd(lPlaneNormalY, lPlaneOffset, lOrthogonalY);
        lOutProjectedPointZ = VecMultAdd(lPlaneNormalZ, lPlaneOffset, lOrthogonalZ);

        return VecSub(lfParallelLength, lPlaneOffset);
    }

    // DWARF CgsTriangleSphere.cpp:376: a point beyond the plane is moved back onto it.
    inline void ClipPointOntoPlaneInverse4(
        rw::math::vpu::VectorIntrinsicInParam lPointX, rw::math::vpu::VectorIntrinsicInParam lPointY, rw::math::vpu::VectorIntrinsicInParam lPointZ,
        rw::math::vpu::VectorIntrinsicInParam lPlaneNormalX, rw::math::vpu::VectorIntrinsicInParam lPlaneNormalY, rw::math::vpu::VectorIntrinsicInParam lPlaneNormalZ, rw::math::vpu::VectorIntrinsicInParam lPlaneOffset,
        rw::math::vpu::VectorIntrinsic& lOutClippedPointX, rw::math::vpu::VectorIntrinsic& lOutClippedPointY, rw::math::vpu::VectorIntrinsic& lOutClippedPointZ, rw::math::vpu::VectorIntrinsic& lOutClippedMask)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lParallelLength;
        CGS_SOA_DOT3(lParallelLength, lPointX, lPointY, lPointZ, lPlaneNormalX, lPlaneNormalY, lPlaneNormalZ)

        VectorIntrinsic lNeedsClamping = VecCompLessThan(lPlaneOffset, lParallelLength);
        VectorIntrinsic lClampedLength = VecSelect(lParallelLength, lPlaneOffset, lNeedsClamping);

        VectorIntrinsic lParallelX = VecMult(lParallelLength, lPlaneNormalX);
        VectorIntrinsic lParallelY = VecMult(lParallelLength, lPlaneNormalY);
        VectorIntrinsic lParallelZ = VecMult(lParallelLength, lPlaneNormalZ);
        VectorIntrinsic lOrthogonalX = VecSub(lPointX, lParallelX);
        VectorIntrinsic lOrthogonalY = VecSub(lPointY, lParallelY);
        VectorIntrinsic lOrthogonalZ = VecSub(lPointZ, lParallelZ);

        lOutClippedPointX = VecMultAdd(lPlaneNormalX, lClampedLength, lOrthogonalX);
        lOutClippedPointY = VecMultAdd(lPlaneNormalY, lClampedLength, lOrthogonalY);
        lOutClippedPointZ = VecMultAdd(lPlaneNormalZ, lClampedLength, lOrthogonalZ);
        lOutClippedMask = lNeedsClamping;
    }

    // DWARF CgsTriangleSphere.cpp:432: the nearest point of a line.
    inline void ClipPointOntoLine4(
        rw::math::vpu::VectorIntrinsicInParam lPointX, rw::math::vpu::VectorIntrinsicInParam lPointY, rw::math::vpu::VectorIntrinsicInParam lPointZ,
        rw::math::vpu::VectorIntrinsicInParam lLineStartX, rw::math::vpu::VectorIntrinsicInParam lLineStartY, rw::math::vpu::VectorIntrinsicInParam lLineStartZ,
        rw::math::vpu::VectorIntrinsicInParam lLineDirX, rw::math::vpu::VectorIntrinsicInParam lLineDirY, rw::math::vpu::VectorIntrinsicInParam lLineDirZ, rw::math::vpu::VectorIntrinsicInParam lLineLength,
        rw::math::vpu::VectorIntrinsic& lOutClippedPointX, rw::math::vpu::VectorIntrinsic& lOutClippedPointY, rw::math::vpu::VectorIntrinsic& lOutClippedPointZ)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lOffsetX = VecSub(lPointX, lLineStartX);
        VectorIntrinsic lOffsetY = VecSub(lPointY, lLineStartY);
        VectorIntrinsic lOffsetZ = VecSub(lPointZ, lLineStartZ);

        VectorIntrinsic lParam;
        CGS_SOA_DOT3(lParam, lOffsetX, lOffsetY, lOffsetZ, lLineDirX, lLineDirY, lLineDirZ)

        VectorIntrinsic lClampedLower = VecMax(lParam, VecGetZero());
        VectorIntrinsic lClampedParam = VecMin(lClampedLower, lLineLength);

        lOutClippedPointX = VecMultAdd(lLineDirX, lClampedParam, lLineStartX);
        lOutClippedPointY = VecMultAdd(lLineDirY, lClampedParam, lLineStartY);
        lOutClippedPointZ = VecMultAdd(lLineDirZ, lClampedParam, lLineStartZ);
    }

    // ARTIST 0x8283D2E0, DWARF CgsTriangleSphere.cpp:715.
    const Triangle4::Mask4 IntersectTriangle4Sphere_HackyBurnoutVersion(
        const Sphere&    lSphere,
        const Triangle4& lTriangles,
        VecFloat         lInPadding,
        Vector3& lContactNormal0, Vector3& lTriangleNormal0,
        Vector3Plus& lSphereContactPoint0, Vector3Plus& lTriangleContactPoint0,
        Vector3& lContactNormal1, Vector3& lTriangleNormal1,
        Vector3Plus& lSphereContactPoint1, Vector3Plus& lTriangleContactPoint1,
        Vector3& lContactNormal2, Vector3& lTriangleNormal2,
        Vector3Plus& lSphereContactPoint2, Vector3Plus& lTriangleContactPoint2,
        Vector3& lContactNormal3, Vector3& lTriangleNormal3,
        Vector3Plus& lSphereContactPoint3, Vector3Plus& lTriangleContactPoint3)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lVertex0X = lTriangles.mVertex0X.mV;
        VectorIntrinsic lVertex0Y = lTriangles.mVertex0Y.mV;
        VectorIntrinsic lVertex0Z = lTriangles.mVertex0Z.mV;
        VectorIntrinsic lVertex1X = lTriangles.mVertex1X.mV;
        VectorIntrinsic lVertex1Y = lTriangles.mVertex1Y.mV;
        VectorIntrinsic lVertex1Z = lTriangles.mVertex1Z.mV;
        VectorIntrinsic lVertex2X = lTriangles.mVertex2X.mV;
        VectorIntrinsic lVertex2Y = lTriangles.mVertex2Y.mV;
        VectorIntrinsic lVertex2Z = lTriangles.mVertex2Z.mV;
        VectorIntrinsic lSpherePositionX = VecSplat_Word<0>(lSphere.GetData().mV);
        VectorIntrinsic lSpherePositionY = VecSplat_Word<1>(lSphere.GetData().mV);
        VectorIntrinsic lSpherePositionZ = VecSplat_Word<2>(lSphere.GetData().mV);
        VectorIntrinsic lSphereRadius = VecSplat_Word<3>(lSphere.GetData().mV);
        VectorIntrinsic lPadding = lInPadding.mV;

        VectorIntrinsic lEdge01X = VecSub(lVertex1X, lVertex0X);
        VectorIntrinsic lEdge01Y = VecSub(lVertex1Y, lVertex0Y);
        VectorIntrinsic lEdge01Z = VecSub(lVertex1Z, lVertex0Z);
        VectorIntrinsic lEdge12X = VecSub(lVertex2X, lVertex1X);
        VectorIntrinsic lEdge12Y = VecSub(lVertex2Y, lVertex1Y);
        VectorIntrinsic lEdge12Z = VecSub(lVertex2Z, lVertex1Z);
        VectorIntrinsic lEdge20X = VecSub(lVertex0X, lVertex2X);
        VectorIntrinsic lEdge20Y = VecSub(lVertex0Y, lVertex2Y);
        VectorIntrinsic lEdge20Z = VecSub(lVertex0Z, lVertex2Z);

        VectorIntrinsic lEdge01DirX, lEdge12DirX, lEdge20DirX, lEdge01DirY, lEdge12DirY, lEdge20DirY, lEdge01DirZ, lEdge12DirZ, lEdge20DirZ;
        VectorIntrinsic lEdge01Length, lEdge12Length, lEdge20Length;
        CGS_SOA_NORMALIZE3_LENGTH_X3(lEdge01DirX, lEdge01DirY, lEdge01DirZ, lEdge01Length, lEdge01X, lEdge01Y, lEdge01Z,
                                     lEdge12DirX, lEdge12DirY, lEdge12DirZ, lEdge12Length, lEdge12X, lEdge12Y, lEdge12Z,
                                     lEdge20DirX, lEdge20DirY, lEdge20DirZ, lEdge20Length, lEdge20X, lEdge20Y, lEdge20Z)

        VectorIntrinsic lTriangleNormalX, lTriangleNormalY, lTriangleNormalZ;
        CGS_SOA_NORMALIZED_CROSS(lTriangleNormalX, lTriangleNormalY, lTriangleNormalZ, lEdge01X, lEdge01Y, lEdge01Z, lEdge12X, lEdge12Y, lEdge12Z)

        VectorIntrinsic lPlaneOffset;
        CGS_SOA_DOT3(lPlaneOffset, lTriangleNormalX, lTriangleNormalY, lTriangleNormalZ, lVertex0X, lVertex0Y, lVertex0Z)

        VectorIntrinsic lEdge01NormalX, lEdge01NormalY, lEdge01NormalZ;
        VectorIntrinsic lEdge12NormalX, lEdge12NormalY, lEdge12NormalZ;
        VectorIntrinsic lEdge20NormalX, lEdge20NormalY, lEdge20NormalZ;
        CGS_SOA_NORMALIZED_CROSS_X3(lEdge01NormalX, lEdge01NormalY, lEdge01NormalZ, lEdge01DirX, lEdge01DirY, lEdge01DirZ, lTriangleNormalX, lTriangleNormalY, lTriangleNormalZ,
                                    lEdge12NormalX, lEdge12NormalY, lEdge12NormalZ, lEdge12DirX, lEdge12DirY, lEdge12DirZ, lTriangleNormalX, lTriangleNormalY, lTriangleNormalZ,
                                    lEdge20NormalX, lEdge20NormalY, lEdge20NormalZ, lEdge20DirX, lEdge20DirY, lEdge20DirZ, lTriangleNormalX, lTriangleNormalY, lTriangleNormalZ)

        VectorIntrinsic lfEdge01PlaneOffset, lfEdge12PlaneOffset, lfEdge20PlaneOffset;
        CGS_SOA_DOT3_X3(lfEdge01PlaneOffset, lEdge01NormalX, lEdge01NormalY, lEdge01NormalZ, lVertex0X, lVertex0Y, lVertex0Z,
                        lfEdge12PlaneOffset, lEdge12NormalX, lEdge12NormalY, lEdge12NormalZ, lVertex1X, lVertex1Y, lVertex1Z,
                        lfEdge20PlaneOffset, lEdge20NormalX, lEdge20NormalY, lEdge20NormalZ, lVertex2X, lVertex2Y, lVertex2Z)

        VectorIntrinsic lPointOnPlaneX, lPointOnPlaneY, lPointOnPlaneZ;
        VectorIntrinsic lDistFromPlane = ProjectPointOntoPlaneReturnDist4(lSpherePositionX, lSpherePositionY, lSpherePositionZ, lTriangleNormalX, lTriangleNormalY, lTriangleNormalZ, lPlaneOffset, lPointOnPlaneX, lPointOnPlaneY, lPointOnPlaneZ);
        VectorIntrinsic lDistancePass = VecCompGreaterEqual(lDistFromPlane, KF_MIN_PLANE_DIST);

        VectorIntrinsic lClipped01X, lClipped01Y, lClipped01Z, lDidClip01;
        ClipPointOntoPlaneInverse4(lPointOnPlaneX, lPointOnPlaneY, lPointOnPlaneZ, lEdge01NormalX, lEdge01NormalY, lEdge01NormalZ, lfEdge01PlaneOffset, lClipped01X, lClipped01Y, lClipped01Z, lDidClip01);
        VectorIntrinsic lClipped12X, lClipped12Y, lClipped12Z, lDidClip12;
        ClipPointOntoPlaneInverse4(lPointOnPlaneX, lPointOnPlaneY, lPointOnPlaneZ, lEdge12NormalX, lEdge12NormalY, lEdge12NormalZ, lfEdge12PlaneOffset, lClipped12X, lClipped12Y, lClipped12Z, lDidClip12);
        VectorIntrinsic lClipped20X, lClipped20Y, lClipped20Z, lDidClip20;
        ClipPointOntoPlaneInverse4(lPointOnPlaneX, lPointOnPlaneY, lPointOnPlaneZ, lEdge20NormalX, lEdge20NormalY, lEdge20NormalZ, lfEdge20PlaneOffset, lClipped20X, lClipped20Y, lClipped20Z, lDidClip20);

        VectorIntrinsic lEdgeClipped01X, lEdgeClipped01Y, lEdgeClipped01Z;
        ClipPointOntoLine4(lClipped01X, lClipped01Y, lClipped01Z, lVertex0X, lVertex0Y, lVertex0Z, lEdge01DirX, lEdge01DirY, lEdge01DirZ, lEdge01Length, lEdgeClipped01X, lEdgeClipped01Y, lEdgeClipped01Z);
        VectorIntrinsic lEdgeClipped12X, lEdgeClipped12Y, lEdgeClipped12Z;
        ClipPointOntoLine4(lClipped12X, lClipped12Y, lClipped12Z, lVertex1X, lVertex1Y, lVertex1Z, lEdge12DirX, lEdge12DirY, lEdge12DirZ, lEdge12Length, lEdgeClipped12X, lEdgeClipped12Y, lEdgeClipped12Z);
        VectorIntrinsic lEdgeClipped20X, lEdgeClipped20Y, lEdgeClipped20Z;
        ClipPointOntoLine4(lClipped20X, lClipped20Y, lClipped20Z, lVertex2X, lVertex2Y, lVertex2Z, lEdge20DirX, lEdge20DirY, lEdge20DirZ, lEdge20Length, lEdgeClipped20X, lEdgeClipped20Y, lEdgeClipped20Z);

        VectorIntrinsic lTrianglePointX = lPointOnPlaneX;
        VectorIntrinsic lTrianglePointY = lPointOnPlaneY;
        VectorIntrinsic lTrianglePointZ = lPointOnPlaneZ;
        lTrianglePointX = VecSelect(lTrianglePointX, lEdgeClipped01X, lDidClip01);
        lTrianglePointY = VecSelect(lTrianglePointY, lEdgeClipped01Y, lDidClip01);
        lTrianglePointZ = VecSelect(lTrianglePointZ, lEdgeClipped01Z, lDidClip01);
        lTrianglePointX = VecSelect(lTrianglePointX, lEdgeClipped12X, lDidClip12);
        lTrianglePointY = VecSelect(lTrianglePointY, lEdgeClipped12Y, lDidClip12);
        lTrianglePointZ = VecSelect(lTrianglePointZ, lEdgeClipped12Z, lDidClip12);
        lTrianglePointX = VecSelect(lTrianglePointX, lEdgeClipped20X, lDidClip20);
        lTrianglePointY = VecSelect(lTrianglePointY, lEdgeClipped20Y, lDidClip20);
        lTrianglePointZ = VecSelect(lTrianglePointZ, lEdgeClipped20Z, lDidClip20);

        VectorIntrinsic lTrianglePointOffsetX = VecSub(lTrianglePointX, lSpherePositionX);
        VectorIntrinsic lTrianglePointOffsetY = VecSub(lTrianglePointY, lSpherePositionY);
        VectorIntrinsic lTrianglePointOffsetZ = VecSub(lTrianglePointZ, lSpherePositionZ);

        VectorIntrinsic lSphereTriangleDirX, lSphereTriangleDirY, lSphereTriangleDirZ, lSphereTriangleLength;
        CGS_SOA_NORMALIZE3_LENGTH(lSphereTriangleDirX, lSphereTriangleDirY, lSphereTriangleDirZ, lSphereTriangleLength, lTrianglePointOffsetX, lTrianglePointOffsetY, lTrianglePointOffsetZ)

        VectorIntrinsic lSpherePointX = VecMultAdd(lSphereTriangleDirX, lSphereRadius, lSpherePositionX);
        VectorIntrinsic lSpherePointY = VecMultAdd(lSphereTriangleDirY, lSphereRadius, lSpherePositionY);
        VectorIntrinsic lSpherePointZ = VecMultAdd(lSphereTriangleDirZ, lSphereRadius, lSpherePositionZ);

        VectorIntrinsic lContactNormalX = VecMult(lSphereTriangleDirX, VecGetNegOne());
        VectorIntrinsic lContactNormalY = VecMult(lSphereTriangleDirY, VecGetNegOne());
        VectorIntrinsic lContactNormalZ = VecMult(lSphereTriangleDirZ, VecGetNegOne());

        // Both normal outputs carry the contact normal (ARTIST 0x8283D914 and 0x8283D94C store the same vector).
        CgsNumeric::Convert4SOAVectors3To4AOSVector3s(
            lContactNormalX, lContactNormalY, lContactNormalZ, lTriangleNormal0.mV, lTriangleNormal1.mV, lTriangleNormal2.mV, lTriangleNormal3.mV,
            lContactNormalX, lContactNormalY, lContactNormalZ, lContactNormal0.mV, lContactNormal1.mV, lContactNormal2.mV, lContactNormal3.mV,
            lSpherePointX, lSpherePointY, lSpherePointZ, lSphereContactPoint0.mV, lSphereContactPoint1.mV, lSphereContactPoint2.mV, lSphereContactPoint3.mV,
            lTrianglePointX, lTrianglePointY, lTrianglePointZ, lTriangleContactPoint0.mV, lTriangleContactPoint1.mV, lTriangleContactPoint2.mV, lTriangleContactPoint3.mV);

        VectorIntrinsic lShellRadius = VecAdd(lSphereRadius, lPadding);
        VectorIntrinsic lContactInsidePadding = VecCompLessEqual(lSphereTriangleLength, lShellRadius);

        VectorIntrinsic lNormalDotContact;
        CGS_SOA_DOT3(lNormalDotContact, lContactNormalX, lContactNormalY, lContactNormalZ, lTriangleNormalX, lTriangleNormalY, lTriangleNormalZ)

        VectorIntrinsic lFacialCollision = VecAnd(VecAnd(VecNor(lDidClip01, lDidClip01), VecNor(lDidClip12, lDidClip12)), VecNor(lDidClip20, lDidClip20));
        VectorIntrinsic lEdge01Collision = lDidClip01;
        VectorIntrinsic lEdge12Collision = lDidClip12;
        VectorIntrinsic lEdge20Collision = lDidClip20;

        VectorIntrinsic lFaceCosinePass = VecCompGreaterEqual(lNormalDotContact, VecGetZero());
        VectorIntrinsic lEdge01CosinePass = VecCompGreaterEqual(lNormalDotContact, lTriangles.mEdge0Cosigns.mV);
        VectorIntrinsic lEdge12CosinePass = VecCompGreaterEqual(lNormalDotContact, lTriangles.mEdge1Cosigns.mV);
        VectorIntrinsic lEdge20CosinePass = VecCompGreaterEqual(lNormalDotContact, lTriangles.mEdge2Cosigns.mV);

        VectorIntrinsic lFacialPass = VecOr(VecNor(lFacialCollision, lFacialCollision), lFaceCosinePass);
        VectorIntrinsic lEdge01Pass = VecOr(VecNor(lEdge01Collision, lEdge01Collision), lEdge01CosinePass);
        VectorIntrinsic lEdge12Pass = VecOr(VecNor(lEdge12Collision, lEdge12Collision), lEdge12CosinePass);
        VectorIntrinsic lEdge20Pass = VecOr(VecNor(lEdge20Collision, lEdge20Collision), lEdge20CosinePass);

        VectorIntrinsic lCorrectFaceSide = VecAnd(lFacialPass, VecAnd(lEdge01Pass, VecAnd(lEdge12Pass, lEdge20Pass)));

        return Triangle4::Mask4(VecAnd(VecAnd(lTriangles.mValidMasks.mV, VecAnd(lDistancePass, lCorrectFaceSide)), lContactInsidePadding));
    }
}

// The swept Triangle4 path uses the original 2D-circle helper and VMX order.
namespace CgsGeometric
{
    // DWARF CgsTriangleSphere.cpp:1698, expanded into Intersect2DCircleWithTriangleSOA (ARTIST 0x82839AC0..0x82839B54).
    inline const rw::math::vpu::VectorIntrinsic Is2DPointInTriangleSOA(
        rw::math::vpu::VectorIntrinsic lPoint_X, rw::math::vpu::VectorIntrinsic lPoint_Y, rw::math::vpu::VectorIntrinsic lVert0_X, rw::math::vpu::VectorIntrinsic lVert0_Y, rw::math::vpu::VectorIntrinsic lVert1_X, rw::math::vpu::VectorIntrinsic lVert1_Y, rw::math::vpu::VectorIntrinsic lVert2_X, rw::math::vpu::VectorIntrinsic lVert2_Y,
        rw::math::vpu::VectorIntrinsic lEdge01_X, rw::math::vpu::VectorIntrinsic lEdge01_Y, rw::math::vpu::VectorIntrinsic lEdge12_X, rw::math::vpu::VectorIntrinsic lEdge12_Y, rw::math::vpu::VectorIntrinsic lEdge20_X, rw::math::vpu::VectorIntrinsic lEdge20_Y)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lPV0_X, lPV0_Y, lPV1_X, lPV1_Y, lPV2_X, lPV2_Y;
        lPV0_X = VecSub(lVert0_X, lPoint_X);
        lPV0_Y = VecSub(lVert0_Y, lPoint_Y);
        lPV1_X = VecSub(lVert1_X, lPoint_X);
        lPV1_Y = VecSub(lVert1_Y, lPoint_Y);
        lPV2_X = VecSub(lVert2_X, lPoint_X);
        lPV2_Y = VecSub(lVert2_Y, lPoint_Y);

        VectorIntrinsic lCross0 = VecNegMultSub(lEdge01_Y, lPV0_X, VecMult(lEdge01_X, lPV0_Y));
        VectorIntrinsic lCross1 = VecNegMultSub(lEdge12_Y, lPV1_X, VecMult(lEdge12_X, lPV1_Y));
        VectorIntrinsic lCross2 = VecNegMultSub(lEdge20_Y, lPV2_X, VecMult(lEdge20_X, lPV2_Y));

        return VecAnd(VecAnd(VecCompGreaterEqual(lCross0, VecGetZero()), VecCompGreaterEqual(lCross1, VecGetZero())),
                      VecCompGreaterEqual(lCross2, VecGetZero()));
    }

    // ARTIST 0x82839AC0, DWARF CgsTriangleSphere.cpp:1752: Intersect2DCircleWithTriangle for four circles and triangles.
    const rw::math::vpu::VectorIntrinsic Intersect2DCircleWithTriangleSOA(
        rw::math::vpu::VectorIntrinsic lCentre_X, rw::math::vpu::VectorIntrinsic lCentre_Y, rw::math::vpu::VectorIntrinsic lfRadiusSquared,
        rw::math::vpu::VectorIntrinsic lVert0_X, rw::math::vpu::VectorIntrinsic lVert0_Y, rw::math::vpu::VectorIntrinsic lVert1_X, rw::math::vpu::VectorIntrinsic lVert1_Y, rw::math::vpu::VectorIntrinsic lVert2_X, rw::math::vpu::VectorIntrinsic lVert2_Y,
        rw::math::vpu::VectorIntrinsic lEdge01Dir_X, rw::math::vpu::VectorIntrinsic lEdge01Dir_Y, rw::math::vpu::VectorIntrinsic lEdge12Dir_X, rw::math::vpu::VectorIntrinsic lEdge12Dir_Y, rw::math::vpu::VectorIntrinsic lEdge20Dir_X, rw::math::vpu::VectorIntrinsic lEdge20Dir_Y,
        rw::math::vpu::VectorIntrinsic lfEdge01Magnitude, rw::math::vpu::VectorIntrinsic lfEdge12Magnitude, rw::math::vpu::VectorIntrinsic lfEdge20Magnitude,
        rw::math::vpu::VectorIntrinsic& lOutIntersectionPoint_X, rw::math::vpu::VectorIntrinsic& lOutIntersectionPoint_Y)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lbResultInitialPointCentre = Is2DPointInTriangleSOA(lCentre_X, lCentre_Y,
                                                                            lVert0_X, lVert0_Y, lVert1_X, lVert1_Y, lVert2_X, lVert2_Y,
                                                                            lEdge01Dir_X, lEdge01Dir_Y, lEdge12Dir_X, lEdge12Dir_Y,
                                                                            lEdge20Dir_X, lEdge20Dir_Y);

        VectorIntrinsic lV0P_X, lV0P_Y, lV1P_X, lV1P_Y, lV2P_X, lV2P_Y;
        lV0P_X = VecSub(lCentre_X, lVert0_X);
        lV0P_Y = VecSub(lCentre_Y, lVert0_Y);
        lV1P_X = VecSub(lCentre_X, lVert1_X);
        lV1P_Y = VecSub(lCentre_Y, lVert1_Y);
        lV2P_X = VecSub(lCentre_X, lVert2_X);
        lV2P_Y = VecSub(lCentre_Y, lVert2_Y);

        VectorIntrinsic lfV0P_Dot_E01, lfV1P_Dot_E12, lfV2P_Dot_E20;
        {
            VectorIntrinsic lDP0 = VecMult(lV0P_X, lEdge01Dir_X);
            lfV0P_Dot_E01 = VecMultAdd(lV0P_Y, lEdge01Dir_Y, lDP0);
        }
        {
            VectorIntrinsic lDP0 = VecMult(lV1P_X, lEdge12Dir_X);
            lfV1P_Dot_E12 = VecMultAdd(lV1P_Y, lEdge12Dir_Y, lDP0);
        }
        {
            VectorIntrinsic lDP0 = VecMult(lV2P_X, lEdge20Dir_X);
            lfV2P_Dot_E20 = VecMultAdd(lV2P_Y, lEdge20Dir_Y, lDP0);
        }

        VectorIntrinsic lbTestVertex0 = VecCompLessEqual(lfV0P_Dot_E01, VecGetZero());
        VectorIntrinsic lbTestVertex1 = VecCompLessEqual(lfV1P_Dot_E12, VecGetZero());
        VectorIntrinsic lbTestVertex2 = VecCompLessEqual(lfV2P_Dot_E20, VecGetZero());

        VectorIntrinsic lbEdgeFails01 = VecCompGreaterEqual(lfV0P_Dot_E01, lfEdge01Magnitude);
        VectorIntrinsic lbEdgeFails12 = VecCompGreaterEqual(lfV1P_Dot_E12, lfEdge12Magnitude);
        VectorIntrinsic lbEdgeFails20 = VecCompGreaterEqual(lfV2P_Dot_E20, lfEdge20Magnitude);

        VectorIntrinsic lbTestEdge01 = VecNor(lbTestVertex0, lbEdgeFails01);
        VectorIntrinsic lbTestEdge12 = VecNor(lbTestVertex1, lbEdgeFails12);
        VectorIntrinsic lbTestEdge20 = VecNor(lbTestVertex2, lbEdgeFails20);

        VectorIntrinsic lbPass;
        VectorIntrinsic lbOverallPass = VecGetZero();
        VectorIntrinsic lfCurrRadiusSq = lfRadiusSquared;
        VectorIntrinsic lOverallPoint_X = lCentre_X;
        VectorIntrinsic lOverallPoint_Y = lCentre_Y;

        VectorIntrinsic lfVertex0DistSq, lfVertex1DistSq, lfVertex2DistSq;
        {
            VectorIntrinsic lDP0 = VecMult(lV0P_X, lV0P_X);
            lfVertex0DistSq = VecMultAdd(lV0P_Y, lV0P_Y, lDP0);
        }
        {
            VectorIntrinsic lDP0 = VecMult(lV1P_X, lV1P_X);
            lfVertex1DistSq = VecMultAdd(lV1P_Y, lV1P_Y, lDP0);
        }
        {
            VectorIntrinsic lDP0 = VecMult(lV2P_X, lV2P_X);
            lfVertex2DistSq = VecMultAdd(lV2P_Y, lV2P_Y, lDP0);
        }

        lbPass = VecAnd(VecCompLessEqual(lfVertex0DistSq, lfCurrRadiusSq), lbTestVertex0);
        lbOverallPass = VecOr(lbOverallPass, lbPass);
        lfCurrRadiusSq = VecSelect(lfCurrRadiusSq, lfVertex0DistSq, lbPass);
        lOverallPoint_X = VecSelect(lOverallPoint_X, lVert0_X, lbPass);
        lOverallPoint_Y = VecSelect(lOverallPoint_Y, lVert0_Y, lbPass);

        lbPass = VecAnd(VecCompLessEqual(lfVertex1DistSq, lfCurrRadiusSq), lbTestVertex1);
        lbOverallPass = VecOr(lbOverallPass, lbPass);
        lfCurrRadiusSq = VecSelect(lfCurrRadiusSq, lfVertex1DistSq, lbPass);
        lOverallPoint_X = VecSelect(lOverallPoint_X, lVert1_X, lbPass);
        lOverallPoint_Y = VecSelect(lOverallPoint_Y, lVert1_Y, lbPass);

        // The original tests vertex 1 again here, never vertex 2 (ARTIST 0x82839C10..0x82839C64).
        lbPass = VecAnd(VecCompLessEqual(lfVertex1DistSq, lfCurrRadiusSq), lbTestVertex1);
        lbOverallPass = VecOr(lbOverallPass, lbPass);
        lfCurrRadiusSq = VecSelect(lfCurrRadiusSq, lfVertex1DistSq, lbPass);
        lOverallPoint_X = VecSelect(lOverallPoint_X, lVert1_X, lbPass);
        lOverallPoint_Y = VecSelect(lOverallPoint_Y, lVert1_Y, lbPass);

        VectorIntrinsic lEdge01Point_X, lEdge01Point_Y, lEdge12Point_X, lEdge12Point_Y, lEdge20Point_X, lEdge20Point_Y;
        lEdge01Point_X = VecMult(lfV0P_Dot_E01, lEdge01Dir_X);
        lEdge01Point_Y = VecMult(lfV0P_Dot_E01, lEdge01Dir_Y);
        lEdge12Point_X = VecMult(lfV1P_Dot_E12, lEdge12Dir_X);
        lEdge12Point_Y = VecMult(lfV1P_Dot_E12, lEdge12Dir_Y);
        lEdge20Point_X = VecMult(lfV2P_Dot_E20, lEdge20Dir_X);
        lEdge20Point_Y = VecMult(lfV2P_Dot_E20, lEdge20Dir_Y);

        VectorIntrinsic lfEdge01DistSq, lfEdge12DistSq, lfEdge20DistSq;
        VectorIntrinsic lEdgePointOffset_X, lEdgePointOffset_Y;
        lEdgePointOffset_X = VecSub(lV0P_X, lEdge01Point_X);
        lEdgePointOffset_Y = VecSub(lV0P_Y, lEdge01Point_Y);
        {
            VectorIntrinsic lDP0 = VecMult(lEdgePointOffset_X, lEdgePointOffset_X);
            lfEdge01DistSq = VecMultAdd(lEdgePointOffset_Y, lEdgePointOffset_Y, lDP0);
        }
        lEdgePointOffset_X = VecSub(lV1P_X, lEdge12Point_X);
        lEdgePointOffset_Y = VecSub(lV1P_Y, lEdge12Point_Y);
        {
            VectorIntrinsic lDP0 = VecMult(lEdgePointOffset_X, lEdgePointOffset_X);
            lfEdge12DistSq = VecMultAdd(lEdgePointOffset_Y, lEdgePointOffset_Y, lDP0);
        }
        lEdgePointOffset_X = VecSub(lV2P_X, lEdge20Point_X);
        lEdgePointOffset_Y = VecSub(lV2P_Y, lEdge20Point_Y);
        {
            VectorIntrinsic lDP0 = VecMult(lEdgePointOffset_X, lEdgePointOffset_X);
            lfEdge20DistSq = VecMultAdd(lEdgePointOffset_Y, lEdgePointOffset_Y, lDP0);
        }

        lbPass = VecAnd(VecCompLessEqual(lfEdge01DistSq, lfCurrRadiusSq), lbTestEdge01);
        lbOverallPass = VecOr(lbOverallPass, lbPass);
        lfCurrRadiusSq = VecSelect(lfCurrRadiusSq, lfEdge01DistSq, lbPass);
        lOverallPoint_X = VecSelect(lOverallPoint_X, VecAdd(lEdge01Point_X, lVert0_X), lbPass);
        lOverallPoint_Y = VecSelect(lOverallPoint_Y, VecAdd(lEdge01Point_Y, lVert0_Y), lbPass);

        lbPass = VecAnd(VecCompLessEqual(lfEdge12DistSq, lfCurrRadiusSq), lbTestEdge12);
        lbOverallPass = VecOr(lbOverallPass, lbPass);
        lfCurrRadiusSq = VecSelect(lfCurrRadiusSq, lfEdge12DistSq, lbPass);
        lOverallPoint_X = VecSelect(lOverallPoint_X, VecAdd(lEdge12Point_X, lVert1_X), lbPass);
        lOverallPoint_Y = VecSelect(lOverallPoint_Y, VecAdd(lEdge12Point_Y, lVert1_Y), lbPass);

        lbPass = VecAnd(VecCompLessEqual(lfEdge20DistSq, lfCurrRadiusSq), lbTestEdge20);
        lbOverallPass = VecOr(lbOverallPass, lbPass);
        lfCurrRadiusSq = VecSelect(lfCurrRadiusSq, lfEdge20DistSq, lbPass);
        lOverallPoint_X = VecSelect(lOverallPoint_X, VecAdd(lEdge20Point_X, lVert2_X), lbPass);
        lOverallPoint_Y = VecSelect(lOverallPoint_Y, VecAdd(lEdge20Point_Y, lVert2_Y), lbPass);

        lbOverallPass = VecOr(lbOverallPass, lbResultInitialPointCentre);
        lOutIntersectionPoint_X = VecSelect(lOverallPoint_X, lCentre_X, lbResultInitialPointCentre);
        lOutIntersectionPoint_Y = VecSelect(lOverallPoint_Y, lCentre_Y, lbResultInitialPointCentre);
        return lbOverallPass;
    }

    // DWARF CgsTriangleSphere.cpp:1602 / :1635 / :1666: into and out of the triangle's plane basis.
    inline void Transform3DTo2DSOA(
        rw::math::vpu::VectorIntrinsic lBasisOrigin_X, rw::math::vpu::VectorIntrinsic lBasisOrigin_Y, rw::math::vpu::VectorIntrinsic lBasisOrigin_Z,
        rw::math::vpu::VectorIntrinsic lBasisX_X, rw::math::vpu::VectorIntrinsic lBasisX_Y, rw::math::vpu::VectorIntrinsic lBasisX_Z,
        rw::math::vpu::VectorIntrinsic lBasisY_X, rw::math::vpu::VectorIntrinsic lBasisY_Y, rw::math::vpu::VectorIntrinsic lBasisY_Z,
        rw::math::vpu::VectorIntrinsic lPoint_X, rw::math::vpu::VectorIntrinsic lPoint_Y, rw::math::vpu::VectorIntrinsic lPoint_Z,
        rw::math::vpu::VectorIntrinsic& lOut2DPoint_X, rw::math::vpu::VectorIntrinsic& lOut2DPoint_Y)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lOffset_X = VecSub(lPoint_X, lBasisOrigin_X);
        VectorIntrinsic lOffset_Y = VecSub(lPoint_Y, lBasisOrigin_Y);
        VectorIntrinsic lOffset_Z = VecSub(lPoint_Z, lBasisOrigin_Z);

        CGS_SOA_DOT3(lOut2DPoint_X, lOffset_X, lOffset_Y, lOffset_Z, lBasisX_X, lBasisX_Y, lBasisX_Z)
        CGS_SOA_DOT3(lOut2DPoint_Y, lOffset_X, lOffset_Y, lOffset_Z, lBasisY_X, lBasisY_Y, lBasisY_Z)
    }

    inline void Transform3DVectorTo2DSOA(
        rw::math::vpu::VectorIntrinsic lBasisX_X, rw::math::vpu::VectorIntrinsic lBasisX_Y, rw::math::vpu::VectorIntrinsic lBasisX_Z,
        rw::math::vpu::VectorIntrinsic lBasisY_X, rw::math::vpu::VectorIntrinsic lBasisY_Y, rw::math::vpu::VectorIntrinsic lBasisY_Z,
        rw::math::vpu::VectorIntrinsic lVector_X, rw::math::vpu::VectorIntrinsic lVector_Y, rw::math::vpu::VectorIntrinsic lVector_Z,
        rw::math::vpu::VectorIntrinsic& lOut2DVector_X, rw::math::vpu::VectorIntrinsic& lOut2DVector_Y)
    {
        using namespace rw::math::vpl;

        CGS_SOA_DOT3(lOut2DVector_X, lVector_X, lVector_Y, lVector_Z, lBasisX_X, lBasisX_Y, lBasisX_Z)
        CGS_SOA_DOT3(lOut2DVector_Y, lVector_X, lVector_Y, lVector_Z, lBasisY_X, lBasisY_Y, lBasisY_Z)
    }

    inline void Transform2DTo3DSOA(
        rw::math::vpu::VectorIntrinsic lBasisOrigin_X, rw::math::vpu::VectorIntrinsic lBasisOrigin_Y, rw::math::vpu::VectorIntrinsic lBasisOrigin_Z,
        rw::math::vpu::VectorIntrinsic lBasisX_X, rw::math::vpu::VectorIntrinsic lBasisX_Y, rw::math::vpu::VectorIntrinsic lBasisX_Z,
        rw::math::vpu::VectorIntrinsic lBasisY_X, rw::math::vpu::VectorIntrinsic lBasisY_Y, rw::math::vpu::VectorIntrinsic lBasisY_Z,
        rw::math::vpu::VectorIntrinsic lPoint_X, rw::math::vpu::VectorIntrinsic lPoint_Y,
        rw::math::vpu::VectorIntrinsic& lOut3DPoint_X, rw::math::vpu::VectorIntrinsic& lOut3DPoint_Y, rw::math::vpu::VectorIntrinsic& lOut3DPoint_Z)
    {
        using namespace rw::math::vpl;

        lOut3DPoint_X = VecAdd(VecAdd(VecMult(lPoint_X, lBasisX_X), VecMult(lPoint_Y, lBasisY_X)), lBasisOrigin_X);
        lOut3DPoint_Y = VecAdd(VecAdd(VecMult(lPoint_X, lBasisX_Y), VecMult(lPoint_Y, lBasisY_Y)), lBasisOrigin_Y);
        lOut3DPoint_Z = VecAdd(VecAdd(VecMult(lPoint_X, lBasisX_Z), VecMult(lPoint_Y, lBasisY_Z)), lBasisOrigin_Z);
    }

    // DWARF CgsTriangleSphere.cpp:1958: when a moving circle meets a point. __forceinline: ARTIST expands all six uses and holds no copy.
    __forceinline const rw::math::vpu::VectorIntrinsic SolveSweptCircleEquationSOA(
        rw::math::vpu::VectorIntrinsic lP_X, rw::math::vpu::VectorIntrinsic lP_Y, rw::math::vpu::VectorIntrinsic lV_X, rw::math::vpu::VectorIntrinsic lV_Y,
        rw::math::vpu::VectorIntrinsic lfR1, rw::math::vpu::VectorIntrinsic lfR2, rw::math::vpu::VectorIntrinsic lfR3,
        rw::math::vpu::VectorIntrinsic& lfOutT0, rw::math::vpu::VectorIntrinsic& lfOutT1)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lfA;
        CGS_SOA_DOT2(lfA, lV_X, lV_Y, lV_X, lV_Y)
        lfA = VecAdd(lfA, lfR1);

        VectorIntrinsic lfB;
        CGS_SOA_DOT2(lfB, lP_X, lP_Y, lV_X, lV_Y)
        lfB = VecAdd(VecMult(lfB, VecGetTwo()), lfR2);

        VectorIntrinsic lfC;
        CGS_SOA_DOT2(lfC, lP_X, lP_Y, lP_X, lP_Y)
        lfC = VecAdd(lfC, lfR3);

        return CgsNumeric::SolveQuadraticSOA(lfA, lfB, lfC, lfOutT0, lfOutT1);
    }

    // DWARF CgsTriangleSphere.cpp:1989.
    inline const rw::math::vpu::VectorIntrinsic IsBetween0And1SOA(rw::math::vpu::VectorIntrinsic lfValue)
    {
        using namespace rw::math::vpl;
        return VecAnd(VecCompGreaterEqual(lfValue, VecGetZero()), VecCompLessEqual(lfValue, VecGetOne()));
    }

    // DWARF CgsTriangleSphere.cpp:2024: the earliest contact of a moving circle with a vertex or with the edge that starts there.
    // __forceinline: ARTIST expands all three uses (0x8283F3A4..0x8283FA98) and holds no copy.
    __forceinline const rw::math::vpu::VectorIntrinsic Intersect2DSweptCircleWithVertexAndEdgeSOA(
        rw::math::vpu::VectorIntrinsic lCirclePos_X, rw::math::vpu::VectorIntrinsic lCirclePos_Y, rw::math::vpu::VectorIntrinsic lCircleTranslation_X, rw::math::vpu::VectorIntrinsic lCircleTranslation_Y,
        rw::math::vpu::VectorIntrinsic lfR1, rw::math::vpu::VectorIntrinsic lfR2, rw::math::vpu::VectorIntrinsic lfR3,
        rw::math::vpu::VectorIntrinsic lVertex_X, rw::math::vpu::VectorIntrinsic lVertex_Y, rw::math::vpu::VectorIntrinsic lEdgeDir_X, rw::math::vpu::VectorIntrinsic lEdgeDir_Y, rw::math::vpu::VectorIntrinsic lfEdgeMagnitude,
        rw::math::vpu::VectorIntrinsic& lfOutT, rw::math::vpu::VectorIntrinsic& lOutPosition_X, rw::math::vpu::VectorIntrinsic& lOutPosition_Y)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lOffset_X = VecSub(lCirclePos_X, lVertex_X);
        VectorIntrinsic lOffset_Y = VecSub(lCirclePos_Y, lVertex_Y);

        VectorIntrinsic lfVertexSolution0, lfVertexSolution1, lfVertexSolution, lfEdgeSolution0, lfEdgeSolution1, lfEdgeSolution;

        VectorIntrinsic lbGotVertexSolution = SolveSweptCircleEquationSOA(lOffset_X, lOffset_Y, lCircleTranslation_X, lCircleTranslation_Y,
                                                                          lfR1, lfR2, lfR3, lfVertexSolution0, lfVertexSolution1);
        lfVertexSolution = VecMin(lfVertexSolution0, lfVertexSolution1);
        lbGotVertexSolution = VecAnd(lbGotVertexSolution, IsBetween0And1SOA(lfVertexSolution));

        // The edge: the same equation without the motion along it.
        VectorIntrinsic lfOffsetParallelProjection, lfTranslationParallelProjection;
        CGS_SOA_DOT2(lfOffsetParallelProjection, lOffset_X, lOffset_Y, lEdgeDir_X, lEdgeDir_Y)
        CGS_SOA_DOT2(lfTranslationParallelProjection, lCircleTranslation_X, lCircleTranslation_Y, lEdgeDir_X, lEdgeDir_Y)
        VectorIntrinsic lbGotEdgeSolution = SolveSweptCircleEquationSOA(
            VecNegMultSub(lfOffsetParallelProjection, lEdgeDir_X, lOffset_X), VecNegMultSub(lfOffsetParallelProjection, lEdgeDir_Y, lOffset_Y),
            VecNegMultSub(lfTranslationParallelProjection, lEdgeDir_X, lCircleTranslation_X),
            VecNegMultSub(lfTranslationParallelProjection, lEdgeDir_Y, lCircleTranslation_Y),
            lfR1, lfR2, lfR3, lfEdgeSolution0, lfEdgeSolution1);
        lfEdgeSolution = VecMin(lfEdgeSolution0, lfEdgeSolution1);
        lbGotEdgeSolution = VecAnd(lbGotEdgeSolution, IsBetween0And1SOA(lfEdgeSolution));

        VectorIntrinsic lEdgeSolutionOffset_X = VecMultAdd(lCircleTranslation_X, lfEdgeSolution, lOffset_X);
        VectorIntrinsic lEdgeSolutionOffset_Y = VecMultAdd(lCircleTranslation_Y, lfEdgeSolution, lOffset_Y);
        VectorIntrinsic lfEdgeSolutionParam;
        CGS_SOA_DOT2(lfEdgeSolutionParam, lEdgeSolutionOffset_X, lEdgeSolutionOffset_Y, lEdgeDir_X, lEdgeDir_Y)
        VectorIntrinsic lEdgeSolutionPoint_X = VecMultAdd(lfEdgeSolutionParam, lEdgeDir_X, lVertex_X);
        VectorIntrinsic lEdgeSolutionPoint_Y = VecMultAdd(lfEdgeSolutionParam, lEdgeDir_Y, lVertex_Y);

        VectorIntrinsic lbEdgeSolutionIR = VecAnd(VecCompGreaterEqual(lfEdgeSolutionParam, VecGetZero()),
                                                  VecCompLessEqual(lfEdgeSolutionParam, lfEdgeMagnitude));
        lbGotEdgeSolution = VecAnd(lbGotEdgeSolution, lbEdgeSolutionIR);

        lfVertexSolution = VecSelect(VecGetTwo(), lfVertexSolution, lbGotVertexSolution);
        lfEdgeSolution = VecSelect(VecGetTwo(), lfEdgeSolution, lbGotEdgeSolution);

        VectorIntrinsic lbPickVertex = VecCompLessEqual(lfVertexSolution, lfEdgeSolution);
        lfOutT = VecSelect(lfEdgeSolution, lfVertexSolution, lbPickVertex);
        lOutPosition_X = VecSelect(lEdgeSolutionPoint_X, lVertex_X, lbPickVertex);
        lOutPosition_Y = VecSelect(lEdgeSolutionPoint_Y, lVertex_Y, lbPickVertex);

        return VecOr(lbGotVertexSolution, lbGotEdgeSolution);
    }

    // ARTIST 0x8283EF50, DWARF CgsTriangleSphere.cpp:2128: IntersectTriangleSweptSphere for four triangles.
    const Triangle4::Mask4 IntersectTriangle4SweptSphere(
        const SweptSphere& lSphere,
        const Triangle4&   lTriangles,
        Vector3& lContactNormal0, Vector3& lTriangleNormal0,
        Vector3Plus& lSphereContactPoint0, Vector3Plus& lTriangleContactPoint0,
        Vector3& lContactNormal1, Vector3& lTriangleNormal1,
        Vector3Plus& lSphereContactPoint1, Vector3Plus& lTriangleContactPoint1,
        Vector3& lContactNormal2, Vector3& lTriangleNormal2,
        Vector3Plus& lSphereContactPoint2, Vector3Plus& lTriangleContactPoint2,
        Vector3& lContactNormal3, Vector3& lTriangleNormal3,
        Vector3Plus& lSphereContactPoint3, Vector3Plus& lTriangleContactPoint3)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lTriVert0_X = lTriangles.mVertex0X.mV;
        VectorIntrinsic lTriVert0_Y = lTriangles.mVertex0Y.mV;
        VectorIntrinsic lTriVert0_Z = lTriangles.mVertex0Z.mV;
        VectorIntrinsic lTriVert1_X = lTriangles.mVertex1X.mV;
        VectorIntrinsic lTriVert1_Y = lTriangles.mVertex1Y.mV;
        VectorIntrinsic lTriVert1_Z = lTriangles.mVertex1Z.mV;
        VectorIntrinsic lTriVert2_X = lTriangles.mVertex2X.mV;
        VectorIntrinsic lTriVert2_Y = lTriangles.mVertex2Y.mV;
        VectorIntrinsic lTriVert2_Z = lTriangles.mVertex2Z.mV;
        VectorIntrinsic lSpherePos_X = VecSplat_Word<0>(lSphere.GetPosition().mV);
        VectorIntrinsic lSpherePos_Y = VecSplat_Word<1>(lSphere.GetPosition().mV);
        VectorIntrinsic lSpherePos_Z = VecSplat_Word<2>(lSphere.GetPosition().mV);
        VectorIntrinsic lfSphereRad = VecSplat_Word<0>(lSphere.GetRadius().mV);
        VectorIntrinsic lSphereDir_X = VecSplat_Word<0>(lSphere.GetDirection().mV);
        VectorIntrinsic lSphereDir_Y = VecSplat_Word<1>(lSphere.GetDirection().mV);
        VectorIntrinsic lSphereDir_Z = VecSplat_Word<2>(lSphere.GetDirection().mV);
        VectorIntrinsic lfSphereLength = VecSplat_Word<0>(lSphere.GetLength().mV);
        VectorIntrinsic lSphereTranslation_X = VecMult(lSphereDir_X, lfSphereLength);
        VectorIntrinsic lSphereTranslation_Y = VecMult(lSphereDir_Y, lfSphereLength);
        VectorIntrinsic lSphereTranslation_Z = VecMult(lSphereDir_Z, lfSphereLength);

        VectorIntrinsic lEdge01_X = VecSub(lTriVert1_X, lTriVert0_X);
        VectorIntrinsic lEdge01_Y = VecSub(lTriVert1_Y, lTriVert0_Y);
        VectorIntrinsic lEdge01_Z = VecSub(lTriVert1_Z, lTriVert0_Z);
        VectorIntrinsic lEdge12_X = VecSub(lTriVert2_X, lTriVert1_X);
        VectorIntrinsic lEdge12_Y = VecSub(lTriVert2_Y, lTriVert1_Y);
        VectorIntrinsic lEdge12_Z = VecSub(lTriVert2_Z, lTriVert1_Z);

        VectorIntrinsic lTriangleNormal_X, lTriangleNormal_Y, lTriangleNormal_Z;
        CGS_SOA_NORMALIZED_CROSS(lTriangleNormal_X, lTriangleNormal_Y, lTriangleNormal_Z, lEdge01_X, lEdge01_Y, lEdge01_Z, lEdge12_X, lEdge12_Y, lEdge12_Z)

        VectorIntrinsic lfPlaneOffset;
        CGS_SOA_DOT3(lfPlaneOffset, lTriangleNormal_X, lTriangleNormal_Y, lTriangleNormal_Z, lTriVert0_X, lTriVert0_Y, lTriVert0_Z)

        // The plane's basis: its origin is vertex 0 and its X axis runs along the first edge.
        VectorIntrinsic lBasisOriginX = lTriVert0_X;
        VectorIntrinsic lBasisOriginY = lTriVert0_Y;
        VectorIntrinsic lBasisOriginZ = lTriVert0_Z;
        VectorIntrinsic lBasisX_X, lBasisX_Y, lBasisX_Z;
        CGS_SOA_NORMALIZE3(lBasisX_X, lBasisX_Y, lBasisX_Z, lEdge01_X, lEdge01_Y, lEdge01_Z)
        VectorIntrinsic lBasisY_X, lBasisY_Y, lBasisY_Z;
        CGS_SOA_NORMALIZED_CROSS(lBasisY_X, lBasisY_Y, lBasisY_Z, lBasisX_X, lBasisX_Y, lBasisX_Z, lTriangleNormal_X, lTriangleNormal_Y, lTriangleNormal_Z)

        VectorIntrinsic lfProjectPosOntoPlaneNormal, lfProjectTranslationOntoPlaneNormal;
        CGS_SOA_DOT3(lfProjectPosOntoPlaneNormal, lSpherePos_X, lSpherePos_Y, lSpherePos_Z, lTriangleNormal_X, lTriangleNormal_Y, lTriangleNormal_Z)
        CGS_SOA_DOT3(lfProjectTranslationOntoPlaneNormal, lSphereTranslation_X, lSphereTranslation_Y, lSphereTranslation_Z, lTriangleNormal_X, lTriangleNormal_Y, lTriangleNormal_Z)
        VectorIntrinsic lfProjectTranslationOntoPlaneNormalNegRecip = CgsNumeric::NewtonRaphsonReciprocal2(VecMult(VecGetNegOne(), lfProjectTranslationOntoPlaneNormal));

        // The times at which the sphere enters and leaves the slab of its radius around the plane.
        VectorIntrinsic lfPosPlaneOffset = VecSub(lfProjectPosOntoPlaneNormal, lfPlaneOffset);
        VectorIntrinsic lfFaceCollisionT0 = VecMult(VecSub(lfPosPlaneOffset, lfSphereRad), lfProjectTranslationOntoPlaneNormalNegRecip);
        VectorIntrinsic lfFaceCollisionT1 = VecMult(VecAdd(lfPosPlaneOffset, lfSphereRad), lfProjectTranslationOntoPlaneNormalNegRecip);
        VectorIntrinsic lfFaceCollisionTTemp = lfFaceCollisionT0;
        lfFaceCollisionT0 = VecMin(lfFaceCollisionT0, lfFaceCollisionT1);
        lfFaceCollisionT1 = VecMax(lfFaceCollisionTTemp, lfFaceCollisionT1);
        VectorIntrinsic lbMovingParallel = VecCompEqual(lfProjectTranslationOntoPlaneNormal, VecGetZero());
        VectorIntrinsic lfT0 = VecSelect(VecMax(lfFaceCollisionT0, VecGetZero()), VecGetZero(), lbMovingParallel);
        VectorIntrinsic lfT1 = VecSelect(VecMin(lfFaceCollisionT1, VecGetOne()), VecGetOne(), lbMovingParallel);
        VectorIntrinsic lbFailedParallel = VecAnd(VecCompGreaterEqual(VecAbs(lfPosPlaneOffset), lfSphereRad), lbMovingParallel);
        VectorIntrinsic lbFailedNoneParallel = VecAnd(VecOr(VecCompGreaterEqual(lfT0, VecGetOne()), VecCompLessEqual(lfT1, VecGetZero())),
                                                      VecNor(lbMovingParallel, lbMovingParallel));
        VectorIntrinsic lbFailed = VecOr(lbFailedParallel, lbFailedNoneParallel);

        // The triangle and the sphere's path in the plane.
        VectorIntrinsic l2DTriangleV0_X, l2DTriangleV0_Y, l2DTriangleV1_X, l2DTriangleV1_Y, l2DTriangleV2_X, l2DTriangleV2_Y;
        l2DTriangleV0_X = VecGetZero();
        l2DTriangleV0_Y = VecGetZero();
        Transform3DTo2DSOA(lBasisOriginX, lBasisOriginY, lBasisOriginZ, lBasisX_X, lBasisX_Y, lBasisX_Z, lBasisY_X, lBasisY_Y, lBasisY_Z, lTriVert1_X, lTriVert1_Y, lTriVert1_Z, l2DTriangleV1_X, l2DTriangleV1_Y);
        Transform3DTo2DSOA(lBasisOriginX, lBasisOriginY, lBasisOriginZ, lBasisX_X, lBasisX_Y, lBasisX_Z, lBasisY_X, lBasisY_Y, lBasisY_Z, lTriVert2_X, lTriVert2_Y, lTriVert2_Z, l2DTriangleV2_X, l2DTriangleV2_Y);

        VectorIntrinsic l2DEdge01_X = VecSub(l2DTriangleV1_X, l2DTriangleV0_X);
        VectorIntrinsic l2DEdge01_Y = VecSub(l2DTriangleV1_Y, l2DTriangleV0_Y);
        VectorIntrinsic l2DEdge12_X = VecSub(l2DTriangleV2_X, l2DTriangleV1_X);
        VectorIntrinsic l2DEdge12_Y = VecSub(l2DTriangleV2_Y, l2DTriangleV1_Y);
        VectorIntrinsic l2DEdge20_X = VecSub(l2DTriangleV0_X, l2DTriangleV2_X);
        VectorIntrinsic l2DEdge20_Y = VecSub(l2DTriangleV0_Y, l2DTriangleV2_Y);

        VectorIntrinsic l2DCirclePos_X, l2DCirclePos_Y, l2DCircleTranslation_X, l2DCircleTranslation_Y;
        Transform3DTo2DSOA(lBasisOriginX, lBasisOriginY, lBasisOriginZ, lBasisX_X, lBasisX_Y, lBasisX_Z, lBasisY_X, lBasisY_Y, lBasisY_Z, lSpherePos_X, lSpherePos_Y, lSpherePos_Z, l2DCirclePos_X, l2DCirclePos_Y);
        Transform3DVectorTo2DSOA(lBasisX_X, lBasisX_Y, lBasisX_Z, lBasisY_X, lBasisY_Y, lBasisY_Z, lSphereTranslation_X, lSphereTranslation_Y, lSphereTranslation_Z, l2DCircleTranslation_X, l2DCircleTranslation_Y);

        VectorIntrinsic l2DPointT0_X = VecAdd(l2DCirclePos_X, VecMult(l2DCircleTranslation_X, lfT0));
        VectorIntrinsic l2DPointT0_Y = VecAdd(l2DCirclePos_Y, VecMult(l2DCircleTranslation_Y, lfT0));

        VectorIntrinsic l2DEdge01Dir_X, l2DEdge01Dir_Y, l2DEdge12Dir_X, l2DEdge12Dir_Y, l2DEdge20Dir_X, l2DEdge20Dir_Y;
        VectorIntrinsic lf2DEdge01Magnitude, lf2DEdge12Magnitude, lf2DEdge20Magnitude;
        CGS_SOA_NORMALIZE2_LENGTH(l2DEdge01Dir_X, l2DEdge01Dir_Y, lf2DEdge01Magnitude, l2DEdge01_X, l2DEdge01_Y)
        CGS_SOA_NORMALIZE2_LENGTH(l2DEdge12Dir_X, l2DEdge12Dir_Y, lf2DEdge12Magnitude, l2DEdge12_X, l2DEdge12_Y)
        CGS_SOA_NORMALIZE2_LENGTH(l2DEdge20Dir_X, l2DEdge20Dir_Y, lf2DEdge20Magnitude, l2DEdge20_X, l2DEdge20_Y)

        // Where the sphere first touches the plane, it cuts the plane in a circle.
        VectorIntrinsic lSphereTransAtT0_X = VecMult(lfT0, lSphereTranslation_X);
        VectorIntrinsic lSphereTransAtT0_Y = VecMult(lfT0, lSphereTranslation_Y);
        VectorIntrinsic lSphereTransAtT0_Z = VecMult(lfT0, lSphereTranslation_Z);
        VectorIntrinsic lSpherePosAtT0_X = VecAdd(lSpherePos_X, lSphereTransAtT0_X);
        VectorIntrinsic lSpherePosAtT0_Y = VecAdd(lSpherePos_Y, lSphereTransAtT0_Y);
        VectorIntrinsic lSpherePosAtT0_Z = VecAdd(lSpherePos_Z, lSphereTransAtT0_Z);
        VectorIntrinsic lfDistanceAtT0, lfRadiusSquaredAtT0;
        CGS_SOA_DOT3(lfDistanceAtT0, lSpherePosAtT0_X, lSpherePosAtT0_Y, lSpherePosAtT0_Z, lTriangleNormal_X, lTriangleNormal_Y, lTriangleNormal_Z)
        lfDistanceAtT0 = VecSub(lfDistanceAtT0, lfPlaneOffset);
        lfRadiusSquaredAtT0 = VecSub(VecMult(lfSphereRad, lfSphereRad), VecMult(lfDistanceAtT0, lfDistanceAtT0));

        VectorIntrinsic l2DResultAtT0_X, l2DResultAtT0_Y;
        VectorIntrinsic lbResultValidAtT0 = Intersect2DCircleWithTriangleSOA(
            l2DPointT0_X, l2DPointT0_Y, lfRadiusSquaredAtT0,
            l2DTriangleV0_X, l2DTriangleV0_Y, l2DTriangleV1_X, l2DTriangleV1_Y, l2DTriangleV2_X, l2DTriangleV2_Y,
            l2DEdge01Dir_X, l2DEdge01Dir_Y, l2DEdge12Dir_X, l2DEdge12Dir_Y, l2DEdge20Dir_X, l2DEdge20Dir_Y,
            lf2DEdge01Magnitude, lf2DEdge12Magnitude, lf2DEdge20Magnitude, l2DResultAtT0_X, l2DResultAtT0_Y);

        // The later contacts with the edges and vertices.
        VectorIntrinsic lfVDotN = lfProjectTranslationOntoPlaneNormal;
        VectorIntrinsic lfPDotNMinusK = lfPosPlaneOffset;
        VectorIntrinsic lfR1 = VecMult(lfVDotN, lfVDotN);
        VectorIntrinsic lfR2 = VecMult(VecMult(VecGetTwo(), lfPDotNMinusK), lfVDotN);
        VectorIntrinsic lfR3 = VecSub(VecMult(lfPDotNMinusK, lfPDotNMinusK), VecMult(lfSphereRad, lfSphereRad));

        VectorIntrinsic lfEdge01T, lfEdge12T, lfEdge20T;
        VectorIntrinsic lEdge01P_X, lEdge01P_Y, lEdge12P_X, lEdge12P_Y, lEdge20P_X, lEdge20P_Y;
        VectorIntrinsic lbEdge01Mask, lbEdge12Mask, lbEdge20Mask;
        lbEdge01Mask = Intersect2DSweptCircleWithVertexAndEdgeSOA(
            l2DCirclePos_X, l2DCirclePos_Y, l2DCircleTranslation_X, l2DCircleTranslation_Y, lfR1, lfR2, lfR3,
            l2DTriangleV0_X, l2DTriangleV0_Y, l2DEdge01Dir_X, l2DEdge01Dir_Y, lf2DEdge01Magnitude, lfEdge01T, lEdge01P_X, lEdge01P_Y);
        lbEdge12Mask = Intersect2DSweptCircleWithVertexAndEdgeSOA(
            l2DCirclePos_X, l2DCirclePos_Y, l2DCircleTranslation_X, l2DCircleTranslation_Y, lfR1, lfR2, lfR3,
            l2DTriangleV1_X, l2DTriangleV1_Y, l2DEdge12Dir_X, l2DEdge12Dir_Y, lf2DEdge12Magnitude, lfEdge12T, lEdge12P_X, lEdge12P_Y);
        lbEdge20Mask = Intersect2DSweptCircleWithVertexAndEdgeSOA(
            l2DCirclePos_X, l2DCirclePos_Y, l2DCircleTranslation_X, l2DCircleTranslation_Y, lfR1, lfR2, lfR3,
            l2DTriangleV2_X, l2DTriangleV2_Y, l2DEdge20Dir_X, l2DEdge20Dir_Y, lf2DEdge20Magnitude, lfEdge20T, lEdge20P_X, lEdge20P_Y);

        lfEdge01T = VecSelect(VecGetTwo(), lfEdge01T, lbEdge01Mask);
        lfEdge12T = VecSelect(VecGetTwo(), lfEdge12T, lbEdge12Mask);
        lfEdge20T = VecSelect(VecGetTwo(), lfEdge20T, lbEdge20Mask);

        VectorIntrinsic lfEdgeResultT = lfEdge01T;
        VectorIntrinsic lfEdgeResultP_X = lEdge01P_X;
        VectorIntrinsic lfEdgeResultP_Y = lEdge01P_Y;

        VectorIntrinsic lbPickEdge12 = VecCompLessEqual(lfEdge12T, lfEdgeResultT);
        lfEdgeResultT = VecSelect(lfEdgeResultT, lfEdge12T, lbPickEdge12);
        lfEdgeResultP_X = VecSelect(lfEdgeResultP_X, lEdge12P_X, lbPickEdge12);
        lfEdgeResultP_Y = VecSelect(lfEdgeResultP_Y, lEdge12P_Y, lbPickEdge12);

        VectorIntrinsic lbPickEdge20 = VecCompLessEqual(lfEdge20T, lfEdgeResultT);
        lfEdgeResultT = VecSelect(lfEdgeResultT, lfEdge20T, lbPickEdge20);
        lfEdgeResultP_X = VecSelect(lfEdgeResultP_X, lEdge20P_X, lbPickEdge20);
        lfEdgeResultP_Y = VecSelect(lfEdgeResultP_Y, lEdge20P_Y, lbPickEdge20);

        VectorIntrinsic lfResultT = VecSelect(lfEdgeResultT, lfT0, lbResultValidAtT0);
        VectorIntrinsic lResultP_X = VecSelect(lfEdgeResultP_X, l2DResultAtT0_X, lbResultValidAtT0);
        VectorIntrinsic lResultP_Y = VecSelect(lfEdgeResultP_Y, l2DResultAtT0_Y, lbResultValidAtT0);

        VectorIntrinsic lbPassed = VecAnd(VecNor(lbFailed, lbFailed), VecOr(VecOr(VecOr(lbResultValidAtT0, lbEdge01Mask), lbEdge12Mask), lbEdge20Mask));

        VectorIntrinsic lOutTriangleNormal_X = lTriangleNormal_X;
        VectorIntrinsic lOutTriangleNormal_Y = lTriangleNormal_Y;
        VectorIntrinsic lOutTriangleNormal_Z = lTriangleNormal_Z;

        VectorIntrinsic lOutTriangleContactPoint_X, lOutTriangleContactPoint_Y, lOutTriangleContactPoint_Z, lOutTriangleContactTime;
        Transform2DTo3DSOA(lBasisOriginX, lBasisOriginY, lBasisOriginZ, lBasisX_X, lBasisX_Y, lBasisX_Z, lBasisY_X, lBasisY_Y, lBasisY_Z, lResultP_X, lResultP_Y, lOutTriangleContactPoint_X, lOutTriangleContactPoint_Y, lOutTriangleContactPoint_Z);
        lOutTriangleContactTime = lfResultT;

        VectorIntrinsic lSphereContactOffset_X, lSphereContactOffset_Y, lSphereContactOffset_Z;
        VectorIntrinsic lSphereNormalIfPenetration_X, lSphereNormalIfPenetration_Y, lSphereNormalIfPenetration_Z;
        VectorIntrinsic lSphereContactPointIfPenetration_X, lSphereContactPointIfPenetration_Y, lSphereContactPointIfPenetration_Z;
        lSphereContactOffset_X = VecSub(lOutTriangleContactPoint_X, lSpherePos_X);
        lSphereContactOffset_Y = VecSub(lOutTriangleContactPoint_Y, lSpherePos_Y);
        lSphereContactOffset_Z = VecSub(lOutTriangleContactPoint_Z, lSpherePos_Z);
        CGS_SOA_NORMALIZE3(lSphereNormalIfPenetration_X, lSphereNormalIfPenetration_Y, lSphereNormalIfPenetration_Z, lSphereContactOffset_X, lSphereContactOffset_Y, lSphereContactOffset_Z)
        lSphereContactPointIfPenetration_X = VecAdd(lSpherePos_X, VecMult(lSphereNormalIfPenetration_X, lfSphereRad));
        lSphereContactPointIfPenetration_Y = VecAdd(lSpherePos_Y, VecMult(lSphereNormalIfPenetration_Y, lfSphereRad));
        lSphereContactPointIfPenetration_Z = VecAdd(lSpherePos_Z, VecMult(lSphereNormalIfPenetration_Z, lfSphereRad));

        VectorIntrinsic lSphereNormalIfFuture_X, lSphereNormalIfFuture_Y, lSphereNormalIfFuture_Z;
        VectorIntrinsic lSphereContactPointIfFuture_X, lSphereContactPointIfFuture_Y, lSphereContactPointIfFuture_Z;
        lSphereContactPointIfFuture_X = VecNegMultSub(lSphereTranslation_X, lfResultT, lOutTriangleContactPoint_X);
        lSphereContactPointIfFuture_Y = VecNegMultSub(lSphereTranslation_Y, lfResultT, lOutTriangleContactPoint_Y);
        lSphereContactPointIfFuture_Z = VecNegMultSub(lSphereTranslation_Z, lfResultT, lOutTriangleContactPoint_Z);
        lSphereContactOffset_X = VecSub(lSphereContactPointIfFuture_X, lSpherePos_X);
        lSphereContactOffset_Y = VecSub(lSphereContactPointIfFuture_Y, lSpherePos_Y);
        lSphereContactOffset_Z = VecSub(lSphereContactPointIfFuture_Z, lSpherePos_Z);
        CGS_SOA_NORMALIZE3(lSphereNormalIfFuture_X, lSphereNormalIfFuture_Y, lSphereNormalIfFuture_Z, lSphereContactOffset_X, lSphereContactOffset_Y, lSphereContactOffset_Z)

        VectorIntrinsic lOutSphereNormal_X, lOutSphereNormal_Y, lOutSphereNormal_Z, lOutSphereContactTime;
        VectorIntrinsic lOutSphereContactPoint_X, lOutSphereContactPoint_Y, lOutSphereContactPoint_Z;
        lOutSphereNormal_X = VecSelect(lSphereNormalIfFuture_X, lSphereNormalIfPenetration_X, lbResultValidAtT0);
        lOutSphereNormal_Y = VecSelect(lSphereNormalIfFuture_Y, lSphereNormalIfPenetration_Y, lbResultValidAtT0);
        lOutSphereNormal_Z = VecSelect(lSphereNormalIfFuture_Z, lSphereNormalIfPenetration_Z, lbResultValidAtT0);
        lOutSphereContactPoint_X = VecSelect(lSphereContactPointIfFuture_X, lSphereContactPointIfPenetration_X, lbResultValidAtT0);
        lOutSphereContactPoint_Y = VecSelect(lSphereContactPointIfFuture_Y, lSphereContactPointIfPenetration_Y, lbResultValidAtT0);
        lOutSphereContactPoint_Z = VecSelect(lSphereContactPointIfFuture_Z, lSphereContactPointIfPenetration_Z, lbResultValidAtT0);
        lOutSphereContactTime = lfResultT;

        VectorIntrinsic lSphereNormalDotTriNormal;
        CGS_SOA_DOT3(lSphereNormalDotTriNormal, lOutSphereNormal_X, lOutSphereNormal_Y, lOutSphereNormal_Z, lOutTriangleNormal_X, lOutTriangleNormal_Y, lOutTriangleNormal_Z)
        VectorIntrinsic lCorrectNormal = VecCompLessThan(lSphereNormalDotTriNormal, VecGetZero());

        CGS_SOA_TRANSPOSE4(lContactNormal0.mV, lContactNormal1.mV, lContactNormal2.mV, lContactNormal3.mV, lOutSphereNormal_X, lOutSphereNormal_Y, lOutSphereNormal_Z, lOutSphereNormal_Z)
        CGS_SOA_TRANSPOSE4(lTriangleNormal0.mV, lTriangleNormal1.mV, lTriangleNormal2.mV, lTriangleNormal3.mV, lOutTriangleNormal_X, lOutTriangleNormal_Y, lOutTriangleNormal_Z, lOutTriangleNormal_Z)
        CGS_SOA_TRANSPOSE4(lSphereContactPoint0.mV, lSphereContactPoint1.mV, lSphereContactPoint2.mV, lSphereContactPoint3.mV, lOutSphereContactPoint_X, lOutSphereContactPoint_Y, lOutSphereContactPoint_Z, lOutSphereContactTime)
        CGS_SOA_TRANSPOSE4(lTriangleContactPoint0.mV, lTriangleContactPoint1.mV, lTriangleContactPoint2.mV, lTriangleContactPoint3.mV, lOutTriangleContactPoint_X, lOutTriangleContactPoint_Y, lOutTriangleContactPoint_Z, lOutTriangleContactTime)

        Triangle4::Mask4 lResult = Triangle4::Mask4(VecAnd(VecAnd(lCorrectNormal, lbPassed), lTriangles.mValidMasks.mV));
        return lResult;
    }
}

namespace CgsGeometric
{
    // DWARF CgsTriangleSphere.cpp:960, expanded into Intersect2DCircleWithTriangle (ARTIST 0x8283DAA8..0x8283DB44).
    inline const rw::math::vpu::MaskScalar Is2DPointInTriangle(Vector2 lPoint, Vector2 lVert0, Vector2 lVert1, Vector2 lVert2,
                                                               Vector2 lEdge01, Vector2 lEdge12, Vector2 lEdge20)
    {
        using rw::math::vpu::GetVecFloat_Zero;

        const Vector2 lPV0 = lVert0 - lPoint;
        const Vector2 lPV1 = lVert1 - lPoint;
        const Vector2 lPV2 = lVert2 - lPoint;

        const VecFloat lCross0 = lEdge01.X() * lPV0.Y() - lEdge01.Y() * lPV0.X();
        const VecFloat lCross1 = lEdge12.X() * lPV1.Y() - lEdge12.Y() * lPV1.X();
        const VecFloat lCross2 = lEdge20.X() * lPV2.Y() - lEdge20.Y() * lPV2.X();

        return And(And(CompGreaterEqual(lCross0, GetVecFloat_Zero()), CompGreaterEqual(lCross1, GetVecFloat_Zero())),
                   CompGreaterEqual(lCross2, GetVecFloat_Zero()));
    }

    // ARTIST 0x8283DAA8, DWARF CgsTriangleSphere.cpp:996: the point of the triangle nearest to the circle's centre, when it is inside it.
    const rw::math::vpu::MaskScalar Intersect2DCircleWithTriangle(Vector2 lCentre, VecFloat lRadiusSquared, Vector2 lVert0, Vector2 lVert1, Vector2 lVert2, Vector2 lEdge01Dir, Vector2 lEdge12Dir, Vector2 lEdge20Dir, VecFloat lfEdge01Magnitude, VecFloat lfEdge12Magnitude, VecFloat lfEdge20Magnitude, Vector2& lIntersectPoint)
    {
        using rw::math::vpu::GetVecFloat_Zero;
        using rw::math::vpu::MaskScalar;

        const MaskScalar lResultInitalPointCentre = Is2DPointInTriangle(lCentre, lVert0, lVert1, lVert2, lEdge01Dir, lEdge12Dir, lEdge20Dir);

        const Vector2 lV0P = lCentre - lVert0;
        const Vector2 lV1P = lCentre - lVert1;
        const Vector2 lV2P = lCentre - lVert2;

        const VecFloat lV0P_Dot_E01 = Dot(lV0P, lEdge01Dir);
        const VecFloat lV1P_Dot_E12 = Dot(lV1P, lEdge12Dir);
        const VecFloat lV2P_Dot_E20 = Dot(lV2P, lEdge20Dir);

        const MaskScalar lTestVertex0 = CompLessEqual(lV0P_Dot_E01, GetVecFloat_Zero());
        const MaskScalar lTestVertex1 = CompLessEqual(lV1P_Dot_E12, GetVecFloat_Zero());
        const MaskScalar lTestVertex2 = CompLessEqual(lV2P_Dot_E20, GetVecFloat_Zero());

        const MaskScalar lEdgeFails01 = CompGreaterEqual(lV0P_Dot_E01, lfEdge01Magnitude);
        const MaskScalar lEdgeFails12 = CompGreaterEqual(lV1P_Dot_E12, lfEdge12Magnitude);
        const MaskScalar lEdgeFails20 = CompGreaterEqual(lV2P_Dot_E20, lfEdge20Magnitude);

        const MaskScalar lTestEdge01 = Not(Or(lTestVertex0, lEdgeFails01));
        const MaskScalar lTestEdge12 = Not(Or(lTestVertex1, lEdgeFails12));
        const MaskScalar lTestEdge20 = Not(Or(lTestVertex2, lEdgeFails20));

        MaskScalar lPass;
        MaskScalar lOverallPass;
        lOverallPass.SetFalse();
        VecFloat lCurrRadiusSq = lRadiusSquared;
        Vector2 lOverallPoint = lCentre;

        const VecFloat lVertex0DistSq = MagnitudeSquared(lV0P);
        const VecFloat lVertex1DistSq = MagnitudeSquared(lV1P);
        const VecFloat lVertex2DistSq = MagnitudeSquared(lV2P);

        lPass = And(CompLessEqual(lVertex0DistSq, lCurrRadiusSq), lTestVertex0);
        lOverallPass = Or(lOverallPass, lPass);
        lCurrRadiusSq = Select(lPass, lVertex0DistSq, lCurrRadiusSq);
        lOverallPoint = Select(lPass, lVert0, lOverallPoint);

        lPass = And(CompLessEqual(lVertex1DistSq, lCurrRadiusSq), lTestVertex1);
        lOverallPass = Or(lOverallPass, lPass);
        lCurrRadiusSq = Select(lPass, lVertex1DistSq, lCurrRadiusSq);
        lOverallPoint = Select(lPass, lVert1, lOverallPoint);

        lPass = And(CompLessEqual(lVertex2DistSq, lCurrRadiusSq), lTestVertex2);
        lOverallPass = Or(lOverallPass, lPass);
        lCurrRadiusSq = Select(lPass, lVertex2DistSq, lCurrRadiusSq);
        lOverallPoint = Select(lPass, lVert2, lOverallPoint);

        const Vector2 lEdge01Point = lEdge01Dir * lV0P_Dot_E01;
        const Vector2 lEdge12Point = lEdge12Dir * lV1P_Dot_E12;
        const Vector2 lEdge20Point = lEdge20Dir * lV2P_Dot_E20;
        const VecFloat lEdge01DistSq = MagnitudeSquared(lV0P - lEdge01Point);
        const VecFloat lEdge12DistSq = MagnitudeSquared(lV1P - lEdge12Point);
        const VecFloat lEdge20DistSq = MagnitudeSquared(lV2P - lEdge20Point);

        lPass = And(CompLessEqual(lEdge01DistSq, lCurrRadiusSq), lTestEdge01);
        lOverallPass = Or(lOverallPass, lPass);
        lCurrRadiusSq = Select(lPass, lEdge01DistSq, lCurrRadiusSq);
        lOverallPoint = Select(lPass, lEdge01Point + lVert0, lOverallPoint);

        lPass = And(CompLessEqual(lEdge12DistSq, lCurrRadiusSq), lTestEdge12);
        lOverallPass = Or(lOverallPass, lPass);
        lCurrRadiusSq = Select(lPass, lEdge12DistSq, lCurrRadiusSq);
        lOverallPoint = Select(lPass, lEdge12Point + lVert1, lOverallPoint);

        lPass = And(CompLessEqual(lEdge20DistSq, lCurrRadiusSq), lTestEdge20);
        lOverallPass = Or(lOverallPass, lPass);
        lCurrRadiusSq = Select(lPass, lEdge20DistSq, lCurrRadiusSq);
        lOverallPoint = Select(lPass, lEdge20Point + lVert2, lOverallPoint);

        lOverallPass = Or(lOverallPass, lResultInitalPointCentre);
        lOverallPoint = Select(lResultInitalPointCentre, lCentre, lOverallPoint);

        lIntersectPoint = lOverallPoint;
        return lOverallPass;
    }

    // DWARF CgsTriangleSphere.cpp:1107 / :1124 / :1141: into and out of the triangle's plane basis.
    inline const Vector2 Transform3DTo2D(Vector3 lBasisOrigin, Vector3 lBasisX, Vector3 lBasisY, Vector3 lPoint)
    {
        const Vector3 lOffset = lPoint - lBasisOrigin;
        return Vector2(Dot(lOffset, lBasisX), Dot(lOffset, lBasisY));
    }

    inline const Vector2 Transform3DVectorTo2D(Vector3 lBasisX, Vector3 lBasisY, Vector3 lVector)
    {
        return Vector2(Dot(lVector, lBasisX), Dot(lVector, lBasisY));
    }

    inline const Vector3 Transform2DTo3D(Vector3 lBasisOrigin, Vector3 lBasisX, Vector3 lBasisY, Vector2 lPoint)
    {
        return lBasisX * lPoint.X() + lBasisY * lPoint.Y() + lBasisOrigin;
    }

    // DWARF CgsTriangleSphere.cpp:1170: when a moving circle meets a point. __forceinline: ARTIST expands all six uses and holds no copy.
    __forceinline const rw::math::vpu::MaskScalar SolveSweptCircleEquation(Vector2 lP, Vector2 lV, VecFloat lfR1, VecFloat lfR2, VecFloat lfR3,
                                                                          VecFloat& lfOutT0, VecFloat& lfOutT1)
    {
        const VecFloat lfA = Dot(lV, lV) + lfR1;
        const VecFloat lfB = rw::math::vpu::GetVecFloat_Two() * Dot(lP, lV) + lfR2;
        const VecFloat lfC = Dot(lP, lP) + lfR3;
        return CgsNumeric::SolveQuadratic(lfA, lfB, lfC, lfOutT0, lfOutT1);
    }

    // DWARF CgsTriangleSphere.cpp:1190.
    inline const rw::math::vpu::MaskScalar IsBetween0And1(VecFloat lValue)
    {
        return And(CompGreaterEqual(lValue, rw::math::vpu::GetVecFloat_Zero()), CompLessEqual(lValue, rw::math::vpu::GetVecFloat_One()));
    }

    // DWARF CgsTriangleSphere.cpp:1219: the earliest contact of a moving circle with a vertex or with the edge that starts there.
    // __forceinline: ARTIST expands all three uses (0x8283E640..0x8283EDC8) and holds no copy.
    __forceinline const rw::math::vpu::MaskScalar Intersect2DSweptCircleWithVertexAndEdge(Vector2 lCirclePos, Vector2 lCircleTranslation,
                                                                                         VecFloat lfR1, VecFloat lfR2, VecFloat lfR3,
                                                                                         Vector2 lVertex, Vector2 lEdgeDir, VecFloat lEdgeMagnitude,
                                                                                         VecFloat& lfOutT, Vector2& lOutPosition)
    {
        using rw::math::vpu::GetVecFloat_Two;
        using rw::math::vpu::GetVecFloat_Zero;
        using rw::math::vpu::MaskScalar;

        const Vector2 lOffset = lCirclePos - lVertex;
        VecFloat lVertexSolution0, lVertexSolution1, lVertexSolution, lEdgeSolution0, lEdgeSolution1, lEdgeSolution, lTemp;

        MaskScalar lGotVertexSolution = SolveSweptCircleEquation(lOffset, lCircleTranslation, lfR1, lfR2, lfR3, lVertexSolution0, lVertexSolution1);
        lVertexSolution = Min(lVertexSolution0, lVertexSolution1);
        lGotVertexSolution = And(lGotVertexSolution, IsBetween0And1(lVertexSolution));

        // The edge: the same equation without the motion along it.
        MaskScalar lGotEdgeSolution = SolveSweptCircleEquation(lOffset - lEdgeDir * Dot(lOffset, lEdgeDir),
                                                               lCircleTranslation - lEdgeDir * Dot(lCircleTranslation, lEdgeDir),
                                                               lfR1, lfR2, lfR3, lEdgeSolution0, lEdgeSolution1);
        lEdgeSolution = Min(lEdgeSolution0, lEdgeSolution1);
        lGotEdgeSolution = And(lGotEdgeSolution, IsBetween0And1(lEdgeSolution));

        const Vector2 lEdgeSolutionOffset = lOffset + lCircleTranslation * lEdgeSolution;
        const VecFloat lEdgeSolutionParam = Dot(lEdgeSolutionOffset, lEdgeDir);
        const Vector2 lEdgeSolutionPoint = lVertex + lEdgeDir * lEdgeSolutionParam;

        const MaskScalar lEdgeSolutionIR = And(CompGreaterEqual(lEdgeSolutionParam, GetVecFloat_Zero()), CompLessEqual(lEdgeSolutionParam, lEdgeMagnitude));
        lGotEdgeSolution = And(lGotEdgeSolution, lEdgeSolutionIR);

        lVertexSolution = Select(lGotVertexSolution, lVertexSolution, GetVecFloat_Two());
        lEdgeSolution = Select(lGotEdgeSolution, lEdgeSolution, GetVecFloat_Two());

        const MaskScalar lPickVertex = CompLessEqual(lVertexSolution, lEdgeSolution);
        lfOutT = Select(lPickVertex, lVertexSolution, lEdgeSolution);
        lOutPosition = Select(lPickVertex, lVertex, lEdgeSolutionPoint);

        return Or(lGotVertexSolution, lGotEdgeSolution);
    }

    // ARTIST 0x8283DD00, DWARF CgsTriangleSphere.cpp:1288.
    const rw::math::vpu::MaskScalar IntersectTriangleSweptSphere(const SweptSphere& lSphere,
                                                                 const Triangle&    lTriangle,
                                                                 Vector3&           lOutContactNormal,
                                                                 Vector3&           lOutTriangleNormal,
                                                                 Vector3Plus&       lOutSphereContactPoint,
                                                                 Vector3Plus&       lOutTriangleContactPoint)
    {
        using rw::math::vpu::GetVecFloat_One;
        using rw::math::vpu::GetVecFloat_Two;
        using rw::math::vpu::GetVecFloat_Zero;
        using rw::math::vpu::MaskScalar;

        const Vector3 lTriVert0 = lTriangle.Get(0);
        const Vector3 lTriVert1 = lTriangle.Get(1);
        const Vector3 lTriVert2 = lTriangle.Get(2);
        const Vector3 lSpherePos = lSphere.GetPosition();
        const VecFloat lSphereRad = lSphere.GetRadius();
        const Vector3 lSphereDir = lSphere.GetDirection();
        const VecFloat lSphereLength = lSphere.GetLength();
        const Vector3 lSphereTranslation = lSphereDir * lSphereLength;
        CGS_ASSERT_AT(IsValid(lTriVert0), "IsValid(lTriVert0)", CGS_ARTIST_CGSTRIANGLESPHERE_FILE, 1301);
        CGS_ASSERT_AT(IsValid(lTriVert1), "IsValid(lTriVert1)", CGS_ARTIST_CGSTRIANGLESPHERE_FILE, 1302);
        CGS_ASSERT_AT(IsValid(lTriVert2), "IsValid(lTriVert2)", CGS_ARTIST_CGSTRIANGLESPHERE_FILE, 1303);
        CGS_ASSERT_AT(IsValid(lSpherePos), "IsValid(lSpherePos)", CGS_ARTIST_CGSTRIANGLESPHERE_FILE, 1304);
        CGS_ASSERT_AT(IsValid(lSphereRad), "IsValid(lSphereRad)", CGS_ARTIST_CGSTRIANGLESPHERE_FILE, 1305);
        CGS_ASSERT_AT(IsValid(lSphereDir), "IsValid(lSphereDir)", CGS_ARTIST_CGSTRIANGLESPHERE_FILE, 1306);
        CGS_ASSERT_AT(IsValid(lSphereLength), "IsValid(lSphereLength)", CGS_ARTIST_CGSTRIANGLESPHERE_FILE, 1307);
        CGS_ASSERT_AT(IsValid(lSphereTranslation), "IsValid(lSphereTranslation)", CGS_ARTIST_CGSTRIANGLESPHERE_FILE, 1308);

        const Vector3 lEdge01 = lTriangle.CalcEdge01();
        const Vector3 lEdge12 = lTriangle.CalcEdge12();
        CGS_ASSERT_AT(IsValid(lEdge01), "IsValid(lEdge01)", CGS_ARTIST_CGSTRIANGLESPHERE_FILE, 1313);
        CGS_ASSERT_AT(IsValid(lEdge12), "IsValid(lEdge12)", CGS_ARTIST_CGSTRIANGLESPHERE_FILE, 1314);

        const Vector3 lTriangleNormal = Normalize(Cross(lEdge01, lEdge12));
        CGS_ASSERT_AT(IsValid(lTriangleNormal), "IsValid(lTriangleNormal)", CGS_ARTIST_CGSTRIANGLESPHERE_FILE, 1318);

        const VecFloat lfPlaneOffset = Dot(lTriangleNormal, lTriVert0);
        CGS_ASSERT_AT(IsValid(lfPlaneOffset), "IsValid(lfPlaneOffset)", CGS_ARTIST_CGSTRIANGLESPHERE_FILE, 1322);

        // The plane's basis: its origin is vertex 0 and its X axis runs along the first edge.
        const Vector3 lBasisOrigin = lTriVert0;
        const Vector3 lBasisX = Normalize(lEdge01);
        const Vector3 lBasisY = Normalize(Cross(lBasisX, lTriangleNormal));

        const VecFloat lProjectPosOntoPlaneNormal = Dot(lSpherePos, lTriangleNormal);
        const VecFloat lProjectDirOntoPlaneNormal = Dot(lSphereDir, lTriangleNormal);
        const VecFloat lProjectTranslationOntoPlaneNormal = Dot(lSphereTranslation, lTriangleNormal);

        // The times at which the sphere enters and leaves the slab of its radius around the plane.
        const VecFloat lPosPlaneOffset = lProjectPosOntoPlaneNormal - lfPlaneOffset;
        VecFloat lFaceCollisionT0 = (lPosPlaneOffset - lSphereRad) / -lProjectTranslationOntoPlaneNormal;
        VecFloat lFaceCollisionT1 = (lPosPlaneOffset + lSphereRad) / -lProjectTranslationOntoPlaneNormal;
        const VecFloat lFaceCollisionTTemp = lFaceCollisionT0;
        lFaceCollisionT0 = Min(lFaceCollisionT0, lFaceCollisionT1);
        lFaceCollisionT1 = Max(lFaceCollisionTTemp, lFaceCollisionT1);

        const MaskScalar lMovingParallel = CompEqual(lProjectTranslationOntoPlaneNormal, GetVecFloat_Zero());

        const VecFloat lT0 = Select(lMovingParallel, GetVecFloat_Zero(), Max(lFaceCollisionT0, GetVecFloat_Zero()));
        const VecFloat lT1 = Select(lMovingParallel, GetVecFloat_One(), Min(lFaceCollisionT1, GetVecFloat_One()));

        const MaskScalar lFailedParallel = And(CompGreaterEqual(Abs(lPosPlaneOffset), lSphereRad), lMovingParallel);
        const MaskScalar lFailedNoneParallel = And(Or(CompGreaterEqual(lT0, GetVecFloat_One()), CompLessEqual(lT1, GetVecFloat_Zero())), Not(lMovingParallel));
        const MaskScalar lFailed = Or(lFailedParallel, lFailedNoneParallel);

        // The triangle and the sphere's path in the plane.
        const Vector2 l2DTriangleV0 = rw::math::vpu::GetVector2_Zero();
        const Vector2 l2DTriangleV1 = Transform3DTo2D(lBasisOrigin, lBasisX, lBasisY, lTriVert1);
        const Vector2 l2DTriangleV2 = Transform3DTo2D(lBasisOrigin, lBasisX, lBasisY, lTriVert2);
        const Vector2 l2DEdge01 = l2DTriangleV1 - l2DTriangleV0;
        const Vector2 l2DEdge12 = l2DTriangleV2 - l2DTriangleV1;
        const Vector2 l2DEdge20 = l2DTriangleV0 - l2DTriangleV2;
        const Vector2 l2DPointT0 = Transform3DTo2D(lBasisOrigin, lBasisX, lBasisY, lSpherePos + lSphereTranslation * lT0);
        const Vector2 l2DPointT1 = Transform3DTo2D(lBasisOrigin, lBasisX, lBasisY, lSpherePos + lSphereTranslation * lT1);
        const Vector2 l2DCirclePos = Transform3DTo2D(lBasisOrigin, lBasisX, lBasisY, lSpherePos);
        const Vector2 l2DTranslation = Transform3DVectorTo2D(lBasisX, lBasisY, lSphereTranslation);

        Vector2 l2DEdge01Dir, l2DEdge12Dir, l2DEdge20Dir;
        const VecFloat l2DEdge01Magnitude = NormalizeReturnMagnitude(l2DEdge01, l2DEdge01Dir);
        const VecFloat l2DEdge12Magnitude = NormalizeReturnMagnitude(l2DEdge12, l2DEdge12Dir);
        const VecFloat l2DEdge20Magnitude = NormalizeReturnMagnitude(l2DEdge20, l2DEdge20Dir);

        // Where the sphere first touches the plane, it cuts the plane in a circle.
        const VecFloat lDistanceAtT0 = Dot(lSpherePos + lSphereTranslation * lT0, lTriangleNormal) - lfPlaneOffset;
        const VecFloat lRadiusSquaredAtT0 = lSphereRad * lSphereRad - lDistanceAtT0 * lDistanceAtT0;

        Vector2 l2DResultAtT0;
        const MaskScalar lResultValidAtT0 = Intersect2DCircleWithTriangle(l2DPointT0, lRadiusSquaredAtT0, l2DTriangleV0, l2DTriangleV1, l2DTriangleV2,
                                                                          l2DEdge01Dir, l2DEdge12Dir, l2DEdge20Dir,
                                                                          l2DEdge01Magnitude, l2DEdge12Magnitude, l2DEdge20Magnitude, l2DResultAtT0);

        // The later contacts with the edges and vertices.
        // DWARF :1480 / :1481. V . N and P . N - K, worked out again: the compiler joins them with the values above, but ARTIST's
        // registers (0x8283DD00) only follow with the products written here.
        const VecFloat lfVDotN = Dot(lSphereTranslation, lTriangleNormal);
        const VecFloat lfPDotNMinusK = Dot(lSpherePos, lTriangleNormal) - lfPlaneOffset;
        const VecFloat lfR1 = lfVDotN * lfVDotN;
        const VecFloat lfR2 = GetVecFloat_Two() * lfPDotNMinusK * lfVDotN;
        const VecFloat lfR3 = lfPDotNMinusK * lfPDotNMinusK - lSphereRad * lSphereRad;

        VecFloat lfEdge01T, lfEdge12T, lfEdge20T;
        Vector2 lEdge01P, lEdge12P, lEdge20P;
        const MaskScalar lEdge01Mask = Intersect2DSweptCircleWithVertexAndEdge(l2DCirclePos, l2DTranslation, lfR1, lfR2, lfR3, l2DTriangleV0, l2DEdge01Dir,
                                                                               l2DEdge01Magnitude, lfEdge01T, lEdge01P);
        const MaskScalar lEdge12Mask = Intersect2DSweptCircleWithVertexAndEdge(l2DCirclePos, l2DTranslation, lfR1, lfR2, lfR3, l2DTriangleV1, l2DEdge12Dir,
                                                                               l2DEdge12Magnitude, lfEdge12T, lEdge12P);
        const MaskScalar lEdge20Mask = Intersect2DSweptCircleWithVertexAndEdge(l2DCirclePos, l2DTranslation, lfR1, lfR2, lfR3, l2DTriangleV2, l2DEdge20Dir,
                                                                               l2DEdge20Magnitude, lfEdge20T, lEdge20P);

        lfEdge01T = Select(lEdge01Mask, lfEdge01T, GetVecFloat_Two());
        lfEdge12T = Select(lEdge12Mask, lfEdge12T, GetVecFloat_Two());
        lfEdge20T = Select(lEdge20Mask, lfEdge20T, GetVecFloat_Two());

        VecFloat lfEdgeResultT = lfEdge01T;
        Vector2 lEdgeResultP = lEdge01P;

        const MaskScalar lPickEdge12 = CompLessEqual(lfEdge12T, lfEdgeResultT);
        lfEdgeResultT = Select(lPickEdge12, lfEdge12T, lfEdgeResultT);
        lEdgeResultP = Select(lPickEdge12, lEdge12P, lEdgeResultP);

        const MaskScalar lPickEdge20 = CompLessEqual(lfEdge20T, lfEdgeResultT);
        lfEdgeResultT = Select(lPickEdge20, lfEdge20T, lfEdgeResultT);
        lEdgeResultP = Select(lPickEdge20, lEdge20P, lEdgeResultP);

        const VecFloat lResultT = Select(lResultValidAtT0, lT0, lfEdgeResultT);
        const Vector2 lResultP = Select(lResultValidAtT0, l2DResultAtT0, lEdgeResultP);

        const MaskScalar lPassed = And(Not(lFailed), Or(Or(Or(lResultValidAtT0, lEdge01Mask), lEdge12Mask), lEdge20Mask));

        lOutTriangleNormal = lTriangleNormal;
        lOutTriangleContactPoint.SetVector3(Transform2DTo3D(lBasisOrigin, lBasisX, lBasisY, lResultP));

        const Vector3 lSphereNormalIfPenetration = Normalize(lOutTriangleContactPoint.GetVector3() - lSpherePos);
        const Vector3 lSphereContactPointIfPenetration = lSpherePos + lSphereNormalIfPenetration * lSphereRad;

        const Vector3 lSphereContactPointIfFuture = lOutTriangleContactPoint.GetVector3() - lSphereTranslation * lResultT;
        const Vector3 lSphereNormalIfFuture = Normalize(lSphereContactPointIfFuture - lSpherePos);

        lOutContactNormal = Select(lResultValidAtT0, lSphereNormalIfPenetration, lSphereNormalIfFuture);
        lOutSphereContactPoint.SetVector3(Select(lResultValidAtT0, lSphereContactPointIfPenetration, lSphereContactPointIfFuture));
        lOutTriangleContactPoint.SetPlus(lResultT);
        lOutSphereContactPoint.SetPlus(lResultT);

        return lPassed;
    }
    // ARTIST 0x8283FD50, DWARF CgsTriangleSphere.cpp:2631: the sphere against four triangles, one lane each (all ones where they touch).
    rw::math::vpu::VectorIntrinsic TestSphereTriangle4SOA(
        const Sphere& lSphere,
        rw::math::vpu::VectorIntrinsicInParam lVertex0X, rw::math::vpu::VectorIntrinsicInParam lVertex0Y, rw::math::vpu::VectorIntrinsicInParam lVertex0Z,
        rw::math::vpu::VectorIntrinsicInParam lVertex1X, rw::math::vpu::VectorIntrinsicInParam lVertex1Y, rw::math::vpu::VectorIntrinsicInParam lVertex1Z,
        rw::math::vpu::VectorIntrinsicInParam lVertex2X, rw::math::vpu::VectorIntrinsicInParam lVertex2Y, rw::math::vpu::VectorIntrinsicInParam lVertex2Z)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lTriangleNormalX, lTriangleNormalY, lTriangleNormalZ;
        VectorIntrinsic lEdge01X = VecSub(lVertex1X, lVertex0X);
        VectorIntrinsic lEdge01Y = VecSub(lVertex1Y, lVertex0Y);
        VectorIntrinsic lEdge01Z = VecSub(lVertex1Z, lVertex0Z);
        VectorIntrinsic lEdge12X = VecSub(lVertex2X, lVertex1X);
        VectorIntrinsic lEdge12Y = VecSub(lVertex2Y, lVertex1Y);
        VectorIntrinsic lEdge12Z = VecSub(lVertex2Z, lVertex1Z);
        {
            VectorIntrinsic lCrossX0, lCrossY0, lCrossZ0, lCrossX, lCrossY, lCrossZ;
            lCrossX0 = VecMult(lEdge01Y, lEdge12Z);
            lCrossY0 = VecMult(lEdge01Z, lEdge12X);
            lCrossZ0 = VecMult(lEdge01X, lEdge12Y);
            lCrossX = VecNegMultSub(lEdge01Z, lEdge12Y, lCrossX0);
            lCrossY = VecNegMultSub(lEdge01X, lEdge12Z, lCrossY0);
            lCrossZ = VecNegMultSub(lEdge01Y, lEdge12X, lCrossZ0);

            VectorIntrinsic lMagSq, lInvSqrt;
            {
                VectorIntrinsic lDP0 = VecMult(lCrossX, lCrossX);
                VectorIntrinsic lDP1 = VecMultAdd(lCrossY, lCrossY, lDP0);
                lMagSq = VecMultAdd(lCrossZ, lCrossZ, lDP1);
            }
            lInvSqrt = CgsNumeric::NewtonRaphsonInvSqrt(lMagSq);
            lTriangleNormalX = VecMult(lCrossX, lInvSqrt);
            lTriangleNormalY = VecMult(lCrossY, lInvSqrt);
            lTriangleNormalZ = VecMult(lCrossZ, lInvSqrt);
        }

        VectorIntrinsic lSphereVector = lSphere.mData.mV;
        VectorIntrinsic lSphereX = VecSplat_Word<0>(lSphereVector);
        VectorIntrinsic lSphereY = VecSplat_Word<1>(lSphereVector);
        VectorIntrinsic lSphereZ = VecSplat_Word<2>(lSphereVector);
        VectorIntrinsic lSphereRad = VecSplat_Word<3>(lSphereVector);

        VectorIntrinsic lVc0X = VecSub(lVertex0X, lSphereX);
        VectorIntrinsic lVc0Y = VecSub(lVertex0Y, lSphereY);
        VectorIntrinsic lVc0Z = VecSub(lVertex0Z, lSphereZ);
        VectorIntrinsic lVc1X = VecSub(lVertex1X, lSphereX);
        VectorIntrinsic lVc1Y = VecSub(lVertex1Y, lSphereY);
        VectorIntrinsic lVc1Z = VecSub(lVertex1Z, lSphereZ);
        VectorIntrinsic lVc2X = VecSub(lVertex2X, lSphereX);
        VectorIntrinsic lVc2Y = VecSub(lVertex2Y, lSphereY);
        VectorIntrinsic lVc2Z = VecSub(lVertex2Z, lSphereZ);

        VectorIntrinsic lrSphereRadiusSquared = VecMult(lSphereRad, lSphereRad);

        // Outside when the plane is further away than the radius.
        VectorIntrinsic lrDistToPlane;
        {
            VectorIntrinsic lDP0 = VecMult(lVc0X, lTriangleNormalX);
            VectorIntrinsic lDP1 = VecMultAdd(lVc0Y, lTriangleNormalY, lDP0);
            lrDistToPlane = VecMultAdd(lVc0Z, lTriangleNormalZ, lDP1);
        }
        VectorIntrinsic lrDistToPlaneSq = VecMult(lrDistToPlane, lrDistToPlane);
        VectorIntrinsic lDistanceFailed = VecCompGreaterThan(lrDistToPlaneSq, lrSphereRadiusSquared);

        // Inside when any vertex is within the radius.
        VectorIntrinsic lrAA, lrBB, lrCC;
        {
            VectorIntrinsic lDP0 = VecMult(lVc0X, lVc0X);
            VectorIntrinsic lDP1 = VecMultAdd(lVc0Y, lVc0Y, lDP0);
            lrAA = VecMultAdd(lVc0Z, lVc0Z, lDP1);
        }
        {
            VectorIntrinsic lDP0 = VecMult(lVc1X, lVc1X);
            VectorIntrinsic lDP1 = VecMultAdd(lVc1Y, lVc1Y, lDP0);
            lrBB = VecMultAdd(lVc1Z, lVc1Z, lDP1);
        }
        {
            VectorIntrinsic lDP0 = VecMult(lVc2X, lVc2X);
            VectorIntrinsic lDP1 = VecMultAdd(lVc2Y, lVc2Y, lDP0);
            lrCC = VecMultAdd(lVc2Z, lVc2Z, lDP1);
        }
        VectorIntrinsic lAAInside = VecCompGreaterThan(lrSphereRadiusSquared, lrAA);
        VectorIntrinsic lBBInside = VecCompGreaterThan(lrSphereRadiusSquared, lrBB);
        VectorIntrinsic lCCInside = VecCompGreaterThan(lrSphereRadiusSquared, lrCC);
        VectorIntrinsic lInsidePassTemp0 = VecOr(lAAInside, lBBInside);
        VectorIntrinsic lInsidePass = VecOr(lInsidePassTemp0, lCCInside);
        VectorIntrinsic lInsideFail = VecNor(lInsidePass, lInsidePass);

        // The nearest vertex, and whether both of its edges lead away from the sphere.
        VectorIntrinsic lrAB, lrBC, lrAC;
        {
            VectorIntrinsic lDP0 = VecMult(lVc0X, lVc1X);
            VectorIntrinsic lDP1 = VecMultAdd(lVc0Y, lVc1Y, lDP0);
            lrAB = VecMultAdd(lVc0Z, lVc1Z, lDP1);
        }
        {
            VectorIntrinsic lDP0 = VecMult(lVc1X, lVc2X);
            VectorIntrinsic lDP1 = VecMultAdd(lVc1Y, lVc2Y, lDP0);
            lrBC = VecMultAdd(lVc1Z, lVc2Z, lDP1);
        }
        {
            VectorIntrinsic lDP0 = VecMult(lVc2X, lVc0X);
            VectorIntrinsic lDP1 = VecMultAdd(lVc2Y, lVc0Y, lDP0);
            lrAC = VecMultAdd(lVc2Z, lVc0Z, lDP1);
        }
        VectorIntrinsic lAA_lte_BB = VecCompGreaterThan(lrBB, lrAA);
        VectorIntrinsic lCC_lte_AA = VecCompGreaterThan(lrAA, lrCC);
        VectorIntrinsic lAC_mt_CC = VecCompGreaterThan(lrAC, lrCC);
        VectorIntrinsic lBC_mt_CC = VecCompGreaterThan(lrBC, lrCC);
        VectorIntrinsic lAB_mt_AA = VecCompGreaterThan(lrAB, lrAA);
        VectorIntrinsic lAC_mt_AA = VecCompGreaterThan(lrAC, lrAA);
        VectorIntrinsic lBB_lte_CC = VecCompGreaterThan(lrCC, lrBB);
        VectorIntrinsic lAB_mt_BB = VecCompGreaterThan(lrAB, lrBB);
        VectorIntrinsic lBC_mt_BB = VecCompGreaterThan(lrBC, lrBB);

        VectorIntrinsic lAC_CC_and_BC_CC = VecAnd(lAC_mt_CC, lBC_mt_CC);
        VectorIntrinsic lAB_AA_and_AC_AA = VecAnd(lAB_mt_AA, lAC_mt_AA);
        VectorIntrinsic lAB_BB_and_BC_BB = VecAnd(lAB_mt_BB, lBC_mt_BB);

        VectorIntrinsic lEdgeTestFail0Temp0 = VecAnd(lAA_lte_BB, lCC_lte_AA);
        VectorIntrinsic lEdgeTestFail1Temp0 = VecNor(lCC_lte_AA, lCC_lte_AA);
        VectorIntrinsic lEdgeTestFail2Temp0 = VecNor(lAA_lte_BB, lAA_lte_BB);
        VectorIntrinsic lEdgeTestFail3Temp0 = VecNor(lAA_lte_BB, lAA_lte_BB);

        VectorIntrinsic lEdgeTestFail1Temp1 = VecAnd(lAA_lte_BB, lEdgeTestFail1Temp0);
        VectorIntrinsic lEdgeTestFail2Temp1 = VecAnd(lEdgeTestFail2Temp0, lBB_lte_CC);
        VectorIntrinsic lEdgeTestFail3Temp1 = VecNor(lBB_lte_CC, lBB_lte_CC);

        VectorIntrinsic lEdgeTestFail3Temp2 = VecAnd(lEdgeTestFail3Temp0, lEdgeTestFail3Temp1);

        // ARTIST tests vertex B in the last region too (0x8283FF5C), where C is the nearest.
        VectorIntrinsic lEdgeTestFail0 = VecAnd(lEdgeTestFail0Temp0, lAC_CC_and_BC_CC);
        VectorIntrinsic lEdgeTestFail1 = VecAnd(lEdgeTestFail1Temp1, lAB_AA_and_AC_AA);
        VectorIntrinsic lEdgeTestFail2 = VecAnd(lEdgeTestFail2Temp1, lAB_BB_and_BC_BB);
        VectorIntrinsic lEdgeTestFail3 = VecAnd(lEdgeTestFail3Temp2, lAB_BB_and_BC_BB);

        VectorIntrinsic lEdgeTestFailTemp0 = VecOr(lEdgeTestFail0, lEdgeTestFail1);
        VectorIntrinsic lEdgeTestFailTemp1 = VecOr(lEdgeTestFailTemp0, lEdgeTestFail2);
        VectorIntrinsic lEdgeTestFail = VecOr(lEdgeTestFailTemp1, lEdgeTestFail3);

        // The three edges: AB, BC, CA.
        VectorIntrinsic lT0 = VecSub(lrAA, lrAB);
        VectorIntrinsic lT1 = VecSub(lrBB, lrBC);
        VectorIntrinsic lT2 = VecSub(lrCC, lrAC);

        VectorIntrinsic lU0 = VecSub(lrBB, lrAB);
        VectorIntrinsic lU1 = VecSub(lrCC, lrBC);
        VectorIntrinsic lU2 = VecSub(lrAA, lrAC);

        VectorIntrinsic lV0Temp0 = VecMult(lrAA, lrBB);
        VectorIntrinsic lV0Temp1 = VecMult(lrAB, lrAB);
        VectorIntrinsic lV1Temp0 = VecMult(lrBB, lrCC);
        VectorIntrinsic lV1Temp1 = VecMult(lrBC, lrBC);
        VectorIntrinsic lV2Temp0 = VecMult(lrCC, lrAA);
        VectorIntrinsic lV2Temp1 = VecMult(lrAC, lrAC);

        VectorIntrinsic lW0Temp0 = VecMult(lrAC, lU0);
        VectorIntrinsic lW0Temp1 = VecMult(lrBC, lT0);
        VectorIntrinsic lW1Temp0 = VecMult(lrAB, lU1);
        VectorIntrinsic lW1Temp1 = VecMult(lrAC, lT1);
        VectorIntrinsic lW2Temp0 = VecMult(lrBC, lU2);
        VectorIntrinsic lW2Temp1 = VecMult(lrAB, lT2);

        VectorIntrinsic lV0 = VecSub(lV0Temp0, lV0Temp1);
        VectorIntrinsic lV1 = VecSub(lV1Temp0, lV1Temp1);
        VectorIntrinsic lV2 = VecSub(lV2Temp0, lV2Temp1);

        VectorIntrinsic lW0 = VecAdd(lW0Temp0, lW0Temp1);
        VectorIntrinsic lW1 = VecAdd(lW1Temp0, lW1Temp1);
        VectorIntrinsic lW2 = VecAdd(lW2Temp0, lW2Temp1);

        VectorIntrinsic lTUSum0 = VecAdd(lT0, lU0);
        VectorIntrinsic lTUSum1 = VecAdd(lT1, lU1);
        VectorIntrinsic lTUSum2 = VecAdd(lT2, lU2);

        VectorIntrinsic lTUSum0Rad = VecMult(lrSphereRadiusSquared, lTUSum0);
        VectorIntrinsic lTUSum1Rad = VecMult(lrSphereRadiusSquared, lTUSum1);
        VectorIntrinsic lTUSum2Rad = VecMult(lrSphereRadiusSquared, lTUSum2);

        VectorIntrinsic lV_lte_W0 = VecCompGreaterThan(lW0, lV0);
        VectorIntrinsic lV_lte_W1 = VecCompGreaterThan(lW1, lV1);
        VectorIntrinsic lV_lte_W2 = VecCompGreaterThan(lW2, lV2);

        VectorIntrinsic lV_mt_SumRad0 = VecCompGreaterThan(lV0, lTUSum0Rad);
        VectorIntrinsic lV_mt_SumRad1 = VecCompGreaterThan(lV1, lTUSum1Rad);
        VectorIntrinsic lV_mt_SumRad2 = VecCompGreaterThan(lV2, lTUSum2Rad);

        VectorIntrinsic lSurfaceTestFail0 = VecAnd(lV_lte_W0, lV_mt_SumRad0);
        VectorIntrinsic lSurfaceTestFail1 = VecAnd(lV_lte_W1, lV_mt_SumRad1);
        VectorIntrinsic lSurfaceTestFail2 = VecAnd(lV_lte_W2, lV_mt_SumRad2);

        VectorIntrinsic lSurfaceTestFail = VecOr(VecOr(lSurfaceTestFail0, lSurfaceTestFail1), lSurfaceTestFail2);

        VectorIntrinsic lOverallFail = VecOr(lDistanceFailed, VecAnd(lInsideFail, VecOr(lEdgeTestFail, lSurfaceTestFail)));

        return VecNor(lOverallFail, lOverallFail);
    }
}
