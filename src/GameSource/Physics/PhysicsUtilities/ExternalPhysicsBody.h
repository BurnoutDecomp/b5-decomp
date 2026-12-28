#pragma once

// BrnPhysics::ExternalPhysicsBody -- an externally-simulated rigid body that also accumulates
// per-frame forces/torques/impulses and carries an inverse-inertia tensor, so the game can ask
// it for collision impulses. Derives from ExternallySimulatedBody. Minimal OWNING
// reconstruction: the member SEQUENCE is verbatim from the DecFIGS DWARF
// (references/DecFIGS/dwarfdump/.../PhysicsUtilities/ExternalPhysicsBody.h:241-249).
//
// LAYOUT (X360, confirmed against the asm of the four accumulator funcs below, and against
// ReadPropertiesFromRenderware @0x825A2280 which stores all three inertia/mass members):
//   mLocalInverseInertia @ +112 (0x70) (Matrix33)  -- begins right after the base
//   mWorldInverseInertia @ +160 (0xA0) (Matrix33)  -- `addi r11,this,0xA0`
//   mfMass                @ +208 (0xD0) (VecFloat)  -- `li r28,0xD0` / `stvx128 v0,r3,r28`
//   mTotalLinearForce    @ +224 (0xE0)  -- AddWorldSpaceForce          `addi r11,this,0xE0`
//   mTotalTorque         @ +240 (0xF0)  -- AddWorldSpaceTorque         `addi r11,this,0xF0`
//   mTotalLinearImpulse  @ +256 (0x100) -- AddWorldSpaceImpulse        `addi r11,this,0x100`
//   mTotalAngularImpulse @ +272 (0x110) -- AddWorldSpaceAngularImpulse `addi r11,this,0x110`
//
// The four +0xE0..+0x110 stride-16 offsets pin mTotalLinearForce/mTotalTorque/
// mTotalLinearImpulse/mTotalAngularImpulse to the exact DWARF member sequence. The two inertia
// matrices + mfMass fill +0x70..+0xE0 (0x70/0xA0/0xD0, confirmed by ReadPropertiesFromRenderware);
// their exact sub-offsets are not load-bearing for this group's funcs (only the inertia tensor's
// rows are read, via a caller-supplied pointer, in CalculateCollisionImpulseWithInanimateObject).
// Per project rule members are pinned BY NAME + SEQUENCE (no cross-pointer absolute-offset
// static_assert).

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3, Matrix33, VecFloat
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerTypes.h"   // ARTIST: K_DEFAULT_PADDING sits between Wheel.h's constants and kvfSixty
#include "rw/physics/rigidbody.h"   // rw::physics::InputSpace
#include "GameSource/Physics/PhysicsUtilities/ExternallySimulatedBody.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT_AT
#include "rw/math/vpu/matrix44affine_operation.h"    // Mult3x3
#include "rw/math/vpu/vector3_operation.h"           // Cross, operator+ / operator- (GetLocalVelocity)

// ReadPropertiesFromChangeInertiaEvent's event arg (class key `struct`, matching
// CgsPhysicsSimulationIO_Events.h; pointer-only use here -- the body's TU includes the home).
namespace CgsPhysics { namespace PhysicsSimulationIO { class InChangeRigidBodyInertia; } }

#define KAC_EXTERNALPHYSICSBODY_H "..\\..\\..\\GameSource\\Physics/PhysicsUtilities/ExternalPhysicsBody.h"  // ARTIST 0x82092F38 (the header-inline adders)

namespace BrnPhysics
{
    // DWARF ExternalPhysicsBody.h:40, the damping rate base. ARTIST 0x82C5B030 splats 60.0f (0x82092BC4) into 0x82FB9AF0.
    const VecFloat kvfSixty(60.0f);

    namespace Vehicle { class DebugComponent; }
    class ExternalPhysicsBody : public ExternallySimulatedBody
    {
        // ARTIST handling Update 825DA4A8 reads the named local-inertia rows.
        friend class Vehicle::DebugComponent;
    public:
        // --- BrnPhysics-bodies group's 7 ledger functions (bodied in ExternalPhysicsBody.cpp) ---

