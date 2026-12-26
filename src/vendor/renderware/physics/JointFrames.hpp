#pragma once

#include <vectorintrinsics.h>
#include "types.hpp" // original sign XOR and bit-select
#include <cstddef> // offsetof (the layout pins below)

#include "rw/math/vpu/types.h"   // rw::math::vpu::{Vector3, Matrix33}

// ===========================================================================
// rw::physics::JointFrames -- the per-joint frame block a RenderWare physics
// constraint carries: the child/parent angular frames and the parent linear
// frame as quaternions, plus the two anchor positions.
//
// Home of three header functions ARTIST keeps a copy of (one caller:
// BrnPhysics::Vehicle::ArticulatedJointPool::ConstructArticulatedJoint):
//     rw::physics::JointFrames::SetChildAngularFrame(Matrix33)   @ 0x8259B580
//     rw::physics::JointFrames::SetParentAngularFrame(Matrix33)  @ 0x8259B728
//     rw::physics::JointFrames::SetParentLinearFrame(Matrix33)   @ 0x8259B8D0
//
// LAYOUT + SIGNATURES: DWARF-authoritative (references/DecFIGS/dwarfdump/
// SDKs/EATech/include/cmn/rw/physics/jointframes.h -- setters :136/:144/:152,
// members :166-170: mQuatA +0x00, mPosA +0x10, mQuatB +0x20, mPosB +0x30,
// mQuatL +0x40; 0x50 bytes, 16-aligned). The Quaternion overloads / getters / position setters were
// fully inlined away by the console build -- declared and defined inline for vocabulary.
//
// NAMESPACE-GROW NOTE: rw::math::vpu::Quaternion USED to be defined here, with
// a note saying "move it to the vendor rw/math/vpu/types.h on the next grow of
// that header". ⭐ 2026-08-04: that move HAS HAPPENED (the rw physics solver
// landing needed the same type for RigidBody::mQuat, DriveFrames and the two
// jacobian builders), so the definition now lives in rw/math/vpu/types.h and is
// picked up through the include above. QuaternionFromMatrix33 stays here until
// rw/math/vpu/quaternion_operation.h exists; it has no second user yet.
// ===========================================================================

namespace rw
{
namespace math
{
namespace vpu
{
    namespace detail
    {
        // DecFIGS vector_intrinsic.h:12 / :15 / :18 (extern const VectorIntrinsic, .bss on the console): the sign bits that turn the
        // splatted diagonal into the four sums of QuaternionFromMatrix33. ARTIST 0x8327F120 (x: 0, 0, -, -), 0x8327F100
        // (y: 0, -, 0, -) and 0x8327F0F0 (z: 0, -, -, 0), written by the dynamic initialisers 0x82C74000 / 0x82C74030 / 0x82C74060.
        extern const VectorIntrinsic gQuatFromMat_xSigns;
        extern const VectorIntrinsic gQuatFromMat_ySigns;
        extern const VectorIntrinsic gQuatFromMat_zSigns;
    }

