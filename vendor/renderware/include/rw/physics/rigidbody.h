#pragma once

// X360 RigidBody uses the SDK's packed FPU triples interleaved with the
// 32-bit scalar/pointer slots read by ARTIST. DecFIGS rigidbody.h names the
// members; ARTIST DynamicUpdate and operator= establish the X360 layout.

#include "types.hpp"             // u32 / f32
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h" // fpu::Vector3Template
#include "rw/math/fpu/vector3_operation.h"   // fpu::operator+=(Vector3Template)
#include "rw/math/vpu/types.h"   // rw::math::vpu::{Vector3, Vector4, Matrix44Affine}
#include "SDKs/EATech/include/rw/math/vpu/vector3plus.h"   // Vector3Plus::SetVector3 (PS3 vector3plus_type_inline.h:381)
#include "rw/physics/xenonconstants.h"   // after rwmath: ARTIST holds the float constants first (0x821815B0, 0x82181650)
#include "rw/rwcore_structs.h"
#include "rw/physics/inertia.h"  // rw::physics::Inertia
#include "vendor/renderware/physics/JointFrames.hpp"   // rw::math::vpu::QuaternionFromMatrix44Affine (its current home)

namespace rw
{
namespace physics
{
    class Simulation;
    struct JointJacobian;
    struct DriveJacobian;

    // rigidbody.h:73 (DWARF). ⚠️ A BITMASK, NOT AN ORDINAL -- the committed enum used to
    // read { DISABLED = 0, FROZEN = 1, ENABLED = 2 }, which is wrong in both the names and
    // the values. Every X360 witness agrees with the DWARF:
    //   ActivateRigidBody @0x82BC2A28  `rlwimi r11,r9(=1),2,29,27`  => state = 4 | (old & 8)
    //   FreezeRigidBody   @0x82BC2A98  `rlwimi r11,r9(=1),1,29,27`  => state = 2 | (old & 8)
    //   RemoveRigidBody   @0x82BC298C  `clrlwi r11,r11,29`          => the `& 7` filter
    //   Joint/DriveBatchBuild @0x82BC6A78 `or r11,r11,r10` then
    //                                     `rlwinm. r11,r11,0,29,29` => ACTIVE is bit 2
    // SPY_BODY (bit 3) is a separate flag that both setters preserve.
    enum BodyState
    {
        FREE_BODY    = 0,
        STATIC_BODY  = 1,
        FROZEN_BODY  = 2,
        ACTIVE_BODY  = 4,
        STATE_FILTER = 7,   // the `& 7` in RemoveRigidBody
        SPY_BODY     = 8    // preserved across Activate/Freeze
    };

    // The frame a force/impulse/position argument is expressed in (rigidbody.h:98 DWARF).
    // ADDITIVE GROW (Deformation car-car-impulse group): ImpulseParams::mePositionSpace embeds
    // this enum BY VALUE, so it needs the real type here (not an opaque blob). Values are
    // DWARF-authoritative (rw::physics::InputSpace { WORLD_SPACE=0, BODY_SPACE=1 }).
    enum InputSpace
    {
        WORLD_SPACE = 0,
        BODY_SPACE  = 1
    };

    struct RigidBody
    {
        // Read the world transform: orientation basis (mRi/mUp/mAt) as the upper 3x3 plus the
        // centre-of-mass position as the translation row. Header-inline (DWARF rigidbody.h:222; the
        // dump has no rigidbody.cpp entry and ARTIST holds no standalone copy: its callers, e.g.
        // PhysicalBodyPart::Update 0x825E78C8, expand four lvx128 at event+0x50/+0x60/+0x70/+0x20).
        // GetLinearVelocity / GetAngularVelocity are the same kind of inline read (mVel / mOmega).
        rw::math::vpu::Matrix44Affine GetTransform() const
        {
            // The arguments load from the last to the first (ARTIST 0x82632B4C..0x82632B88).
            return rw::math::vpu::Matrix44Affine(rw::math::vpu::Vector3(__lvx(&mRi, 0)), rw::math::vpu::Vector3(__lvx(&mUp, 0)),
                                                 rw::math::vpu::Vector3(__lvx(&mAt, 0)), rw::math::vpu::Vector3(__lvx(&mCom, 0)));
        }
        rw::math::vpu::Vector3        GetLinearVelocity() const    // mVel
        { return rw::math::vpu::Vector3(__lvx(&mVel, 0)); }
        rw::math::vpu::Vector3        GetAngularVelocity() const   // mOmega
        { return rw::math::vpu::Vector3(__lvx(&mOmega, 0)); }

