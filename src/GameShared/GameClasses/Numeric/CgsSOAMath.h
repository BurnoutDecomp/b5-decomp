#pragma once

// CgsSOAMath.h (DWARF GameShared/GameClasses/Numeric): conversions between four-lane component registers and vectors, inlined by the
// four-triangle sphere tests (ARTIST IntersectTriangle4Sphere_HackyBurnoutVersion 0x8283D83C..0x8283DA40).

#include "rw/math/vpu/types.h"
#include "SDKs/EATech/include/rw/math/vpl/detail/xenon/vec_operation_inline.h"

namespace CgsNumeric
{
    // DWARF :274. Two vectors become component registers whose first two lanes hold vector 0 and vector 1. ARTIST
    // VehiclePhysics::HandleWheelPairFriction 0x825FB458 expands it three times and holds no copy.
    __forceinline void Convert2SOAVectorsTo3AOSVectors(
        rw::math::vpu::VectorIntrinsicInParam lInput0, rw::math::vpu::VectorIntrinsicInParam lInput1,
        rw::math::vpu::VectorIntrinsic& lOutputX, rw::math::vpu::VectorIntrinsic& lOutputY, rw::math::vpu::VectorIntrinsic& lOutputZ)
    {
        lOutputX = rw::math::vpl::VecMergeHigh_Word(lInput0, lInput1);
        lOutputY = rw::math::vpl::VecRotateLeftWithMaskedInsertionImm<8, 1>(lInput1, lInput0);
        lOutputZ = rw::math::vpl::VecMergeLow_Word(lInput0, lInput1);
    }

    // DWARF :134. Four sets of (X, Y, Z) component registers become four vectors each; lane i of every component goes to vector i.
    // __forceinline: ARTIST expands it at every use (0x8283D83C, 0x8283FB10) and holds no copy of its own; PS3 expands it too.
    __forceinline void Convert4SOAVectors3To4AOSVector3s(
        rw::math::vpu::VectorIntrinsicInParam lX_0, rw::math::vpu::VectorIntrinsicInParam lY_0, rw::math::vpu::VectorIntrinsicInParam lZ_0,
        rw::math::vpu::VectorIntrinsic& lOutVector0_0, rw::math::vpu::VectorIntrinsic& lOutVector1_0, rw::math::vpu::VectorIntrinsic& lOutVector2_0, rw::math::vpu::VectorIntrinsic& lOutVector3_0,
        rw::math::vpu::VectorIntrinsicInParam lX_1, rw::math::vpu::VectorIntrinsicInParam lY_1, rw::math::vpu::VectorIntrinsicInParam lZ_1,
        rw::math::vpu::VectorIntrinsic& lOutVector0_1, rw::math::vpu::VectorIntrinsic& lOutVector1_1, rw::math::vpu::VectorIntrinsic& lOutVector2_1, rw::math::vpu::VectorIntrinsic& lOutVector3_1,
        rw::math::vpu::VectorIntrinsicInParam lX_2, rw::math::vpu::VectorIntrinsicInParam lY_2, rw::math::vpu::VectorIntrinsicInParam lZ_2,
        rw::math::vpu::VectorIntrinsic& lOutVector0_2, rw::math::vpu::VectorIntrinsic& lOutVector1_2, rw::math::vpu::VectorIntrinsic& lOutVector2_2, rw::math::vpu::VectorIntrinsic& lOutVector3_2,
        rw::math::vpu::VectorIntrinsicInParam lX_3, rw::math::vpu::VectorIntrinsicInParam lY_3, rw::math::vpu::VectorIntrinsicInParam lZ_3,
        rw::math::vpu::VectorIntrinsic& lOutVector0_3, rw::math::vpu::VectorIntrinsic& lOutVector1_3, rw::math::vpu::VectorIntrinsic& lOutVector2_3, rw::math::vpu::VectorIntrinsic& lOutVector3_3)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic kvuZero = VecGetZero();
        VectorIntrinsic kvuFull = VecNor(kvuZero, kvuZero);
        VectorIntrinsic kvuFullZeroFullZero = VecMergeLow_Word(kvuFull, kvuZero);
        VectorIntrinsic kvuFullFullZeroZero = VecPermuteSingleImm<0x0213>(kvuFullZeroFullZero);