    // DecFIGS quaternion_operation_inline.h:299 `Quaternion QuaternionFromMatrix33(Matrix33, VecFloat)`; the default epsilon is
    // ZERO_FLOAT of the unit's fpu constant run (ARTIST 0x8209D7CC in the replay unit, 0x8201444C, 0x820F105C). ARTIST inlines the
    // same sequence in JointFrames 0x8259B580 / 0x8259B728 / 0x8259B8D0, PropSerialiserFrame::WriteProp 0x822BB54C and
    // TrafficEntitySerialiser::WriteAsQuatPos 0x82658B60: all four candidates are computed, then selected (trace > epsilon first,
    // then the largest diagonal element). The locals are DWARF's (_compile/BrnReplayUnity.cpp:3300, :303..:395 of the header).
    __forceinline Quaternion QuaternionFromMatrix33(Matrix33::InParam m, VecFloat::InParam epsilon = VecFloat(::rw::math::fpu::ZERO_FLOAT))
    {
        const VectorIntrinsic half = __vcfsx(__vspltisw(1), 1);
        const VectorIntrinsic one = __vcfsx(__vspltisw(1), 0);
        const VectorIntrinsic zero = __vspltisw(0);

        const VectorIntrinsic splatX = __vspltw(m.xAxis.mV, 0);
        const VectorIntrinsic splatY = __vspltw(m.yAxis.mV, 1);
        const VectorIntrinsic splatZ = __vspltw(m.zAxis.mV, 2);

        // The four sums 1 +- m00 +- m11 +- m22 (0x82658BB8..0x82658BFC) and the trace (0x82658C68, 0x82658CA8).
        const VectorIntrinsic signedX = __vxor(splatX, detail::gQuatFromMat_xSigns);
        const VectorIntrinsic signedY = __vxor(splatY, detail::gQuatFromMat_ySigns);
        const VectorIntrinsic signedZ = __vxor(splatZ, detail::gQuatFromMat_zSigns);
        const VectorIntrinsic sumXY = __vaddfp(signedX, signedY);
        const VectorIntrinsic sumZOne = __vaddfp(signedZ, one);
        const VectorIntrinsic valuesToSqrt = __vaddfp(sumXY, sumZOne);
        const VectorIntrinsic trace = __vspltw(__vaddfp(sumXY, splatZ), 0);

        // 1 / sqrt(valuesToSqrt): the estimate and two Newton steps (0x82658C0C..0x82658C2C), as in Magnitude.
        VectorIntrinsic recipSqrt;
        {
            VectorIntrinsic secondEstimate;
            VectorIntrinsic vOne, vHalf;
            {
                VectorIntrinsic estimate;
                VectorIntrinsic vOne, vHalf;
                estimate = __vrsqrtefp(valuesToSqrt);
                vOne = __vcfsx(__vspltisw(1), 0);
                vHalf = __vcfsx(__vspltisw(1), 1);
                secondEstimate = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(valuesToSqrt, __vmulfp(estimate, estimate), vOne), estimate);
            }
            vOne = __vcfsx(__vspltisw(1), 0);
            vHalf = __vcfsx(__vspltisw(1), 1);
            recipSqrt = __vmaddfp(__vmulfp(secondEstimate, vHalf), __vnmsubfp(valuesToSqrt, __vmulfp(secondEstimate, secondEstimate), vOne), secondEstimate);
        }
        const VectorIntrinsic s = __vmulfp(valuesToSqrt, recipSqrt);
        const VectorIntrinsic s2 = __vmulfp(half, recipSqrt);

        // (m12, m20, m01, 0.5) and (m21, m02, m10, 0): their difference and sum hold every off-diagonal term (0x82658C64..0x82658CE8).
        VectorIntrinsic quat_from_mat_temp1;
        {
            const VectorIntrinsic temp0 = __vperm(m.yAxis.mV, m.zAxis.mV, __lvx(detail::VectorPermuteConstant<0, 0, VectorAxisZ, 4 + VectorAxisX>::value, 0));
            const VectorIntrinsic temp1 = __vperm(m.xAxis.mV, half, __lvx(detail::VectorPermuteConstant<VectorAxisY, 4 + VectorAxisX, 0, 0>::value, 0));
            quat_from_mat_temp1 = __vsldoi(temp0, temp1, 8);
        }
        VectorIntrinsic quat_from_mat_temp2;
        {
            const VectorIntrinsic temp0 = __vperm(m.zAxis.mV, m.xAxis.mV, __lvx(detail::VectorPermuteConstant<0, 0, VectorAxisY, 4 + VectorAxisZ>::value, 0));
            const VectorIntrinsic temp1 = __vperm(m.yAxis.mV, zero, __lvx(detail::VectorPermuteConstant<VectorAxisX, 4 + VectorAxisX, 0, 0>::value, 0));
            quat_from_mat_temp2 = __vsldoi(temp0, temp1, 8);
        }
        const VectorIntrinsic N = __vsubfp(quat_from_mat_temp1, quat_from_mat_temp2);
        const VectorIntrinsic S = __vaddfp(quat_from_mat_temp1, quat_from_mat_temp2);

        // The four candidates: the terms permuted into place, scaled by s in the lane of the dominant component and by s2 elsewhere.
        const VectorIntrinsic permuteScales0 = __lvx(detail::VectorPermuteConstant<4, 4, 4, 0>::value, 0);
        const VectorIntrinsic scale0 = __vperm(s, s2, permuteScales0);
        const VectorIntrinsic unscaledQ0 = N;
        const VectorIntrinsic scaledQ0 = __vmulfp(unscaledQ0, scale0);

        const VectorIntrinsic permuteScales1 = __lvx(detail::VectorPermuteConstant<1, 5, 5, 5>::value, 0);
        const VectorIntrinsic scale1 = __vperm(s, s2, permuteScales1);
        const VectorIntrinsic permute1 = __lvx(detail::VectorPermuteConstant<3, 6, 5, 0>::value, 0);
        const VectorIntrinsic unscaledQ1 = __vperm(N, S, permute1);
        const VectorIntrinsic scaledQ1 = __vmulfp(unscaledQ1, scale1);