        //   operator=      @ 0x825E3410 -- full field copy. BODIED.
        //   DynamicUpdate  @ 0x82BC2B78 -- the per-body integrator. BODIED 2026-08-04; the
        //     two blockers this header used to record (unrecovered .rdata permute masks, and
        //     the packed pointer lanes) are both retired -- see the banner above and the
        //     body's own transcription notes.
        RigidBody& operator=(const RigidBody& rOther);   // @ 0x825E3410
        void DynamicUpdate();                            // @ 0x82BC2B78 (DWARF rigidbody.h:267, void)

        // DecFIGS rigidbodymethods.h:208 / :146. InertiaDynamicUpdate builds the world inverse inertia from the basis and the
        // local diagonal; InertiaUpdate also stores the inverse mass (ARTIST 0x82633284..0x8263333C in ReadUpdatedBodies).
        void InertiaUpdate();
        void InertiaDynamicUpdate(Inertia* inertia);

        // ADDITIVE GROW (BrnPhysics::ExternalPhysicsBody::ReadPropertiesFromRenderware
        // @0x825A2280, which reads these four properties back out of the body):
        //   mIfull  = {Ixx, Ixy, Ixz}   (the tensor's first row)
        //   mIsplt  = {Izz, Iyy, Iyz}   (the remaining unique tensor terms -- Izz FIRST)
        // The full symmetric world inverse inertia reassembles as rows
        //   {Ixx,Ixy,Ixz} / {Ixy,Iyy,Iyz} / {Ixz,Iyz,Izz}.
        // ⭐ That split is now confirmed by THREE independent derivations: this header's
        // original ReadPropertiesFromRenderware + DWARF reading; DynamicUpdate's own VMX
        // (`vpermwi128` immediates 0x97/.zyyw and 0x9B/.zyzw select exactly the (2,2)/(1,1)/
        // (1,2) products); and the X360 .rdata expansion tables 0x821816A0 = (A.z,B.z,B.x,A.w)
        // and 0x821816B0 = (A.y,B.y,B.z,A.w), which are byte-read and match the Xbox One
        // build's explicit `vinsertps` chain at 0x1409B1DC5.
        // The packed triples are followed by mInvm and mState respectively.
        const rw::math::fpu::Vector3Template<f32>& GetInertiaFull() const  { return mIfull; }
        const rw::math::fpu::Vector3Template<f32>& GetInertiaSplit() const { return mIsplt; }
        rw::math::vpu::Matrix33 GetWorldSpaceInverseInertia() const;   // rigidbody.h:178

        // DWARF rigidbody.h:174 / :226 / :242 / :331 / :335 / :339 / :351. All inlined away
        // on the console -- no standalone X360 symbol for any of them.
        const f32& GetInverseMass() const     { return mInvm; }
        Inertia*   GetInertia() const         { return mInertia; }
        BodyState  GetState() const           { return mState; }
        Simulation* GetSimulation() const     { return mStasis; }
        // DWARF rigidbody.h:154 / :158 `RigidBody * AddressFromOffset(Simulation *, int32_t)` and
        // `int32_t OffsetFromAddress() const`; the list links mRight / mLeft are int32_t (rigidbody.h:427 / :431).
        // The Xenon links are the raw addresses: ARTIST's RemoveRigidBody 0x82BC2950 loads +0x2C / +0x3C and uses them
        // as pointers with no arithmetic against the simulation (0x82BC2950..0x82BC2968), so the offset is the address.
        // reinterpret_cast: the 32-bit offset and the pointer are the same word on this target.
        // DWARF rigidbody.h:150, header-inline: the PS3 expands {192, 16} into Simulation::GetResourceDescriptor (0xE650C4..0xE650E4).
        static ResourceDescriptor GetResourceDescriptor() { return ResourceDescriptor(sizeof(RigidBody), 16u); }
        static RigidBody* AddressFromOffset(Simulation* /*lpStasis*/, s32 liOffset)
        { return reinterpret_cast<RigidBody*>(liOffset); }
        // reinterpret_cast: DWARF rigidbody.h:158 int32_t OffsetFromAddress() const is the object's own address on this target;
        // ARTIST 0x82BC2950..0x82BC2980 stores the address word (stw r4,0x2c(r10)) with a 32-bit zero-extend (slwi r10,r4,0) for the chained store.
        s32        OffsetFromAddress() const
        { return reinterpret_cast<s32>(this); }