        // Accumulate a world-space force/torque/(linear)impulse/angular-impulse. Each asserts
        // the input vector is finite (RwMathVPU::IsValid) then adds it to the matching
        // accumulator (vaddfp the member by the input). @0x825BE710 / .9D0 / .8F8 / .EAA8.
        void AddForce(Vector3 lForce, rw::physics::InputSpace leForceSpace);   // h:74
        void AddWorldSpaceForce(Vector3 lvForce);            // h:87  @0x825BE710
        void AddWorldSpaceLinearForce(Vector3 lvForce) { mTotalLinearForce += lvForce; }   // ARTIST expands it at 0x825D47F0..0x825D47FC
        void AddWorldSpaceTorque(Vector3 lvTorque);          // h:93  @0x825BE9D0
        void AddWorldSpaceImpulse(Vector3 lvImpulse);        // h:90  @0x825BE8F8
        void AddWorldSpaceAngularImpulse(Vector3 lvImpulse); // h:96  @0x825BEAA8

        // DWARF ExternalPhysicsBody.h:165 (PS3 line table: body at :166).
        const rw::math::vpu::Matrix33* GetWorldInverseInertia() const { return &mWorldInverseInertia; }

        // Solve the collision impulse for a hit against an immovable object:
        //   j = -(1+e)(vRel . n) / ( 1/m + n . ((I^-1 (r x n)) x r) )
        // writes normal*abs(j), the effective inverse-mass denominator, and signed j.
        // @0x8259C978. The X360 Hex-Rays dropped the arg list (rendered `int(...)`); the
        // parameter names/order below are recovered from the PS3 DecFIGS DWARF prototype
        // (._ZN10BrnPhysics19ExternalPhysicsBody44CalculateCollisionImpulseWithInanimateObject...
        //  @ PS3 0x68B130): (Vector3 lPoint, Vector3 lPointVel, Vector3 lCollisionNormal,
        //  VecFloat lvfRestitution, Vector3* lpImpulseOut, VecFloat* lpvfInvInertiaOut).
        // Breaker settles the otherwise ambiguous first argument: @0x8259C9B0 loads the body's
        // world position from this+0x30 and @0x8259C9B8 forms `lPoint - position`.  lPoint is
        // therefore an absolute world contact point; the callee derives the COM-relative arm.
        // lPointVel is the point velocity and lCollisionNormal the surface normal `n`.
        VecFloat CalculateCollisionImpulseWithInanimateObject(
            Vector3 lPoint, Vector3 lPointVel, Vector3 lCollisionNormal,
            VecFloat lvfRestitution, Vector3* lpImpulseOut, VecFloat* lpvfInvInertiaOut);

        // Solve the collision impulse between THIS body and another movable body -- the two-body
        // form used for car-on-car shunts (DeformableObject::ApplyCarCarImpulse calls it). Same
        // formula as the inanimate case but the effective inverse mass sums BOTH bodies' terms:
        //   j = -(1+e)(vRel . n) / ( 1/mA + 1/mB + n.((Ia^-1(rA x n)) x rA) + n.((Ib^-1(rB x n)) x rB) )
        // rA = lPoint1 (relative to this body's COM), rB = lPoint2 (relative to lBody2's COM),
        // vRel = lImpactVel, n = lCollisionNormal. Writes j*n to lpImpulseOut, and EACH body's
        // inverse effective-mass term to lpfInvInertiaAOut / lpfInvInertiaBOut (the caller splits
        // the impulse application between the two cars by these). Returns the impulse magnitude.
        // @0x8259CAE8. (Signature from the DecFIGS DWARF; X360 Hex-Rays dropped the arg list.)
        VecFloat CalculateCollisionImpulseWithBody(
            const ExternalPhysicsBody& lBody2, Vector3 lPoint1, Vector3 lPoint2,
            Vector3 lImpactVel, Vector3 lCollisionNormal, VecFloat lvfRestitution,
            Vector3* lpImpulseOut, VecFloat* lpfInvInertiaAOut, VecFloat* lpfInvInertiaBOut) const;

        // DWARF ExternalPhysicsBody.h:156 declaration, :333 definition (a header body, no .cpp entry): the velocity of a
        // body point, in the requested input frame (= mLinearVelocity + mAngularVelocity x r). ARTIST has no function of
        // the name and expands it at its callers; the body is defined after the class.
        Vector3 GetLocalVelocity(Vector3 lPosition, rw::physics::InputSpace lePositionSpace) const;