        VectorIntrinsic lXShifted_0, lYShifted_0, lZShifted_0;
        VectorIntrinsic lVector0Temp0_0, lVector1Temp0_0, lVector2Temp0_0, lVector3Temp0_0;
        VectorIntrinsic lVector1Temp1_0, lVector2Temp1_0, lVector3Temp1_0;
        VectorIntrinsic lXShifted_1, lYShifted_1, lZShifted_1;
        VectorIntrinsic lVector0Temp0_1, lVector1Temp0_1, lVector2Temp0_1, lVector3Temp0_1;
        VectorIntrinsic lVector1Temp1_1, lVector2Temp1_1, lVector3Temp1_1;
        VectorIntrinsic lXShifted_2, lYShifted_2, lZShifted_2;
        VectorIntrinsic lVector0Temp0_2, lVector1Temp0_2, lVector2Temp0_2, lVector3Temp0_2;
        VectorIntrinsic lVector1Temp1_2, lVector2Temp1_2, lVector3Temp1_2;
        VectorIntrinsic lXShifted_3, lYShifted_3, lZShifted_3;
        VectorIntrinsic lVector0Temp0_3, lVector1Temp0_3, lVector2Temp0_3, lVector3Temp0_3;
        VectorIntrinsic lVector1Temp1_3, lVector2Temp1_3, lVector3Temp1_3;

        VectorIntrinsic kvuSOASelectMaskX = VecAnd(kvuFullFullZeroZero, kvuFullZeroFullZero);
        VectorIntrinsic kvuSOASelectMaskY = VecPermuteSingleImm<0x1023>(kvuSOASelectMaskX);
        VectorIntrinsic kvuSOASelectMaskZ = VecPermuteSingleImm<0x1203>(kvuSOASelectMaskX);
        VectorIntrinsic kvuSOASelectMaskW = VecPermuteSingleImm<0x1230>(kvuSOASelectMaskX);

        lXShifted_0 = VecPermuteSingleImm<0x0123>(lX_0);
        lYShifted_0 = VecPermuteSingleImm<0x3012>(lY_0);
        lZShifted_0 = VecPermuteSingleImm<0x2301>(lZ_0);
        lXShifted_1 = VecPermuteSingleImm<0x0123>(lX_1);
        lYShifted_1 = VecPermuteSingleImm<0x3012>(lY_1);
        lZShifted_1 = VecPermuteSingleImm<0x2301>(lZ_1);
        lXShifted_2 = VecPermuteSingleImm<0x0123>(lX_2);
        lYShifted_2 = VecPermuteSingleImm<0x3012>(lY_2);
        lZShifted_2 = VecPermuteSingleImm<0x2301>(lZ_2);
        lXShifted_3 = VecPermuteSingleImm<0x0123>(lX_3);
        lYShifted_3 = VecPermuteSingleImm<0x3012>(lY_3);
        lZShifted_3 = VecPermuteSingleImm<0x2301>(lZ_3);

        lVector0Temp0_0 = VecSelect(lXShifted_0, lYShifted_0, kvuSOASelectMaskY);
        lVector1Temp0_0 = VecSelect(lXShifted_0, lYShifted_0, kvuSOASelectMaskZ);
        lVector2Temp0_0 = VecSelect(lXShifted_0, lYShifted_0, kvuSOASelectMaskW);
        lVector3Temp0_0 = VecSelect(lXShifted_0, lYShifted_0, kvuSOASelectMaskX);
        lVector0Temp0_1 = VecSelect(lXShifted_1, lYShifted_1, kvuSOASelectMaskY);
        lVector1Temp0_1 = VecSelect(lXShifted_1, lYShifted_1, kvuSOASelectMaskZ);
        lVector2Temp0_1 = VecSelect(lXShifted_1, lYShifted_1, kvuSOASelectMaskW);
        lVector3Temp0_1 = VecSelect(lXShifted_1, lYShifted_1, kvuSOASelectMaskX);
        lVector0Temp0_2 = VecSelect(lXShifted_2, lYShifted_2, kvuSOASelectMaskY);
        lVector1Temp0_2 = VecSelect(lXShifted_2, lYShifted_2, kvuSOASelectMaskZ);
        lVector2Temp0_2 = VecSelect(lXShifted_2, lYShifted_2, kvuSOASelectMaskW);
        lVector3Temp0_2 = VecSelect(lXShifted_2, lYShifted_2, kvuSOASelectMaskX);
        lVector0Temp0_3 = VecSelect(lXShifted_3, lYShifted_3, kvuSOASelectMaskY);
        lVector1Temp0_3 = VecSelect(lXShifted_3, lYShifted_3, kvuSOASelectMaskZ);
        lVector2Temp0_3 = VecSelect(lXShifted_3, lYShifted_3, kvuSOASelectMaskW);
        lVector3Temp0_3 = VecSelect(lXShifted_3, lYShifted_3, kvuSOASelectMaskX);