        RigidBody* GetRight() const           { return AddressFromOffset(mStasis, mRight); }
        RigidBody* GetLeft() const            { return AddressFromOffset(mStasis, mLeft); }
        void       SetRight(RigidBody* lpB)   { mRight = lpB->OffsetFromAddress(); }
        void       SetLeft(RigidBody* lpB)    { mLeft = lpB->OffsetFromAddress(); }

        // DWARF rigidbody.h:252 `void Move(RigidBody *)`: unlink this body from its list and splice it in front of
        // the other list's anchor `lpSource`. The three membership editors of the Simulation (Add / Activate /
        // Freeze / Remove) expand it (ARTIST 0x82BC2950..0x82BC2988).
        void Move(RigidBody* lpSource)
        {
            AddressFromOffset(mStasis, mRight)->mLeft = mLeft;
            AddressFromOffset(mStasis, mLeft)->mRight = mRight;
            mRight = lpSource->OffsetFromAddress();
            mLeft  = lpSource->GetLeft()->OffsetFromAddress();
            lpSource->mLeft = lpSource->GetLeft()->mRight = OffsetFromAddress();
        }
        u32        GetReactionForcesId() const { return mId; }
        u32        GetCoolDown() const        { return mCool; }
        f32        GetKineticEnergy() const   { return mKine; }
        u32        GetTag() const             { return mTag; }

        // ⭐ 2026-08-04 (task #140). The mutator set CgsPhysics::PhysicsSimulationModule::
        // ProcessAddRigidBodyQueue @0x828A2708 drives a freshly-added body with. Every NAME
        // and SIGNATURE below is DWARF-attested (rw/physics/rigidbody.h :89 SetLinearVelocity,
        // :92 SetAngularVelocity, :113 SetTag, :162 SetState, :215 SetSpy, :273 ResetForces);
        // none has its own X360 symbol -- the console inlines all six into that drain, which
        // is why the drain is 306 instructions.
        //
        // ⭐ ResetForces IS THE PAIR, NOT A SINGLE STORE. The drain emits, together,
        // `lwz r7,0x4C(r3)` + `lvx128 v13,r7,r6(=0x90)` + `vrlimi128`/`stvx128` into +0x90 AND
        // a zeroing `vrlimi128`/`stvx128` into +0xA0 -- i.e. force := the argument, torque := 0.
        // Reading it as "set the force" and dropping the torque zero would leave whatever the
        // previous owner of this pool node left behind.
        //
        // ⚠️ SetSpy(false) IS `mState & STATE_FILTER`, NOT `mState & ~SPY_BODY`. The console
        // uses `clrlwi r11,r11,29`, which clears bits 3..31. Identical for any legal state,
        // and this is the spelling the binary chose.
        //
        // These xyz writes preserve the following scalar in each native row.
        void SetLinearVelocity(const rw::math::vpu::Vector3& lrV)
        { reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mVel)->SetVector3(lrV); }

        void SetAngularVelocity(const rw::math::vpu::Vector3& lrV)
        { reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mOmega)->SetVector3(lrV); }