        // Damp the angular velocity. DampenAngularVelocity applies one isotropic scale.
        // DampPitchYawRoll projects the angular velocity onto the body's x/y/z axes in order
        // and removes `axis * dot(omega,axis) * pow(damping,dt*60)` for pitch/yaw/roll.
        // The powers are built by a VMX exp2/log2 polynomial. @0x825B2CD8 / @0x825BE210.
        void DampenAngularVelocity(VecFloat lvfFactor, VecFloat lvfSimTimerTimeStep); // h:192 @0x825B2CD8
        void DampPitchYawRoll(VecFloat lvfPitchDamping, VecFloat lvfYawDamping,
                              VecFloat lvfRollDamping, VecFloat lvfSimTimerTimeStep);            // h:200 @0x825BE210

        // Accumulate a force expressed in the body's LOCAL frame (rotated by the body's
        // current orientation before being added to the linear-force accumulator). The X360
        // UpdateRWBodies builds a local-space gravity force vector (0, KF_PART_EXTRA_GRAVITY,
        // 0, 0) scaled by body mass and calls this on each detached part's body;
        // VehiclePhysics::UpdateWheels' magic brake force is the second caller.
        // ⭐ BODIED 2026-08-07 (wheel-cluster wave) from @0x825BE7E8, pulled fresh from the
        // .i64 (its .ida-exports JSON is a HOLE -- the old "body lives in a separate
        // not-yet-homed TU" framing was a placeholder; the single-Vector3 signature the call
        // site implied is exactly what the callee consumes). See ExternalPhysicsBody.cpp.
        void AddLocalSpaceForce(Vector3 lvForce);

        // ⭐ THE INTEGRATOR -- the two functions the whole vehicle force model integrates through.
        // Both are now BODIED in ExternalPhysicsBody.cpp (they were declare-only/absent).

        // @0x825A1B10. Turn the four accumulators into a velocity change for this step, then
        // clear them:
        //     v += (F*dt + J) / m ;   omega += I_world^-1 * (T*dt + L)
        // ⚠️ SIGNATURE CORRECTION (2026-08-02): this was declared `void CalculateNewVelocity()`
        // behind a FLAG reading "void/void signature recovered from the call site". That was the
        // DROPPED-ARGUMENT STUB trap again. The X360 body multiplies mTotalLinearForce and
        // mTotalTorque by the incoming vector register v1 before adding the impulses -- v1 is the
        // timestep -- and the caller proves it: PhysicalBodyPart::UpdateRW @0x825E7998 stashes its
        // own v1 in v127 on entry and replays `vmr128 v1,v127` in the instruction PAIR immediately
        // before `bl CalculateNewVelocity`. A dt-less integrator silently integrates nothing.
        void CalculateNewVelocity(VecFloat lvfDeltaTime);

        // @0x825A7930. Advance the pose by the current velocities and re-orthonormalise:
        //     mTransform.wAxis += mLinearVelocity * dt
        //     each rotation row -= row x (mAngularVelocity * dt)      (the small-angle spin)
        //     mTransform = OrthoNormalize3x3(mTransform)
        //     CalculateWorldIntertia()
        // dt again arrives in the vector register v1 (`vmulfp128 v0, omega, v1`).
        void IntegrateTransform(VecFloat lvfDeltaTime);

        // @0x825A1E30. Rotate the LOCAL inverse-inertia tensor into world space:
        //     mWorldInverseInertia = R * mLocalInverseInertia * R^T,   R = mTransform's 3x3.
        // Run from Prepare, IntegrateTransform, ReadPropertiesFromChangeInertiaEvent and the two
        // VehiclePhysics update spines.
        void CalculateWorldIntertia();