        const VectorIntrinsic permuteScales2 = __lvx(detail::VectorPermuteConstant<6, 2, 6, 6>::value, 0);
        const VectorIntrinsic scale2 = __vperm(s, s2, permuteScales2);
        const VectorIntrinsic permute2 = __lvx(detail::VectorPermuteConstant<6, 3, 4, 1>::value, 0);
        const VectorIntrinsic unscaledQ2 = __vperm(N, S, permute2);
        const VectorIntrinsic scaledQ2 = __vmulfp(unscaledQ2, scale2);

        const VectorIntrinsic permuteScales3 = __lvx(detail::VectorPermuteConstant<7, 7, 3, 7>::value, 0);
        const VectorIntrinsic scale3 = __vperm(s, s2, permuteScales3);
        const VectorIntrinsic permute3 = __lvx(detail::VectorPermuteConstant<5, 4, 3, 2>::value, 0);
        const VectorIntrinsic unscaledQ3 = __vperm(N, S, permute3);
        const VectorIntrinsic scaledQ3 = __vmulfp(unscaledQ3, scale3);

        const VectorIntrinsic condition1Mask = __vcmpgtfp(splatY, splatZ);
        const VectorIntrinsic condition2Mask = __vand(__vcmpgtfp(splatX, splatY), __vcmpgtfp(splatX, splatZ));
        const VectorIntrinsic condition3Mask = __vcmpgtfp(trace, epsilon.mV);
        VectorIntrinsic result = __vsel(scaledQ3, scaledQ2, condition1Mask);
        result = __vsel(result, scaledQ1, condition2Mask);
        result = __vsel(result, scaledQ0, condition3Mask);
        return Quaternion(result);
    }

    // DecFIGS quaternion_operation_inline.h:472: the affine's three basis rows are the Matrix33 it starts with.
    __forceinline Quaternion QuaternionFromMatrix44Affine(Matrix44Affine::InParam m, VecFloat::InParam epsilon = VecFloat(::rw::math::fpu::ZERO_FLOAT))
    {
        return QuaternionFromMatrix33(*reinterpret_cast<const Matrix33*>(&m), epsilon);
    }

}
}

namespace physics
{
    class JointFrames
    {
    public:
        JointFrames() {}
        ~JointFrames() {}

        // Header bodies (PS3 expands them, jointframes.h:415 / :441). ARTIST keeps one copy of each, and their one caller sees the
        // bodies: ConstructArticulatedJoint 0x825D7DD8 gives its three Matrix33 temporaries one stack slot (0x80).
        void SetChildAngularFrame(const rw::math::vpu::Matrix33& m)  { mQuatA = rw::math::vpu::QuaternionFromMatrix33(m); }   // @ 0x8259B580
        void SetParentAngularFrame(const rw::math::vpu::Matrix33& m) { mQuatB = rw::math::vpu::QuaternionFromMatrix33(m); }   // @ 0x8259B728
        void SetParentLinearFrame(const rw::math::vpu::Matrix33& m)  { mQuatL = rw::math::vpu::QuaternionFromMatrix33(m); }   // @ 0x8259B8D0

        // Inline-only siblings (no X360 standalone symbol -- fully inlined away by the console
        // build):
        void SetChildAngularFrame(const rw::math::vpu::Quaternion& q)  { mQuatA = q; }
        void SetParentAngularFrame(const rw::math::vpu::Quaternion& q) { mQuatB = q; }
        void SetParentLinearFrame(const rw::math::vpu::Quaternion& q)  { mQuatL = q; }
        void SetChildPosition(const rw::math::vpu::Vector3& p)  { mPosA = p; }
        void SetParentPosition(const rw::math::vpu::Vector3& p) { mPosB = p; }
        rw::math::vpu::Quaternion GetChildAngularFrame() const  { return mQuatA; }
        rw::math::vpu::Quaternion GetParentAngularFrame() const { return mQuatB; }
        rw::math::vpu::Quaternion GetParentLinearFrame() const  { return mQuatL; }
        rw::math::vpu::Vector3 GetChildPosition() const  { return mPosA; }
        rw::math::vpu::Vector3 GetParentPosition() const { return mPosB; }

    private:
        friend void _rw_physics_JointFrames_AssertLayout();

