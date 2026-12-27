#include "rw/math/vpu/types.h"        // rwmath, the resource names, then the library: the order of the unit's constants (0x821815B0..0x82181650)
#include "rw/physics/simulation.h"   // the owning Simulation's parameters
#include "rw/physics/rigidbody.h"
#include "rw/math/vpu/vector4_operation.h"   // Normalize of a Quaternion
#include "JointFrames.hpp"           // rw::math::vpu::QuaternionFromMatrix33 (its current home) -- SetTransform


// ===========================================================================
// rw::physics::RigidBody -- definition home for the two RigidBody methods the
// X360 binary carries as their own TU. Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
//   RigidBody::operator=      @ 0x825E3410   (BODIED below)
//   RigidBody::DynamicUpdate  @ 0x82BC2B78   (BODIED below, 2026-08-04)
//
// The RigidBody type itself lives in its canonical home, rw/physics/rigidbody.h.
// These two methods were grown into that header additively (declarations only).
// ===========================================================================

namespace rw
{
namespace physics
{

// ---------------------------------------------------------------------------
// RigidBody::operator= @ 0x825E3410
//
// A full field copy of the 176-byte (0xB0) body. The asm copies the first
// 16-byte register at +0x00 (lvx128/stvx128) then every 4-byte field from
// +0x10 to +0xAC (lfs/stfs for the float lanes, lwz/stw for the integer
// housekeeping lanes at +0x1C/+0x2C/+0x3C/.../+0xAC).
//
// ⛔⛔ CORRECTED 2026-08-05 (the rigid-body drain group). This body used to copy ONLY the
// eleven vector registers "by name" -- but on the console the +0x10..+0xAC range CONTAINS
// the ten packed housekeeping scalars (they live in the vectors' w lanes there), so the
// vectors-only spelling omitted ten field copies on the PC -- with no diagnostic -- where those scalars
// are their own members. That was exactly the wrong-but-plausible shape: every caller
// still linked and the pose still copied.
// ⭐ THE WITNESS THAT SETTLED IT IS A CALLER'S OWN SAVE/RESTORE: ProcessUpdateRigidBodyQueue
// @0x828A3AD4 saves the destination's +0x2C/+0x3C (mRight/mLeft) around this call and puts
// them back afterwards -- which is only meaningful if operator= CLOBBERS the intrusive
// links, i.e. if it copies the w-lane payloads too. (The OutUpdateRigidBody AddEvent
// @0x828A66F8 also delegates its 192-byte element copy here, id slot aside.)
// (RigidBody's members are private; this method is a member, so the named copy is
// well-formed.)
// ---------------------------------------------------------------------------
RigidBody& RigidBody::operator=(const RigidBody& rOther)
{
    // Member order, as the asm copies: each three-float vector, then the scalar packed after it.
    mQuat.mV = rOther.mQuat.mV;
    mCom = rOther.mCom;
    mId = rOther.mId;
    mVel = rOther.mVel;
    mRight = rOther.mRight;
    mOmega = rOther.mOmega;
    mLeft = rOther.mLeft;
    mRi = rOther.mRi;
    mStasis = rOther.mStasis;
    mUp = rOther.mUp;
    mInertia = rOther.mInertia;
    mAt = rOther.mAt;
    mTag = rOther.mTag;
    mIfull = rOther.mIfull;
    mInvm = rOther.mInvm;
    mIsplt = rOther.mIsplt;
    mState = rOther.mState;
    mForce = rOther.mForce;
    mKine = rOther.mKine;
    mTorque = rOther.mTorque;
    mCool = rOther.mCool;
    return *this;
}

// ---------------------------------------------------------------------------
// The three read accessors ExternallySimulatedBody::ReadFromRenderware @0x825A2E88
// consumes. ADDITIVE 2026-08-02 (physics wave 3): they were declared-only in
// rigidbody.h, which made ExternallySimulatedBody.cpp unlinkable (three of the 17
// LNK2019s measured for the vehicle-dynamics core).
//
// They have no X360 symbol of their own -- the console inlines them into the
// caller, and the caller's asm IS the specification. ExternallySimulatedBody.cpp's
// own committed banner records that asm:
//     mTransform       = GetTransform()        "copies the body's mRi/mUp/mAt
//                                               orientation rows + mCom position"
//     mLinearVelocity  = GetLinearVelocity()   "lvx r4+0x20 -> this+0x40"
//     mAngularVelocity = GetAngularVelocity()  "lvx r4+0x30 -> this+0x50"
// and rigidbody.h's committed member sequence puts mCom at +0x10, mVel at +0x20,
// mOmega at +0x30, mRi at +0x40, mUp at +0x50, mAt at +0x60 -- so the two velocity
// loads land on mVel / mOmega EXACTLY, and the three orientation rows the transform
// is assembled from are mRi / mUp / mAt with mCom as the translation row. Nothing
// here is inferred beyond that already-committed offset table.
//
// The console packs housekeeping scalars in each register's w lane (mCom.w == mId,
// mVel.w == mRight, ...). Matrix44Affine / Vector3 are Vector3-shaped (x,y,z,w) so a
// lane-for-lane copy would carry those scalars into the caller's w lanes, exactly as
// the console's lvx/stvx register copies do. The w lanes are reproduced verbatim
// rather than zeroed, because the console copy is a whole-register move.
// ---------------------------------------------------------------------------
// GetTransform / GetLinearVelocity / GetAngularVelocity are header-inline now (rigidbody.h; DWARF rigidbody.h:222,
// no .cpp entry, no standalone ARTIST copy).

// ---------------------------------------------------------------------------
// RigidBody::GetLocalInvInertiaDiagonal -- now an inline member read in
// rigidbody.h. The note that stood here said its console storage is "a POINTER
// packed into the mUp.w float lane ... which the committed 64-bit PC layout
// cannot represent". That was true of the old layout; the Inertia pointer is a
// real named member now, so the accessor is trivial and its one caller
// (ExternalPhysicsBody::ReadPropertiesFromRenderware) links and is mounted.
// ---------------------------------------------------------------------------

namespace
{
    // ---------------------------------------------------------------------------------------
    // The orientation tail of DynamicUpdate (0x82BC2C58..0x82BC2D38) is two rwmath inlines: Normalize of the quaternion, which is
    // rw/math/vpu/vector4_operation.h's, and Matrix33FromQuaternion, which has no shared home in this tree yet and is written here from
    // DynamicUpdate's own words. It is not rw::physics::Quaternion::UnitQuaternionToMatrix (0x82BC3EC0), a scalar routine that rounds
    // differently (Quaternion.cpp). The replay serialisers (0x822BB944) and SoundSerialiser::ReadAsQuatPos (0x826534E0) expand the same
    // function with the same constants (gSqrt2s, 0x82CDA3D0 / 450 / 410).
    // ---------------------------------------------------------------------------------------