        // @0x825A1670 / @0x825A1878. Accumulate a force / an impulse applied AT A POINT, with each
        // of the two vectors independently tagged WORLD_SPACE or BODY_SPACE.
        //   force/impulse: BODY_SPACE -> rotated into world by the transform's 3x3
        //   position:      WORLD_SPACE -> made relative to the centre of mass (pos - mTransform.wAxis)
        //                  BODY_SPACE  -> rotated into a world-space offset by the 3x3
        // then linear accumulator += v, angular accumulator += r x v.
        // ✅ SETTLED 2026-08-02 (physics wave 3). This note used to warn: "VehiclePhysics.h currently
        // declares its own TWO-argument AddLocalForce/AddLocalImpulse on the flat struct. Those drop
        // both InputSpace tags. When VehiclePhysics is re-parented onto this chain those local
        // declarations must be deleted, not left to shadow these."
        // The re-parenting landed in wave 2b and the AddLocal* pair was cleaned up then -- but SIX
        // MORE such declarations survived it (AddWorldSpace{Force,Impulse,AngularImpulse,Torque},
        // IsCrashing, and a four-argument GetImpulsesFromLocalImpulse that dropped the same two tags),
        // and they were only found when VehiclePhysics.cpp was first put through the linker: each one
        // mangled to a VehiclePhysics-scoped symbol no TU defines. All six are now deleted and the
        // names inherited. ⭐ LESSON: a shadowing redeclaration is INVISIBLE to the compiler and to
        // every per-TU compile gate -- only a LINK finds it. Compile-gating a TU is not evidence that
        // its calls bind to the functions its comments say they bind to.
        void AddLocalForce(Vector3 lForce, rw::physics::InputSpace leForceSpace,
                           Vector3 lPosition, rw::physics::InputSpace lePositionSpace);
        void AddLocalImpulse(Vector3 lImpulse, rw::physics::InputSpace leImpulseSpace,
                             Vector3 lPosition, rw::physics::InputSpace lePositionSpace);

        // @0x825A1A80. The same space-resolution + `r x v` split as AddLocalImpulse, but the two
        // results are written out instead of accumulated (the caller shapes them before banking).
        void GetImpulsesFromLocalImpulse(Vector3 lImpulse, rw::physics::InputSpace leImpulseSpace,
                                         Vector3 lPosition, rw::physics::InputSpace lePositionSpace,
                                         Vector3* lpLinearImpulseOut,
                                         Vector3* lpAngularImpulseOut) const;

        // The lifecycle quartet -- @0x825A1598 / @0x825A15E0 / @0x825A78D0 / @0x825A1628. Each
        // chains to the ExternallySimulatedBody function of the same name and then zeroes the four
        // accumulators; Prepare additionally runs CalculateWorldIntertia and returns 1. (The `bl`
        // to the base's same-named function at the head of each is the console's own confirmation
        // that this class really derives from ExternallySimulatedBody.)
        void Construct();
        void Destruct();
        bool Prepare();
        void Release();

        void ReadPropertiesFromRenderware(const rw::physics::RigidBody* lpRigidBody);

        // @0x825A24B0 (607 insns; bodied 2026-08-07, orchestrator wave): the dev-build state
        // validator the driving spine brackets every stage with. Ten NaN sweeps in the
        // console's own order -- mTransform (4 rows, xyz lanes), mLocalInverseInertia,
        // mWorldInverseInertia (3 rows each, xyz), a whole-register check on mfMass (the only
        // one), then xyz-lane checks on the four force/impulse accumulators, mLinearVelocity and
        // mAngularVelocity (vspltw 0/1/2 -- lane w is never tested; G31-D1). On a failure
        // it prints the caller's stage string through gpDebugPrint (gated on
        // gxMessageFilterFlags bit 0, exactly as the asm does) and fires the console's own
        // assert text ("Bad transform" ... "Bad angular velocity").
        void CheckState(const char* lpcContext) const;

        // @0x825A2388. Reseat this body's mass/inertia from a queued sim ChangeRigidBodyInertia
        // event (VehicleManager::ReadUpdatedBodyProperties @0x825C5520 is the only caller).
        // Gated on BOTH the mInvTens (bit 1) and mInvMass (bit 2) flags being present; builds
        // mLocalInverseInertia as the diagonal of the event's inverse-inertia vector, sets
        // mfMass = splat(1 / inverse-mass), then re-derives the world tensor. Bodied 2026-08-06
        // in ExternalPhysicsBody.cpp (this class's own mounted TU). Signature is DWARF-
        // authoritative (ExternalPhysicsBody.h:592 -- the qualified sim-IO event type).
        void ReadPropertiesFromChangeInertiaEvent(
            const CgsPhysics::PhysicsSimulationIO::InChangeRigidBodyInertia* lpEvent);

        // DWARF ExternalPhysicsBody.h:211. The inlined setter stores the full
        // VecFloat register at +0xD0; callers construct the required splat. Header-inline: ARTIST has
        // no function for it, and PhysicalBodyPart::Construct (0x825B41D4..E4) stores it in place.
        void SetMass(VecFloat lvfMass) { mfMass.mV = lvfMass.mV; }