        void ResetForces(const rw::math::vpu::Vector3& lrForce)
        {
            reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mForce)->SetVector3(lrForce);
            reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mTorque)->SetVector3(rw::math::vpu::Vector3(__vspltisw(0)));
        }

        void ResetForces();                                                                   // rigidbody.h:306
        void SetStatic(const rw::math::vpu::Matrix44Affine& frame);
        void SetDynamic(const rw::math::vpu::Matrix44Affine& frame, Inertia* inertia);

        void SetState(BodyState leState) { mState = leState; }        // +0x8C
        void SetTag(u32 luTag)           { mTag   = luTag;   }        // +0x6C

        // DWARF rigidbody.h:209. ⭐ ADDITIVE GROW 2026-08-05 (the rigid-body drain group):
        // witnessed as the bare `stw 0, 0xAC(body)` all four update-side drains emit
        // (ProcessUpdateExternalBodyQueue @0x828A40B4, ProcessUpdateRigidBodyQueue
        // @0x828A3AFC, ProcessApplyForceQueue @0x828A6C84/0x828A6C94, and the committed
        // Simulation::ActivateRigidBody's `mCool = m_CoolDown - 1u` is the same slot).
        void SetCoolDown(u32 luCool)     { mCool  = luCool;  }        // +0xAC

        // DWARF rigidbody.h:221 `void AddForce(const Vector3&, InputSpace)`. NO OWN X360
        // SYMBOL; sole witness is the inline in ProcessApplyForceQueue @0x828A6C1C..0x828A6C7C,
        // whose call site passes WORLD_SPACE and where the console folded the space branch
        // away. So ONLY the world-space leg is attested:
        //     mForce.xyz += lrForce * mInvm
        // (`vmulfp128 v0, v0, {mInvm splat}` then three scalar `fadds` into +0x90/+0x94/+0x98).
        // ⚠️ The BODY_SPACE leg (a basis rotation before the accumulate) has NO witness in this
        // image and is deliberately NOT fabricated; the parameter is kept for the DWARF
        // signature and every in-tree caller passes WORLD_SPACE.
        // ⚠️ Yes, the accumulate is PRE-SCALED by the inverse mass -- mForce holds an
        // ACCELERATION-dimensioned sum here (consistent with ResetForces seeding it with the
        // simulation's gravity vector, -600 y, which DynamicUpdate integrates as-is).
        void AddForce(const rw::math::vpu::Vector3& lrForce, InputSpace leSpace)
        {
            (void)leSpace;   // only WORLD_SPACE witnessed -- see the banner above
            const rw::math::vpu::Vector3 lAcceleration = lrForce * mInvm;   // PS3 rigidbodymethods.h:1079
            mForce += Vector3U_32(lAcceleration);                           // :1081
        }

        // DWARF rigidbody.h:266 / :270: the acceleration rows (forces are held divided by the mass).
        void SetLinearAcceleration(const rw::math::vpu::Vector3& a)
        { reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mForce)->SetVector3(a); }
        void SetAngularAcceleration(const rw::math::vpu::Vector3& a)
        { reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mTorque)->SetVector3(a); }

        // DWARF rigidbody.h:274 (the :278 QuatPos overload has no witness in this build).
        void SetTransform(const rw::math::vpu::Matrix44Affine& m);

        // The PS3 stores in each branch (rigidbodymethods.h:988 / :989).
        void SetSpy(bool lbSpy)
        {
            if (lbSpy)
                mState = static_cast<BodyState>(mState | SPY_BODY);
            else
                mState = static_cast<BodyState>(mState & STATE_FILTER);
        }

        // The body's LOCAL inverse-inertia diagonal -- the console reaches it through the
        // Inertia block whose pointer is packed in the mUp.w lane (`lwz +0x5C`). Now a plain
        // member read; ExternalPhysicsBody::ReadPropertiesFromRenderware's one caller works.
        rw::math::vpu::Vector3 GetLocalInvInertiaDiagonal() const
        { return mInertia->GetInverseInertia(); }

        // DWARF rigidbody.h:137 / :185. ⭐ ADDITIVE GROW 2026-08-06 (the game-side spy wave):
        // witnessed as the inline in PhysicsSimulationModule::AddActiveBodiesToOutputQueue
        // @0x828A6D5C..0x828A6D7C -- the world-bounds clamp of the mCom row, whose
        // `vrlimi128 vD,vOld,1,0` before the store-back is exactly "xyz only, keep w":
        // mId follows the triple and is preserved by the xyz-only setter.
        rw::math::vpu::Vector3 GetPosition() const
        { return rw::math::vpu::Vector3(__lvx(&mCom, 0)); }

        void SetPosition(const rw::math::vpu::Vector3& lrPosition)
        { reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mCom)->SetVector3(lrPosition); }

    private:
        // The SDK keeps everything private and reaches it through Simulation, the two
        // jacobian builders, and (since 2026-08-05) Contact -- whose GenerateFromCollision
        // is the console's inline in ProcessAddContactQueue @0x828A3458 and snapshots the
        // body's mCom/mIfull/mIsplt/mForce/mTorque rows plus their packed scalars into the
        // contact record's pad region for ContactBatchBuild to consume.
        friend class Simulation;
        friend struct JointJacobian;
        friend struct DriveJacobian;
        friend struct Contact;

        typedef rw::math::fpu::Vector3Template<f32> Vector3U_32;
        rw::math::vpu::Quaternion mQuat; // +0x00
        Vector3U_32 mCom;     u32 mId;             // +0x10 / +0x1C
        Vector3U_32 mVel;     s32 mRight;          // +0x20 / +0x2C
        Vector3U_32 mOmega;   s32 mLeft;           // +0x30 / +0x3C
        Vector3U_32 mRi;      Simulation* mStasis; // +0x40 / +0x4C
        Vector3U_32 mUp;      Inertia* mInertia;   // +0x50 / +0x5C
        Vector3U_32 mAt;      u32 mTag;            // +0x60 / +0x6C
        Vector3U_32 mIfull;   f32 mInvm;           // +0x70 / +0x7C
        Vector3U_32 mIsplt;   BodyState mState;    // +0x80 / +0x8C
        Vector3U_32 mForce;   f32 mKine;           // +0x90 / +0x9C
        Vector3U_32 mTorque;  u32 mCool;           // +0xA0 / +0xAC
    };

    // rigidbodymethods.h:274 (DWARF local `out`); ARTIST expands it at 0x825A2348..0x825A237C.
    inline rw::math::vpu::Matrix33 RigidBody::GetWorldSpaceInverseInertia() const
    {
        rw::math::vpu::Matrix33 out;
        out.xAxis = reinterpret_cast<const rw::math::vpu::Vector3&>(mIfull);
        out.yAxis.mV = __vperm(reinterpret_cast<const rw::math::vpu::Vector3&>(mIfull).mV, __lvx(&mIsplt, 0), __lvx(Swizzle_Y0Y1Z1W0, 0));
        out.zAxis.mV = __vperm(reinterpret_cast<const rw::math::vpu::Vector3&>(mIfull).mV, __lvx(&mIsplt, 0), __lvx(Swizzle_Z0Z1X1W0, 0));
        return out;
    }

    // rigidbodymethods.h:146 (the locals are DWARF's, :150..:183).
    __forceinline void RigidBody::InertiaDynamicUpdate(Inertia* inertia)
    {
        // Read through the member, not the parameter: ARTIST keeps ivt's stack copy where SetTransform expands this
        // (0x828A3FD0 and 0x826332B4) and not in DynamicUpdate (0x82BC2D60), which only this form gives.
        rw::math::vpu::Vector3 ivt = mInertia->GetInverseInertia();
        rw::math::vpu::Vector3 ri = reinterpret_cast<const rw::math::vpu::Vector3&>(mRi);
        rw::math::vpu::Vector3 up = reinterpret_cast<const rw::math::vpu::Vector3&>(mUp);
        rw::math::vpu::Vector3 at = reinterpret_cast<const rw::math::vpu::Vector3&>(mAt);
        rw::math::vpu::Vector3 sri = ri * ivt.X();
        rw::math::vpu::Vector3 sup = up * ivt.Y();
        rw::math::vpu::Vector3 sat = at * ivt.Z();

        rw::math::vpu::Vector3 Ifull = sri * ri.X() + sup * up.X() + sat * at.X();

        rw::math::vpu::Vector3 ri_ZYY(__vpermwi(ri, 0x97));
        rw::math::vpu::Vector3 up_ZYY(__vpermwi(up, 0x97));
        rw::math::vpu::Vector3 at_ZYY(__vpermwi(at, 0x97));

        rw::math::vpu::Vector3 sri_ZYZ(__vpermwi(sri.mV, 0x9B));
        rw::math::vpu::Vector3 sup_ZYZ(__vpermwi(sup.mV, 0x9B));
        rw::math::vpu::Vector3 sat_ZYZ(__vpermwi(sat.mV, 0x9B));

        rw::math::vpu::Vector3 Isplt = Mult(ri_ZYY, sri_ZYZ) + Mult(up_ZYY, sup_ZYZ) + Mult(at_ZYY, sat_ZYZ);

        reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mIfull)->SetVector3(Ifull);
        reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mIsplt)->SetVector3(Isplt);
    }

    // rigidbodymethods.h:208
    __forceinline void RigidBody::InertiaUpdate()
    {
        InertiaDynamicUpdate(mInertia);
        rw::math::vpu::VecFloat invm(mInertia->GetInverseMass());
        reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mIfull)->SetPlus(invm);
    }

    // rigidbodymethods.h:843 (PS3 lines :846..:848 the rows, :851 the inertia). ARTIST expands it in ReadUpdatedBodies
    // (0x826330F8..0x8263333C) and in ProcessUpdateExternalBodyQueue (0x828A3E28..0x828A4070) and keeps no copy.
    __forceinline void RigidBody::SetTransform(const rw::math::vpu::Matrix44Affine& m)
    {
        reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mRi)->SetVector3(m.xAxis);
        reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mUp)->SetVector3(m.yAxis);
        reinterpret_cast<rw::math::vpu::Vector3Plus*>(&mAt)->SetVector3(m.zAxis);
        SetPosition(m.wAxis);
        mQuat = rw::math::vpu::QuaternionFromMatrix33(rw::math::vpu::Matrix33(m.xAxis, m.yAxis, m.zAxis));
        if (mInertia)
        {
            InertiaUpdate();
        }
    }
    CGS_STATIC_ASSERT((sizeof(RigidBody) == 0xB0), "ARTIST RigidBody size");
}
}

#include "rw/physics/contact.h"   // the contact methods: every ARTIST unit with this library holds the constants they name