    // rw::math::vpu::detail::gSqrt2s @0x821814F0: 0x3FB504F3 (1.41421354f) in all four lanes.

    // rwmath Matrix33FromQuaternion, X360 0x82BC2C94..0x82BC2D14 (the source's names quoted):
    //   s     = gSqrt2s * q            "scaled_q"        vmulfp128 @0x82BC2C9C
    //   d     = 0.5 - s*s              "neg_qq"          vnmsubfp @0x82BC2CA8 -- ONE rounding
    //   p     = s * s.yzxx             "xy_yz_zx"        vpermwi128 0x60 @0x82BC2CAC, vmulfp128
    //   r     = s.w * s.zxyx           "wz_wx_wy"        vpermwi128 0x84 + vspltw 3, vmulfp128
    //   add   = p + r ; sub = p - r    "addVec"/"subVec" vaddfp @0x82BC2CCC, vsubfp @0x82BC2CD4
    //   diag  = d + d.yzxx             "diagonalValues"  vaddfp @0x82BC2CC4
    //   xAxis = (diag.y, add.x, sub.z) vperm 0x82CDA3D0 (A.y,B.x) + vrlimi128 z <- sub.z,  rot 0
    //   yAxis = (sub.x, diag.z, add.y) vperm 0x82CDA450 (A.x,B.z) + vrlimi128 z <- add.y,  rot 3
    //   zAxis = (add.z, sub.y, diag.x) vperm 0x82CDA410 (A.z,B.y) + vrlimi128 z <- diag.x, rot 2
    // With s = sqrt(2) q that is the textbook basis, but ROUNDED DIFFERENTLY from 0x82BC3EC0.
    // The console's row w lanes are permute leftovers that DynamicUpdate's stores replace with the
    // member's own w (vrlimi128 mask 1).
    // ARTIST expands it in DynamicUpdate (0x82BC2C94..0x82BC2D14) and keeps no copy.
    __forceinline rw::math::vpu::Matrix33 Matrix33FromQuaternion(rw::math::vpu::Quaternion::InParam lrQ)
    {
        // The locals of DWARF's macro block (matrix44affine_type_inline.h:457), as in Matrix44AffineFromQuaternion.
        using namespace rw::math::vpu;
        VectorIntrinsic x;
        VectorIntrinsic y;
        VectorIntrinsic z;
        {
            const VectorIntrinsic sqrt2s = detail::gSqrt2s;
            const VectorIntrinsic scaled_q = __vmulfp(sqrt2s, lrQ.mV);
            const VectorIntrinsic halves = __vcfsx(__vspltisw(1), 1);
            const VectorIntrinsic neg_qq = __vnmsubfp(scaled_q, scaled_q, halves);
            const VectorIntrinsic scaled_q_yzx = __vpermwi(scaled_q, 0x60);
            const VectorIntrinsic xy_yz_zx = __vmulfp(scaled_q, scaled_q_yzx);
            const VectorIntrinsic scaled_q_zxy = __vpermwi(scaled_q, 0x84);
            const VectorIntrinsic scaled_q_w = __vspltw(scaled_q, 3);
            const VectorIntrinsic wz_wx_wy = __vmulfp(scaled_q_w, scaled_q_zxy);
            const VectorIntrinsic addVec = __vaddfp(xy_yz_zx, wz_wx_wy);
            const VectorIntrinsic subVec = __vsubfp(xy_yz_zx, wz_wx_wy);
            const VectorIntrinsic neg_yy_zz_xx = __vpermwi(neg_qq, 0x60);
            const VectorIntrinsic diagonalValues = __vaddfp(neg_qq, neg_yy_zz_xx);
            {
                const VectorIntrinsic result = __vperm(diagonalValues, addVec,
                    __lvx(detail::VectorPermuteConstant<1, 4, 0, 0>::value, 0));
                x = __vrlimi(result, subVec, 2, 0);
            }
            {
                const VectorIntrinsic result = __vperm(subVec, diagonalValues,
                    __lvx(detail::VectorPermuteConstant<0, 6, 0, 0>::value, 0));
                y = __vrlimi(result, addVec, 2, 3);
            }
            {
                const VectorIntrinsic result = __vperm(addVec, subVec,
                    __lvx(detail::VectorPermuteConstant<2, 5, 0, 0>::value, 0));
                z = __vrlimi(result, diagonalValues, 2, 2);
            }
        }
        return rw::math::vpu::Matrix33(x, y, z);
    }
}

// RigidBody::DynamicUpdate, ARTIST 0x82BC2B78 (DWARF rigidbody.h:381): one time step of the body from its forces and the four
// vectors the solver gathered for it, then the world inertia, drag, velocity limits, sleep counter and cleared forces.
// Only ARTIST holds this body; the locals are named after what they hold.
void RigidBody::DynamicUpdate()
{
    // The reaction forces' id is the address of the body's four vectors (ARTIST 0x82BC2B8C).
    rw::math::vpu::Vector3* reaction = reinterpret_cast<rw::math::vpu::Vector3*>(mId);

    rw::math::vpu::VecFloat dt(mStasis->GetTimeStep());
    rw::math::vpu::Vector3  move = (GetLinearVelocity() + rw::math::vpu::Vector3(__lvx(&mForce, 0)) * dt) * dt + rw::math::vpu::Vector3(__lvx(&reaction[0], 0));
    rw::math::vpu::Vector3  turn = (GetAngularVelocity() + rw::math::vpu::Vector3(__lvx(&mTorque, 0)) * dt) * dt + rw::math::vpu::Vector3(__lvx(&reaction[2], 0));

    SetPosition(reinterpret_cast<const rw::math::vpu::Vector3&>(mCom) + rw::math::vpu::Vector3(__lvx(&reaction[1], 0)) + move);

    const rw::math::vpu::Vector3 spin = turn + rw::math::vpu::Vector3(__lvx(&reaction[3], 0));
    const __vector4 q = mQuat.mV;
    const __vector4 half = __vcfsx(__vspltisw(1), 1);
    const __vector4 sign = __vslw(__vspltisw(-1), __vspltisw(-1));
    const __vector4 cross = __vpermwi(__vnmsubfp(__vpermwi(spin.mV, 0x63), q, __vmulfp(spin.mV, __vpermwi(q, 0x63))), 0x63);
    const __vector4 vec = __vmulfp(__vmaddfp(spin.mV, __vspltw(q, 3), cross), half);
    const __vector4 real = __vmulfp(__vmsum3fp(spin.mV, q), __vxor(half, sign));
    // ARTIST builds the matrix from the register it has just stored, not from the member again (0x82BC2C94).
    const rw::math::vpu::Quaternion quat = rw::math::vpu::Normalize(rw::math::vpu::Quaternion(__vaddfp(q, __vrlimi(vec, real, 1, 0))));
    mQuat = quat;
    const rw::math::vpu::Matrix33 basis = Matrix33FromQuaternion(quat);
    reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mRi)->SetVector3(basis.xAxis);
    reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mUp)->SetVector3(basis.yAxis);
    reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mAt)->SetVector3(basis.zAxis);

    InertiaDynamicUpdate(mInertia);

    const Inertia* inertia = mInertia;
    rw::math::vpu::VecFloat recipDt     = rw::math::vpu::VecFloat(__vcfsx(__vspltisw(1), 0)) / dt;
    rw::math::vpu::VecFloat linearDrag(inertia->GetLinearDrag());
    rw::math::vpu::VecFloat angularDrag(inertia->GetAngularDrag());
    rw::math::vpu::Vector3  angular     = turn * ((rw::math::vpu::GetVecFloat_One() - angularDrag) * recipDt);
    rw::math::vpu::Vector3  linear      = move * ((rw::math::vpu::GetVecFloat_One() - linearDrag) * recipDt);

    f32 angularSqr    = MagnitudeSquared(angular);
    f32 maxAngularSqr = inertia->GetMaxAngularVelocity() * inertia->GetMaxAngularVelocity();
    if (angularSqr > maxAngularSqr)
    {
        angular *= Sqrt(rw::math::vpu::VecFloat(maxAngularSqr / angularSqr));
        angularSqr = maxAngularSqr;
    }

    f32 linearSqr    = MagnitudeSquared(linear);
    f32 maxLinearSqr = inertia->GetMaxLinearVelocity() * inertia->GetMaxLinearVelocity();
    if (linearSqr > maxLinearSqr)
    {
        linear *= Sqrt(rw::math::vpu::VecFloat(maxLinearSqr / linearSqr));
        linearSqr = maxLinearSqr;
    }

    f32 energy = inertia->GetSphericalInertia() * mInvm * angularSqr + linearSqr;
    if (energy < mStasis->GetFreezingEnergy())
    {
        if (energy <= mKine)
        {
            ++mCool;
        }
        if (mCool > mStasis->GetCoolDown())
        {
            mCool = mStasis->GetCoolDown();
        }
    }
    else
    {
        mCool = 0;
    }
    mKine = energy;

    SetLinearVelocity(linear);
    SetAngularVelocity(angular);
    reaction[3] = rw::math::vpu::Vector3(__vspltisb(0));
    reaction[2] = rw::math::vpu::Vector3(__vspltisb(0));
    reaction[1] = rw::math::vpu::Vector3(__vspltisb(0));
    reaction[0] = rw::math::vpu::Vector3(__vspltisb(0));
    ResetForces(mStasis->GetGravity());
}

} // namespace physics
} // namespace rw