        // ⭐ ADDED 2026-08-27 (detach-2 wave). SIGNATURE IS DWARF-AUTHORITATIVE: the DecFIGS dump
        // references/DecFIGS/dwarfdump/GameSource/Physics/PhysicsUtilities/ExternalPhysicsBody.h:178
        // reads `void SetInverseInertia(const rw::math::vpu::Matrix33 *);` and sits above that
        // class's `protected:`.
        //
        // NO CONSOLE ADDRESS OF ITS OWN -- the X360 compiler inlines it. Recovered store-for-store
        // from PhysicalBodyPart::AddToSim @0x8260AEF8..0x8260AF2C, which is the only site in this
        // subsystem that writes the tensor from outside the class:
        //     addi r11, r30, 112            ; r11 = &mLocalInverseInertia (this+0x70)
        //     lvx128 v0,  gIVector          ; (1,0,0,0)   -> vrlimi128 v0,  v11, 8, 0
        //     lvx128 v13, unk_82181510      ; (0,1,0,0)   -> vrlimi128 v13, v11, 4, 0
        //     lvx128 v12, unk_82181520      ; (0,0,1,0)   -> vrlimi128 v12, v11, 2, 0
        //     stvx128 v0, r0, r11 ; stvx128 v13, r11, 16 ; stvx128 v12, r11, 32
        // i.e. the caller builds a DIAGONAL Matrix33 from the per-axis reciprocal inertia and the
        // three rows land at +0x70/+0x80/+0x90.
        //
        // ⚠️ MEASURED, AND DELIBERATELY NOT "CORRECTED": the inlined setter writes ONLY
        // mLocalInverseInertia. It does NOT re-derive mWorldInverseInertia (+0xA0) -- there is no
        // store to +0xA0 anywhere in AddToSim's 310 instructions. The world tensor is rebuilt later,
        // by the sim's own InertiaUpdate, on the echo. Adding a world-tensor rebuild here would be
        // an invention.
        void SetInverseInertia(const rw::math::vpu::Matrix33* lpLocalInverseInertia)
        {
            mLocalInverseInertia = *lpLocalInverseInertia;
        }

        // ⭐ ADDED 2026-08-06 (UpdateVehiclePhysics wave). Read accessor over mfMass -- the
        // console reaches the register directly (`lvx128 v10, body, 0xD0` in the manager's
        // shipped-dead inertia recompute @0x82645AAC); exposed BY NAME so that read stays
        // named on the host. Trivial inline, no console address of its own.
        VecFloat GetMass() const { return mfMass; }


        // DWARF ExternalPhysicsBody.h:233 (body :415): the momentum at the end of a step. ARTIST keeps no copy and expands it in
        // PropManager::HandleContactWithLeanProp (0x8260FC80..0x8260FCBC) and HandleContactWithTiltProp (0x82610A08..0x82610A18).
        Vector3 GetLinearMomentum(VecFloat lfTimeStep) const
        {
            return mLinearVelocity * mfMass + mTotalLinearForce * lfTimeStep + mTotalLinearImpulse;
        }

    protected:
        // DWARF ExternalPhysicsBody.h:256. ARTIST expands it at 0x825A1E04..0x825A1E14 (CalculateNewVelocity).
        void ZeroForces()
        {
            mTotalLinearImpulse.SetZero();
            mTotalAngularImpulse.SetZero();
            mTotalLinearForce.SetZero();
            mTotalTorque.SetZero();
        }

        Matrix33 mLocalInverseInertia;   // :241
        Matrix33 mWorldInverseInertia;   // :242
        VecFloat mfMass;                 // :243
        Vector3  mTotalLinearForce;      // :246  (+0xE0)
        Vector3  mTotalTorque;           // :247  (+0xF0)
        Vector3  mTotalLinearImpulse;    // :248  (+0x100)
        Vector3  mTotalAngularImpulse;   // :249  (+0x110)
    };

