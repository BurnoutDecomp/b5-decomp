#include "GameSource/Physics/PhysicsUtilities/ExternallySimulatedBody.h"
#include "rw/math/vpu/vector3_operation.h"   // rw::math::vpu::Add (Translate)

// BrnPhysics::ExternallySimulatedBody -- the single ledger func owned by the Physics-IO-util
// group: ReadFromRenderware @0x825A2E88.
//
// The X360 body is VMX128 register code (lvx128/stvx128) with no PC equivalent; the body below
// is the de-SIMD'd equivalent written against the members BY NAME (cf. ExternalPhysicsBody.cpp
// / BrnTagPoint.cpp -- no __asm).
//
// RECOVERED DATA FLOW (ARTIST 0x825A2E88):
//   if mbFrozen: return without touching the mirror.
//   if KI_HOLD_CAR_SPINING_IN_AIR: takes priority over hold-in-place; copy the RenderWare
//       orientation, retain the prior mirror position X/Z/W, force Y=10, clear linear velocity,
//       and set angular velocity to the three menu speeds times 2*pi.
//   else: copy the RenderWare transform; if KI_HOLD_CAR_IN_PLACE, retain prior X/Z/W while
//       keeping the current physics Y; then copy both velocities normally.
// The five controls are the original mutable Sound debug cells at dword_82FB7514/18 and
// flt_82FB751C/20/24 (all image-initialized to zero).

namespace BrnPhysics
{
    // The Sound page's original shared debug controls. Each has one definition here.
    s32 KI_HOLD_CAR_IN_PLACE       = 0;     // dword_82FB7514
    s32 KI_HOLD_CAR_SPINING_IN_AIR = 0;     // dword_82FB7518
    f32 KF_SPINNING_SPEED_X        = 0.0f;  // flt_82FB751C
    f32 KF_SPINNING_SPEED_Y        = 0.0f;  // flt_82FB7520
    f32 KF_SPINNING_SPEED_Z        = 0.0f;  // flt_82FB7524

    // -------------------------------------------------------------------------------------
    // Construct @0x8259CF28 / Destruct @0x8259CFF8 / Prepare @0x8259D0C0 / Release @0x8259D190
    //
    // FIDELITY: CLEAN, and recovered store-for-store. The four X360 bodies build the same pose
    // and zero velocities; only Construct and Prepare also clear mbFrozen (stb 0x8259CFA4 /
    // 0x8259D144; Destruct and Release have no byte store), and Prepare sets r3 = 1.
    // Each builds the identity affine on the stack from flt_82001C98 (== 1.0f, already
    // rodata-verified by ReadPropertiesFromRenderware) and flt_82001CC0 (== 0.0f) --
    //     row0 {1,0,0,0}  row1 {0,1,0,0}  row2 {0,0,1,0}  row3 {0,0,0,0}
    // note row3.w is ZERO, which is exactly what Matrix44Affine::SetIdentity() writes -- then:
    //     stvx128 zero, this+0x40      -> mLinearVelocity  = 0
    //     stvx128 zero, this+0x50      -> mAngularVelocity = 0
    //     stb     0,    this+0x60      -> mbFrozen         = false   (Construct / Prepare)
    //     the four identity rows       -> mTransform (this+0x00/0x10/0x20/0x30)
    // (the byte store to +0x60 and the two register stores to +0x40/+0x50 are what pin this
    // class's own frame -- see the LAYOUT note in the header).
    //
    // There is NO destructor-like teardown in Destruct and no allocation in Construct: on the
    // console these four are literally interchangeable resets. They are written out separately
    // rather than delegated so each keeps its own X360 address in the ledger.
    // -------------------------------------------------------------------------------------
    void ExternallySimulatedBody::Construct()
    {
        mTransform.SetIdentity();
        mLinearVelocity.SetZero();
        mAngularVelocity.SetZero();
        mbFrozen = false;
    }

    void ExternallySimulatedBody::Destruct()
    {
        mTransform.SetIdentity();
        mLinearVelocity.SetZero();
        mAngularVelocity.SetZero();
    }

    bool ExternallySimulatedBody::Prepare()
    {
        mTransform.SetIdentity();
        mLinearVelocity.SetZero();
        mAngularVelocity.SetZero();
        mbFrozen = false;
        return true;   // asm: `li r3, 1` (the X360 always returns 1)
    }

    void ExternallySimulatedBody::Release()
    {
        mTransform.SetIdentity();
        mLinearVelocity.SetZero();
        mAngularVelocity.SetZero();
    }

    void ExternallySimulatedBody::ReadFromRenderware(const rw::physics::RigidBody* lpRigidBody)
    {
        if (mbFrozen)
            return;

        if (KI_HOLD_CAR_SPINING_IN_AIR)
        {
            const Vector3 lPreviousPosition = mTransform.wAxis;
            mTransform = lpRigidBody->GetTransform();
            mTransform.wAxis = lPreviousPosition;
            mTransform.wAxis.SetY(10.0f);
            mLinearVelocity.SetZero();
            const f32 lfTwoPi = 6.2831855f; // flt_8208C240
            mAngularVelocity = Vector3(KF_SPINNING_SPEED_X * lfTwoPi,
                                       KF_SPINNING_SPEED_Y * lfTwoPi,
                                       KF_SPINNING_SPEED_Z * lfTwoPi);
            return;
        }

        if (KI_HOLD_CAR_IN_PLACE)
        {
            const Vector3 lPreviousPosition = mTransform.wAxis;
            mTransform = lpRigidBody->GetTransform();
            // The original VMX insert mask replaces only position Y from physics; X/Z/W
            // remain the previous externally simulated position.
            Vector3 lPosition = lPreviousPosition;
            lPosition.SetY(mTransform.wAxis.GetY());
            mTransform.wAxis = lPosition;
        }
        else
        {
            mTransform = lpRigidBody->GetTransform();
        }

        mLinearVelocity  = lpRigidBody->GetLinearVelocity();
        mAngularVelocity = lpRigidBody->GetAngularVelocity();
    }
}