        // DWARF member sequence (jointframes.h:166-170):
        rw::math::vpu::Quaternion mQuatA;   // +0x00  child angular frame
        rw::math::vpu::Vector3    mPosA;    // +0x10  child position
        rw::math::vpu::Quaternion mQuatB;   // +0x20  parent angular frame
        rw::math::vpu::Vector3    mPosB;    // +0x30  parent position
        rw::math::vpu::Quaternion mQuatL;   // +0x40  parent linear frame
    };

    // ⭐ SOLE OWNER OF THIS RECORD SINCE 2026-08-04 (task #144). `CgsPhysics::JointFrames` was a
    // SECOND definition of it -- a bare `u8 macOpaque[80]` -- and it was the type JointData's
    // slot table actually held while JointJacobian::Build read the very same bytes through THIS
    // class (`const JointFrames& lrF = *lrJoint.m_skel;`, JointJacobian_Build.cpp:74). Exactly
    // the DriveFrames fork task #143 retired, one group over.
    //
    // ⛔ Do not re-introduce a local copy: this type reaches the solver as a bare `void*`
    // through Simulation::AddJoint, so that seam is invisible to BOTH the compiler and the
    // linker -- a `void*` in a reconstructed signature is a fork detector switched off. See
    // [[odr-forks-link-silently]] and the block at CgsPhysicsSimulationModule.h.
    //
    // ⭐⭐ THE SHIPPED BINARY ITSELF NAMES THIS CLASS'S API. PhysicsSimulationModule::
    // ProcessAddJointQueue @0x828A40F0 carries four validation asserts whose literals are
    // `RwMathVPU::IsValid( lpFrames->GetChildAngularFrame() )` (.cpp:1529),
    // `...GetParentAngularFrame() )` (:1530), `...GetParentLinearFrame() )` (:1531) and
    // `...GetParentPosition() )` (:1532) -- accessors that exist HERE and nowhere on the fork.
    // Their inlined lane counts type each slot outright: 4x `vspltw`+`vcmpeqfp.` for the three
    // quaternions, 3x for the position. ⚠️ `GetChildPosition()` is the one slot the console
    // does NOT validate -- transcribed as shipped, not "completed".
    inline void _rw_physics_JointFrames_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(JointFrames, mQuatA) == 0x00), "mQuatA @+0x00 (JointJacobian::Build lvx128 over [r26])");
        CGS_STATIC_ASSERT((offsetof(JointFrames, mPosA)  == 0x10), "mPosA  @+0x10");
        CGS_STATIC_ASSERT((offsetof(JointFrames, mQuatB) == 0x20), "mQuatB @+0x20");
        CGS_STATIC_ASSERT((offsetof(JointFrames, mPosB)  == 0x30), "mPosB  @+0x30");
        CGS_STATIC_ASSERT((offsetof(JointFrames, mQuatL) == 0x40), "mQuatL @+0x40 (Build r25 = 0x40 over body B; BurnoutPR [esi+40h])");

        // Adjacency form -- survives a member WIDENING, which the stride check below would not.
        CGS_STATIC_ASSERT((offsetof(JointFrames, mPosA)  == offsetof(JointFrames, mQuatA) + sizeof(((JointFrames*)0)->mQuatA)), "mPosA follows mQuatA");
        CGS_STATIC_ASSERT((offsetof(JointFrames, mQuatB) == offsetof(JointFrames, mPosA)  + sizeof(((JointFrames*)0)->mPosA)),  "mQuatB follows mPosA");
        CGS_STATIC_ASSERT((offsetof(JointFrames, mPosB)  == offsetof(JointFrames, mQuatB) + sizeof(((JointFrames*)0)->mQuatB)), "mPosB follows mQuatB");
        CGS_STATIC_ASSERT((offsetof(JointFrames, mQuatL) == offsetof(JointFrames, mPosB)  + sizeof(((JointFrames*)0)->mPosB)),  "mQuatL follows mPosB");

        // The X360-attested ARRAY STRIDE. ProcessUpdateJointFramesQueue @0x8289F4E8 steps
        // JointData::maFrames by `slwi r10,r31,2 / add r10,r31,r10 / slwi r10,r10,4` == i*5*16
        // == i*80, and copies exactly FIVE 16-byte lanes at 0/0x10/0x20/0x30/0x40. The drive
        // sibling does four at a stride of 64 -- this record is one quaternion larger.
        CGS_STATIC_ASSERT((sizeof(JointFrames) == 80), "JointFrames array stride 80 (drain i*80 + FIVE lvx128 lanes)");
    }
}
}