    // DWARF ExternalPhysicsBody.h:333, locals `lResult` (function scope and one nested block, both at :333); no .cpp entry in
    // the dumps. The PS3 line table places the body-space arm at :343 (a Mult3x3 of the point by the transform's three rows,
    // vector3_operation_inline.h:532 / :722), the angular-velocity cross at :347 (vector3_operation_inline.h:154) and the
    // linear-velocity sum at vector3_operation_inline.h:693; the world-space arm has no ExternalPhysicsBody.h line of its own
    // (a subtract). ARTIST inlines it at 0x825F8340..0x825F83E4 (UpdateSuspensionSprings) and at every other caller.
    inline Vector3 ExternalPhysicsBody::GetLocalVelocity(Vector3 lPosition, rw::physics::InputSpace lePositionSpace) const
    {
        Vector3 lResult;
        if (rw::physics::WORLD_SPACE == lePositionSpace)
        {
            lResult = lPosition - mTransform.wAxis;
        }
        else
        {
            lResult = mTransform.xAxis * lPosition.GetX() + mTransform.yAxis * lPosition.GetY() + mTransform.zAxis * lPosition.GetZ();
        }
        return rw::math::vpu::Cross(mAngularVelocity, lResult) + mLinearVelocity;
    }

    // ARTIST emits these five with the physics unit's header inlines (0x825BE710..0x825BEB7C); their asserts name this header (:449..:575).
    // DWARF :74, expanded where the space is a constant: UpdateDownForce, UpdateTargetAssist and UpdateAftertouch call it, and
    // both forms below stand behind it in DWARF's list of the second physics unity.
    inline void ExternalPhysicsBody::AddForce(Vector3 lForce, rw::physics::InputSpace leForceSpace)
    {
        if (leForceSpace == rw::physics::WORLD_SPACE)
        {
            AddWorldSpaceForce(lForce);
        }
        else
        {
            AddLocalSpaceForce(lForce);
        }
    }

    inline void ExternalPhysicsBody::AddWorldSpaceForce(Vector3 value)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(value), "Bad force added ", KAC_EXTERNALPHYSICSBODY_H, 449);
        mTotalLinearForce += value;
    }

    inline void ExternalPhysicsBody::AddLocalSpaceForce(Vector3 value)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(value), "Bad force added ", KAC_EXTERNALPHYSICSBODY_H, 457);
        // TransformVector, not Mult3x3: the PS3 expands matrix44affine_operation_platform_inline.h:41..:43 at :458 (UpdateWheels).
        mTotalLinearForce += rw::math::vpu::TransformVector(value, mTransform);
    }

    inline void ExternalPhysicsBody::AddWorldSpaceImpulse(Vector3 value)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(value), "Bad impulse added ", KAC_EXTERNALPHYSICSBODY_H, 491);
        mTotalLinearImpulse += value;
    }

    inline void ExternalPhysicsBody::AddWorldSpaceTorque(Vector3 value)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(value), "Bad torque added ", KAC_EXTERNALPHYSICSBODY_H, 533);
        mTotalTorque += value;
    }

    inline void ExternalPhysicsBody::AddWorldSpaceAngularImpulse(Vector3 value)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(value), "Bad angular impulse added ", KAC_EXTERNALPHYSICSBODY_H, 575);
        mTotalAngularImpulse += value;
    }

    // Header-inline: DWARF lists both bodies in the second physics unity only (BrnPhysicsUnity2.cpp), and ARTIST's copies read that
    // unity's kvfSixty (0x82FB9AF0), at 0x825B2CD8 and 0x825BE210. A source that expands them includes <xboxmath.h> for Pow.
    inline void ExternalPhysicsBody::DampenAngularVelocity(VecFloat lvfFactor, VecFloat lvfSimTimerTimeStep)
    {
        mAngularVelocity *= rw::math::vpu::Pow(lvfFactor, kvfSixty * lvfSimTimerTimeStep);
    }

    inline void ExternalPhysicsBody::DampPitchYawRoll(VecFloat lvfPitchDamping, VecFloat lvfYawDamping,
        VecFloat lvfRollDamping, VecFloat lvfSimTimerTimeStep)
    {
        if (!rw::math::vpu::IsZero(lvfSimTimerTimeStep))
        {
            mAngularVelocity -= mTransform.GetX() * (rw::math::vpu::Dot(mAngularVelocity, mTransform.GetX()) * rw::math::vpu::Pow(lvfPitchDamping, kvfSixty * lvfSimTimerTimeStep));
            mAngularVelocity -= mTransform.GetY() * (rw::math::vpu::Dot(mAngularVelocity, mTransform.GetY()) * rw::math::vpu::Pow(lvfYawDamping, kvfSixty * lvfSimTimerTimeStep));
            mAngularVelocity -= mTransform.GetZ() * (rw::math::vpu::Dot(mAngularVelocity, mTransform.GetZ()) * rw::math::vpu::Pow(lvfRollDamping, kvfSixty * lvfSimTimerTimeStep));
        }
    }
}