        lVector1Temp1_0 = VecSelect(lVector1Temp0_0, lZShifted_0, kvuSOASelectMaskW);
        lVector2Temp1_0 = VecSelect(lVector2Temp0_0, lZShifted_0, kvuSOASelectMaskX);
        lVector3Temp1_0 = VecSelect(lVector3Temp0_0, lZShifted_0, kvuSOASelectMaskY);
        lVector1Temp1_1 = VecSelect(lVector1Temp0_1, lZShifted_1, kvuSOASelectMaskW);
        lVector2Temp1_1 = VecSelect(lVector2Temp0_1, lZShifted_1, kvuSOASelectMaskX);
        lVector3Temp1_1 = VecSelect(lVector3Temp0_1, lZShifted_1, kvuSOASelectMaskY);
        lVector1Temp1_2 = VecSelect(lVector1Temp0_2, lZShifted_2, kvuSOASelectMaskW);
        lVector2Temp1_2 = VecSelect(lVector2Temp0_2, lZShifted_2, kvuSOASelectMaskX);
        lVector3Temp1_2 = VecSelect(lVector3Temp0_2, lZShifted_2, kvuSOASelectMaskY);
        lVector1Temp1_3 = VecSelect(lVector1Temp0_3, lZShifted_3, kvuSOASelectMaskW);
        lVector2Temp1_3 = VecSelect(lVector2Temp0_3, lZShifted_3, kvuSOASelectMaskX);
        lVector3Temp1_3 = VecSelect(lVector3Temp0_3, lZShifted_3, kvuSOASelectMaskY);

        lOutVector0_0 = VecSelect(lVector0Temp0_0, lZShifted_0, kvuSOASelectMaskZ);
        lOutVector1_0 = VecPermuteSingleImm<0x1230>(lVector1Temp1_0);
        lOutVector2_0 = VecPermuteSingleImm<0x2301>(lVector2Temp1_0);
        lOutVector3_0 = VecPermuteSingleImm<0x3012>(lVector3Temp1_0);
        lOutVector0_1 = VecSelect(lVector0Temp0_1, lZShifted_1, kvuSOASelectMaskZ);
        lOutVector1_1 = VecPermuteSingleImm<0x1230>(lVector1Temp1_1);
        lOutVector2_1 = VecPermuteSingleImm<0x2301>(lVector2Temp1_1);
        lOutVector3_1 = VecPermuteSingleImm<0x3012>(lVector3Temp1_1);
        lOutVector0_2 = VecSelect(lVector0Temp0_2, lZShifted_2, kvuSOASelectMaskZ);
        lOutVector1_2 = VecPermuteSingleImm<0x1230>(lVector1Temp1_2);
        lOutVector2_2 = VecPermuteSingleImm<0x2301>(lVector2Temp1_2);
        lOutVector3_2 = VecPermuteSingleImm<0x3012>(lVector3Temp1_2);
        lOutVector0_3 = VecSelect(lVector0Temp0_3, lZShifted_3, kvuSOASelectMaskZ);
        lOutVector1_3 = VecPermuteSingleImm<0x1230>(lVector1Temp1_3);
        lOutVector2_3 = VecPermuteSingleImm<0x2301>(lVector2Temp1_3);
        lOutVector3_3 = VecPermuteSingleImm<0x3012>(lVector3Temp1_3);
    }
}
